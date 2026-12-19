#pragma once
#include <fstream>
#include <span>

// OMF v3/v4 sampled transforms. This is intentionally a clip importer, not
// a round-trip writer for game motion parameters, partitions or event marks.
class OmfClips
{
	using Bytes = std::span<const u8>;
	struct Reader
	{
		Bytes Data;

		bool Take(size_t Count, Bytes& Out)
		{
			if (Count > Data.size())
			{
				return false;
			}
			Out = Data.first(Count);
			Data = Data.subspan(Count);
			return true;
		}

		template<class T>
		bool Read(T& Out)
		{
			Bytes Raw;
			if (!Take(sizeof(T), Raw))
			{
				return false;
			}
			std::memcpy(&Out, Raw.data(), sizeof(T));
			return true;
		}

		bool Name(xr_string& Out)
		{
			const auto End = std::find(Data.begin(), Data.end(), 0);
			if (End == Data.end() || End - Data.begin() > 240)
			{
				return false;
			}
			const size_t Length = End - Data.begin();
			Out.assign(reinterpret_cast<const char*>(Data.data()), Length);
			Data = Data.subspan(Length + 1);
			return true;
		}

		bool Chunk(u32& Id, Bytes& Out)
		{
			u32 Size;
			return Read(Id) && Read(Size) && Take(Size, Out);
		}
	};

	struct Entry
	{
		xr_string Name;
		u32 Frames;
		Bytes Tracks;
	};

	xr_vector<u8> Buffer;
	xr_vector<xr_string> Bones;
	xr_vector<Entry> Clips;
	char Search[96] = {};
	int Selected = 0;

	bool Index()
	{
		Reader File{Buffer};
		Bytes Params, Motions;
		while (!File.Data.empty())
		{
			Bytes Block;
			u32 Id;
			if (!File.Chunk(Id, Block))
			{
				return false;
			}
			if (Id == 14)
			{
				Motions = Block;
			}
			if (Id == 15)
			{
				Params = Block;
			}
		}

		Reader Info{Params};
		u16 Version, Parts;
		if (!Info.Read(Version) || (Version != 3 && Version != 4) || !Info.Read(Parts) || !Parts || Parts > 64)
		{
			return false;
		}
		for (u16 Part = 0; Part < Parts; ++Part)
		{
			xr_string Name;
			u16 Count;
			if (!Info.Name(Name) || !Info.Read(Count) || Count > 256)
			{
				return false;
			}
			for (u16 Index = 0; Index < Count; ++Index)
			{
				u32 Id;
				if (!Info.Name(Name) || Name.empty() || !Info.Read(Id) || Id >= 256)
				{
					return false;
				}
				if (Bones.size() <= Id)
				{
					Bones.resize(Id + 1);
				}
				if (!Bones[Id].empty() && Bones[Id] != Name)
				{
					return false;
				}
				Bones[Id] = Name;
			}
		}
		u16 Count;
		if (Bones.empty() || !Info.Read(Count) || !Count)
		{
			return false;
		}
		Reader List{Motions};
		while (!List.Data.empty())
		{
			u32 Id;
			Bytes Chunk;
			if (!List.Chunk(Id, Chunk))
			{
				return false;
			}
			Reader Motion{Chunk};
			if (!Id)
			{
				u32 Total;
				if (!Motion.Read(Total) || Total != Count)
				{
					return false;
				}
				continue;
			}
			Entry Item{};
			if (Clips.size() >= Count || !Motion.Name(Item.Name) || Item.Name.empty() || !Motion.Read(Item.Frames))
			{
				return false;
			}
			Item.Tracks = Motion.Data;
			Clips.push_back(Item);
		}
		return Clips.size() == Count;
	}

	static void Key(CEnvelope& Envelope, u32 Frame, float Value)
	{
		auto* Point = new st_Key();
		Point->time = Frame / 30.f;
		Point->value = Value;
		Point->shape = SHAPE_LINE;
		Envelope.keys.push_back(Point);
	}

