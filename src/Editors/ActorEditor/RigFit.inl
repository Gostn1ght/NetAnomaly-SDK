// Fit a closed upper-body cycle to a pose. Root and support ancestors never receive procedural keys.
struct RigFit
{
	int Head = -1;
	int Neck = -1;
	int Chest = -1;
	int Supports = 0;
	int Frames = 0;
	float Height = .0f;
	float Drift = .0f;
	float Reach = .0f;
	xr_vector<u8> Locked;
	xr_vector<int> Feet;
	xr_vector<Fvector> Angles, Offsets;
	xr_vector<Fmatrix> World;
	xr_string Reason;

	bool Reject(const char* English, const char8_t* Russian)
	{
		Reason = Label(English, reinterpret_cast<const char*>(Russian));
		return false;
	}

	bool Prepare(CEditableObject& Object, int Override, CSMotion* Pose, float Time)
	{
		const int Count = Object.BoneCount();
		if (Count < 2 || Count > 512 || (Pose && Pose->BoneMotions().size() != Count))
		{
			return Reject("An editable skeleton is required.", u8"Нужен редактируемый скелет.");
		}
		Locked.assign(Count, false);
		Locked[0] = true;
		World.resize(Count);
		Angles.resize(Count);
		Offsets.resize(Count);
		Height = Object.GetBox().max.y - Object.GetBox().min.y;
		if (Height < .001f || !std::isfinite(Height))
		{
			return Reject("Invalid object dimensions.", u8"Неверные размеры объекта.");
		}
		float Floor = FLT_MAX;
		int Matches = 0;
		for (int I = 0; I < Count; ++I)
		{
			auto* Bone = Object.Bones()[I];
			int Parent = Bone->Parent() ? Bone->Parent()->SelfID : -1;
			if (Parent >= I || (I && Parent < 0) || Bone->SelfID != I)
			{
				return Reject("Invalid bone hierarchy.", u8"Нарушена иерархия костей.");
			}
			xr_string Key = *Bone->Name();
			xr_strlwr(Key);
			if (Pose)
			{
				if (Pose->BoneMotions()[I].name != Bone->Name() || Pose->GetMotionFlags(I).is(st_BoneMotion::flWorldOrient))
				{
					return Reject("Use bind pose or a local-space clip.", u8"Выберите исходную позу или клип с локальными вращениями.");
				}
				Pose->_Evaluate(I, Time, Offsets[I], Angles[I]);
			}
			else
			{
				Offsets[I] = Bone->_RestOffset();
				Angles[I] = Bone->_RestRotate();
			}
			auto& M = World[I];
			M.setXYZi(Angles[I]);
			M.c = Offsets[I];
			if (Parent >= 0)
			{
				M.mulA_43(World[Parent]);
			}
			Floor = std::min(Floor, M.c.y);
			if (Key == "head" || Key.ends_with("_head") || Key.ends_with(" head") || Key.ends_with(":head") || Key == "head_01")
			{
				Head = I;
				++Matches;
			}
			if (Key.Contains("foot") || Key.Contains("toe") || Key.Contains("paw") || Key.Contains("hoof") || Key.Contains("ankle"))
			{
				Feet.push_back(I);
			}
		}
		if (Override > 0 && Override < Count)
		{
			Head = Override;
		}
		else if (Matches != 1)
		{
			return Reject("Choose the head bone explicitly.", u8"Выберите кость головы вручную.");
		}
		for (int I = 1; I < Count; ++I)
		{
			if (World[I].c.y <= Floor + Height * .075f && std::find(Feet.begin(), Feet.end(), I) == Feet.end())
			{
				Feet.push_back(I);
			}
		}
		Supports = int(Feet.size());
		for (int I : Feet)
		{
			for (auto* Bone = Object.Bones()[I]; Bone; Bone = Bone->Parent())
			{
				Locked[Bone->SelfID] = true;
			}
		}
		if (Head <= 0 || Locked[Head])
		{
			return Reject("Head overlaps a support chain.", u8"Выбранная кость входит в опорную цепь.");
		}
		for (auto* Bone = Object.Bones()[Head]->Parent(); Bone && !Locked[Bone->SelfID]; Bone = Bone->Parent())
		{
			xr_string Key = *Bone->Name();
			xr_strlwr(Key);
			if (Neck < 0 && Key.Contains("neck"))
			{
				Neck = Bone->SelfID;
			}
			if (Chest < 0 && (Key.Contains("spine") || Key.Contains("chest") || Key.Contains("thorax")))
			{
				Chest = Bone->SelfID;
			}
		}
		Reach = World[Head].c.distance_to(World[Chest >= 0 ? Chest : Object.Bones()[Head]->Parent()->SelfID].c);
		return true;
	}

	bool Verify(CEditableObject& Object, CSMotion& Clip)
	{
		xr_vector<Fvector> Last(World.size());
		float Peak = 0;
		xr_vector<Fvector> PriorUp(World.size()), PriorForward(World.size());
		Drift = 0;
		for (int F = 0; F <= Frames; ++F)
		{
			for (u32 I = 0; I < World.size(); ++I)
			{
				Fmatrix M;
				Object.GetBoneWorldTransform(I, F / 30.f, &Clip, M);
				if (!_valid(M.c) || !_valid(M.i) || !_valid(M.j) || !_valid(M.k))
				{
					return false;
				}
				float Displacement = M.c.distance_to(World[I].c);
				if (Locked[I])
				{
					Drift = std::max(Drift, Displacement);
				}
				if ((F && Last[I].distance_to(M.c) > Height * .029f) || Displacement > Height * .16f ||
					((F == 0 || F == Frames) && (Displacement > Height * .0001f || !M.i.similar(World[I].i, .0005f) || !M.j.similar(World[I].j, .0005f))))
				{
					return false;
				}
				if (F && (PriorUp[I].distance_to(M.j) > .085f || PriorForward[I].distance_to(M.k) > .085f))
				{
					return false;
				}
				PriorUp[I] = M.j;
				PriorForward[I] = M.k;
				Last[I] = M.c;
				if (I == Head)
				{
					Peak = std::max(Peak, M.k.distance_to(World[I].k) + M.j.distance_to(World[I].j));
				}
			}
		}
		return Peak > .001f && Drift < std::max(.00001f, Height * .00001f);
	}