	static bool Decode(Reader& Input, st_BoneMotion& Track, u32 Frames)
	{
		u8 Flags;
		u32 Checksum;
		if (!Input.Read(Flags) || (Flags & ~7))
		{
			return false;
		}
		const bool Fixed = (Flags & 2) != 0;
		if (!Fixed && !Input.Read(Checksum))
		{
			return false;
		}
		Fvector Previous{};
		for (u32 Frame = 0; Frame < (Fixed ? 1u : Frames); ++Frame)
		{
			s16 Raw[4];
			if (!Input.Read(Raw))
			{
				return false;
			}
			Fquaternion Q;
			Q.set(Raw[3] / 32767.f, Raw[0] / 32767.f, Raw[1] / 32767.f, Raw[2] / 32767.f);
			const float Norm = Q.x * Q.x + Q.y * Q.y + Q.z * Q.z + Q.w * Q.w;
			if (Norm < .95f || Norm > 1.05f)
			{
				return false;
			}
			Q.normalize();
			Fmatrix Matrix;
			Matrix.rotation(Q);
			Fvector Rotation;
			Matrix.getXYZi(Rotation);
			if (Frame)
			{
				for (int Axis = 0; Axis < 3; ++Axis)
				{
					Rotation[Axis] = Previous[Axis] + std::remainder(Rotation[Axis] - Previous[Axis], PI_MUL_2);
				}
			}
			Previous = Rotation;
			Key(*Track.envs[ctRotationH], Frame, Rotation.y);
			Key(*Track.envs[ctRotationP], Frame, Rotation.x);
			Key(*Track.envs[ctRotationB], Frame, Rotation.z);
		}

		const bool Animated = (Flags & 1) != 0;
		const bool Wide = (Flags & 4) != 0;
		Bytes Raw;
		Fvector Scale{}, Base;
		if (Animated && (!Input.Read(Checksum) || !Input.Take(Frames * (Wide ? 6 : 3), Raw) || !Input.Read(Scale)))
		{
			return false;
		}
		if (!Input.Read(Base))
		{
			return false;
		}
		Reader Values{Raw};
		for (u32 Frame = 0; Frame < (Animated ? Frames : 1u); ++Frame)
		{
			for (int Axis = 0; Axis < 3; ++Axis)
			{
				float Value = Base[Axis];
				if (Animated)
				{
					s16 LongValue = 0;
					s8 ShortValue = 0;
					if (Wide ? !Values.Read(LongValue) : !Values.Read(ShortValue))
					{
						return false;
					}
					Value += (Wide ? LongValue : ShortValue) * Scale[Axis];
				}
				if (!std::isfinite(Value) || std::abs(Value) > 10000.f)
				{
					return false;
				}
				Key(*Track.envs[ctPositionX + Axis], Frame, Value);
			}
		}
		return true;
	}

public:
	bool Open(const char* Path)
	{
		Clips.clear();
		Bones.clear();
		Selected = 0;
		Search[0] = 0;
		std::ifstream In(Path, std::ios::binary | std::ios::ate);
		const auto Size = In.tellg();
		if (Size <= 0 || Size > 128 * 1024 * 1024)
		{
			return false;
		}
		Buffer.resize(static_cast<size_t>(Size));
		In.seekg(0);
		if (!In.read(reinterpret_cast<char*>(Buffer.data()), Buffer.size()) || !Index())
		{
			Clips.clear();
			return false;
		}
		return true;
	}

	bool Import(CEditableObject& Object, const char* Name)
	{
		const auto It = std::find_if(Clips.begin(), Clips.end(), [Name](const Entry& Item) { return Item.Name == Name; });
		if (It == Clips.end() || It->Frames < 2 || It->Frames > 18000 || It->Frames * Bones.size() > 250000 ||
			Bones.size() != Object.BoneCount() || Object.FindSMotionByName(Name))
		{
			return false;
		}
		xr_vector<int> Order;
		for (const auto& Bone : Bones)
		{
			int Index = Object.FindBoneByNameIdx(Bone.c_str());
			if (Index < 0 || Index >= Object.BoneCount() || std::find(Order.begin(), Order.end(), Index) != Order.end())
			{
				return false;
			}
			Order.push_back(Index);
		}
		auto* Clip = new CSMotion();
		Clip->SetName(Name);
		Clip->SetParam(0, It->Frames, 30.f);
		for (int Index = 0; Index < Object.BoneCount(); ++Index)
		{
			Clip->add_empty_motion(Object.BoneNameByID(Index));
			Clip->BoneMotions().back().m_Flags.zero();
		}
		Reader Stream{It->Tracks};
		for (int Index : Order)
		{
			if (!Decode(Stream, Clip->BoneMotions()[Index], It->Frames))
			{
				xr_delete(Clip);
				return false;
			}
		}
		if (!Stream.Data.empty())
		{
			xr_delete(Clip);
			return false;
		}
		Object.SMotions().push_back(Clip);
		ATools->OnMotionKeysModified();
		ATools->UpdateProperties();
		ATools->SetCurrentMotion(Clip->Name(), 0);
		return true;
	}

	void Draw(CEditableObject& Object)
	{
		using NetAnomaly::Label;
		ImGui::SameLine();
		if (ImGui::Button(Label("Import OMF", "\xd0\x98\xd0\xbc\xd0\xbf\xd0\xbe\xd1\x80\xd1\x82 OMF")))
		{
			xr_string File;
			if (EFS.GetOpenName("$import$", File, false, 0, -1, "*.omf"))
			{
				if (Open(File.c_str()))
				{
					ImGui::OpenPopup("OMF");
				}
				else
				{
					ELog.DlgMsg(mtError, "Cannot read OMF v3/v4 (128 MiB maximum).");
				}
			}
		}
		if (ImGui::BeginPopup("OMF"))
		{
			ImGui::InputTextWithHint("##find", Label("Clip name", "\xd0\x98\xd0\xbc\xd1\x8f \xd0\xba\xd0\xbb\xd0\xb8\xd0\xbf\xd0\xb0"), Search, sizeof(Search));
			if (ImGui::BeginListBox("##motions", ImVec2(360, 230)))
			{
				for (int Index = 0; Index < int(Clips.size()); ++Index)
				{
					const auto& Item = Clips[Index];
					if (Item.Name.find(Search) == xr_string::npos)
					{
						continue;
					}
					ImGui::PushID(Index);
					if (ImGui::Selectable(Item.Name.c_str(), Selected == Index))
					{
						Selected = Index;
					}
					ImGui::PopID();
				}
				ImGui::EndListBox();
			}
			ImGui::Text("%s   %.2f s", Clips[Selected].Name.c_str(), Clips[Selected].Frames / 30.f);
			ImGui::BeginDisabled(Clips[Selected].Name.find(Search) == xr_string::npos);
			if (ImGui::Button(Label("Add sampled keys", "\xd0\x94\xd0\xbe\xd0\xb1\xd0\xb0\xd0\xb2\xd0\xb8\xd1\x82\xd1\x8c \xd0\xba\xd0\xbb\xd1\x8e\xd1\x87\xd0\xb8")))
			{
				if (Import(Object, Clips[Selected].Name.c_str()))
				{
					ImGui::CloseCurrentPopup();
				}
				else
				{
					ELog.DlgMsg(mtError, Label("Check skeleton, clip name and key format.", "\xd0\x9f\xd1\x80\xd0\xbe\xd0\xb2\xd0\xb5\xd1\x80\xd1\x8c\xd1\x82\xd0\xb5 \xd1\x81\xd0\xba\xd0\xb5\xd0\xbb\xd0\xb5\xd1\x82, \xd1\x83\xd0\xbd\xd0\xb8\xd0\xba\xd0\xb0\xd0\xbb\xd1\x8c\xd0\xbd\xd0\xbe\xd1\x81\xd1\x82\xd1\x8c \xd0\xb8\xd0\xbc\xd0\xb5\xd0\xbd\xd0\xb8 \xd0\xb8 \xd1\x84\xd0\xbe\xd1\x80\xd0\xbc\xd0\xb0\xd1\x82 \xd0\xba\xd0\xbb\xd1\x8e\xd1\x87\xd0\xb5\xd0\xb9."));
				}
			}
			ImGui::EndDisabled();
			ImGui::EndPopup();
		}
	}
};