	bool Create(CEditableObject& Object, int Mode, int Override, float Strength, float Speed, CSMotion* Pose, float Time)
	{
		if (!Prepare(Object, Override, Pose, Time))
		{
			return false;
		}
		const float Period = std::clamp(sqrtf(Height / 1.76f), .65f, 1.55f) * (Mode ? 3.8f : 3.1f) / Speed;
		Frames = std::clamp(int(Period * 30 + .5f), 36, 240);
		const float Gain = Strength * std::clamp(Height / (4.f * std::max(.001f, Reach)), .42f, 1.2f);
		auto* Clip = new CSMotion();
		string64 Name;
		for (int I = 1;; ++I)
		{
			xr_sprintf(Name, "studio_%s_%02d", Mode ? "look" : "idle", I);
			if (!Object.FindSMotionByName(Name))
			{
				break;
			}
		}
		Clip->SetName(Name);
		Clip->SetParam(0, Frames, 30.f);
		Clip->m_Flags.set(esmStopAtEnd, false);
		for (int I = 0; I < Object.BoneCount(); ++I)
		{
			Clip->add_empty_motion(Object.BoneNameByID(I));
			auto& Track = Clip->BoneMotions().back();
			const bool Active = (I == Head || I == Chest || I == Neck);
			const int Steps = Active ? 32 : 1;
			auto Previous = Angles[I];
			for (int K = 0; K <= Steps; ++K)
			{
				const float Phase = 6.283185307f * K / Steps;
				auto R = Angles[I];
				if (Active && K && K != Steps)
				{
					const float Breath = (1 - cosf(Phase)) * .5f;
					const float Look = Mode ? sinf(Phase) * (.8f - .42f * cosf(Phase)) : .06f * sinf(Phase) * Breath;
					const float Yaw = Look * Gain * deg2rad(I == Head ? (Neck < 0 ? 23.f : 15.f) : I == Neck ? 8.f
																											 : 2.f);
					const float Pitch = Breath * Gain * deg2rad(I == Head ? (Mode ? 3.f : -1.6f) : I == Neck ? -.55f
																											 : 1.18f);
					auto& Parent = World[Object.Bones()[I]->Parent()->SelfID];
					Fmatrix Inv, Delta, Turn, Tilt;
					Inv.invert(Parent);
					Fvector Up, Right;
					Inv.transform_dir(Up, Point(0, 1, 0));
					Inv.transform_dir(Right, Point(1, 0, 0));
					Turn.rotation(Up.normalize_safe(), Yaw);
					Tilt.rotation(Right.normalize_safe(), Pitch);
					Delta.setXYZi(R);
					Delta.mulA_43(Tilt);
					Delta.mulA_43(Turn);
					// Fit on the original Euler branch, including rigs authored at a pitch singularity.
					// Coordinate descent minimizes axis error without switching to an equivalent 180-degree representation.
					for (int Pass = 0; Pass < 8; ++Pass)
					{
						for (int D = 0; D < 3; ++D)
						{
							Fmatrix Base, Probe;
							Base.setXYZi(R);
							Fvector Step = R;
							Step[D] += .002f;
							Probe.setXYZi(Step);
							auto Project = [](const Fvector& Goal, const Fvector& From, const Fvector& To)
							{
								return Fvector().sub(Goal, From).dotproduct(Fvector().sub(To, From));
							};
							float Change = Project(Delta.i, Base.i, Probe.i) + Project(Delta.j, Base.j, Probe.j) + Project(Delta.k, Base.k, Probe.k);
							R[D] = std::clamp(R[D] + Change * 250.f, Angles[I][D] - .58f, Angles[I][D] + .58f);
						}
					}
				}
				if (R.distance_to(Previous) > .48f)
				{
					xr_delete(Clip);
					return Reject("Pose near rotation singularity. Select a different frame.", u8"Неустойчивое вращение. Выберите другую позу.");
				}
				const auto& P = Offsets[I];
				const float Values[] = {P.x, P.y, P.z, R.y, R.x, R.z};
				for (int Channel = 0; Channel < ctMaxChannel; ++Channel)
				{
					if (!K || K == Steps || Channel >= ctRotationH)
					{
						Track.envs[Channel]->InsertKey((Frames / 30.f) * K / Steps, Values[Channel]);
					}
				}
				Previous = R;
			}
		}
		if (!Verify(Object, *Clip))
		{
			xr_delete(Clip);
			return Reject("Support, rotation or seam check failed.", u8"Не пройдена проверка опоры, вращения или стыка цикла.");
		}
		Object.SMotions().push_back(Clip);
		ATools->OnMotionKeysModified();
		ATools->UpdateProperties();
		ATools->SetCurrentMotion(Clip->Name(), 0);
		ATools->PlayMotion();
		Msg("* [Workshop] clip %s bones=%d head=%d neck=%d chest=%d support=%d frames=%d drift=%.8f", Name, Object.BoneCount(), Head, Neck, Chest, Supports, Frames, Drift);
		Reason = Name;
		return true;
	}
};