int RunOmfCheck()
{
	auto* Object = ATools->CurrentObject();
	if (!Object || !Object->IsSkeleton())
	{
		return 60;
	}
	const bool Burer = Object->FindBoneByName("left_foot") != nullptr;
	const char* Idle = Burer ? "stand_idle_0" : "norm_idle_0";
	const char* Walk = Burer ? "stand_walk_fwd_0" : "norm_walk_fwd_0";
	OmfClips Source;
	if (!Source.Open(Burer ? "import/burer.omf" : "import/stalker.omf"))
	{
		return 61;
	}
	if (!Source.Import(*Object, Idle) || !Source.Import(*Object, Walk) || Source.Import(*Object, Walk))
	{
		return 62;
	}
	if (!ATools->Save("import\\motions.object") || !ATools->Load("import\\motions.object"))
	{
		return 63;
	}
	Object = ATools->CurrentObject();
	auto* Left = Object->FindBoneByName(Burer ? "left_foot" : "bip01_l_foot");
	auto* Right = Object->FindBoneByName(Burer ? "right_foot" : "bip01_r_foot");
	if (!Left || !Right)
	{
		return 64;
	}
	std::ofstream Report("import/feet.csv");
	Report << "clip,frame,lx,ly,lz,rx,ry,rz,max_step\n";
	xr_vector<Fvector> First, Previous;
	Previous.resize(Object->BoneCount());
	for (const char* Name : {Idle, Walk, Idle})
	{
		auto* Clip = Object->FindSMotionByName(Name);
		if (!Clip || Clip->FrameEnd() < 2)
		{
			return 65;
		}
		ATools->SetCurrentMotion(Name, 0);
		Object->SetActiveSMotion(Clip);
		Object->SkeletonPause(true);
		float Largest = 0.f;
		for (int Frame = 0; Frame < Clip->FrameEnd(); ++Frame)
		{
			Object->m_SMParam.t_current = Frame / Clip->FPS();
			Object->OnFrame();
			float Delta = 0.f;
			for (int Index = 0; Index < Object->BoneCount(); ++Index)
			{
				const auto& Point = Object->Bones()[Index]->_LTransform().c;
				if (!_valid(Point) || Point.square_magnitude() > 10000.f)
				{
					return 66;
				}
				if (Frame)
				{
					Delta = std::max(Delta, Point.distance_to(Previous[Index]));
				}
				Previous[Index] = Point;
			}
			if (Name == Idle && !Frame)
			{
				if (First.empty())
				{
					First = Previous;
				}
				else
				{
					for (size_t Index = 0; Index < First.size(); ++Index)
					{
						if (!First[Index].similar(Previous[Index], 0.0001f))
						{
							return 67;
						}
					}
				}
			}
			Largest = std::max(Delta, Largest);
			const auto& L = Left->_LTransform().c;
			const auto& R = Right->_LTransform().c;
			Report << Name << ',' << Frame << ',' << L.x << ',' << L.y << ',' << L.z << ',' << R.x << ',' << R.y << ',' << R.z << ',' << Delta << '\n';
		}
		Msg("* [OMF] %s frames=%d max bone step=%.5f m", Name, Clip->FrameEnd(), Largest);
	}
	Report.close();
	ATools->SetCurrentMotion(Walk, 0);
	return Report && ATools->GetCurrentMotion() == Object->FindSMotionByName(Walk) ? 0 : 68;
}
