const char* operator""_ui(const char8_t* Text, size_t)
{
	return reinterpret_cast<const char*>(Text);
}

bool Open(const xr_string& Name);

struct Chunk
{
	const u8* Start = nullptr;
	size_t Size = 0;

	u32 Word(size_t Offset) const
	{
		u32 N = 0;
		if (Offset + 4 <= Size)
		{
			memcpy(&N, Start + Offset, 4);
		}
		return N;
	}

	Chunk Find(u32 Id) const
	{
		for (size_t Pos = 0; Pos + 8 <= Size;)
		{
			const auto Key = Word(Pos), Length = Word(Pos + 4);
			Pos += 8;
			if (Length > Size - Pos)
			{
				break;
			}
			if (Key == Id)
			{
				return {Start + Pos, Length};
			}
			Pos += Length;
		}
		return {};
	}
};

// Read only vertex/index chunks. No material loads, scene mutations or editor dialogs.
class Thumbnail
{
	static constexpr int W = 192, H = 120;
	u32 Pixels[H][W] = {};
	float Depth[H][W] = {};

	void Raster(const Fvector& A, const Fvector& B, const Fvector& C, u32 Tint)
	{
		const auto N = Fvector().crossproduct(Fvector().sub(B, A), Fvector().sub(C, A));
		if (fabsf(N.z) < .00001f)
		{
			return;
		}
		const float Light = .37f + .63f * fabsf(.36f * N.x + .79f * N.y - .49f * N.z) / N.magnitude();
		auto Channel = [&](int K)
		{ return u32(((Tint >> K) & 255) * Light) << K; };
		const u32 Color = 0xff000000 | Channel(16) | Channel(8) | Channel(0);
		const int X0 = std::max(0, int(std::min({A.x, B.x, C.x}))), X1 = std::min(W - 1, int(std::max({A.x, B.x, C.x})));
		const int Y0 = std::max(0, int(std::min({A.y, B.y, C.y}))), Y1 = std::min(H - 1, int(std::max({A.y, B.y, C.y})));
		for (int Y = Y0; Y <= Y1; ++Y)
		{
			for (int X = X0; X <= X1; ++X)
			{
				const float U = ((X + .5f - A.x) * (C.y - A.y) - (Y + .5f - A.y) * (C.x - A.x)) / N.z;
				const float V = ((Y + .5f - A.y) * (B.x - A.x) - (X + .5f - A.x) * (B.y - A.y)) / N.z;
				if (U >= 0 && V >= 0 && U + V <= 1)
				{
					float Z = A.z + U * (B.z - A.z) + V * (C.z - A.z);
					if (Z > Depth[Y][X])
					{
						Depth[Y][X] = Z;
						Pixels[Y][X] = Color;
					}
				}
			}
		}
	}

public:
	bool Render(const xr_string& File, u32 Tint, ComPtr<IDirect3DTexture9>& Result)
	{
		std::ifstream Input(File.c_str(), std::ios::binary | std::ios::ate);
		const auto Length = Input.tellg();
		if (Length < 16 || Length > 128 * 1024 * 1024)
		{
			return false;
		}
		xr_vector<u8> Data(static_cast<size_t>(Length));
		if (!Input.seekg(0).read(reinterpret_cast<char*>(Data.data()), Length))
		{
			return false;
		}
		auto Parts = Chunk{Data.data(), Data.size()}.Find(0x7777).Find(0x910);
		xr_vector<Fvector> Vertices;
		xr_vector<u32> Indices;
		Fbox Bounds;
		Bounds.invalidate();
		for (u32 M = 0; M < 1024; ++M)
		{
			auto Mesh = Parts.Find(M);
			if (!Mesh.Size)
			{
				break;
			}
			auto V = Mesh.Find(0x1005), F = Mesh.Find(0x1006);
			const u32 Count = V.Word(0), Faces = F.Word(0), Offset = u32(Vertices.size());
			if (V.Size != 4 + 12ull * Count || F.Size != 4 + 24ull * Faces)
			{
				return false;
			}
			for (u32 I = 0; I < Count; ++I)
			{
				Fvector P;
				memcpy(&P, V.Start + 4 + I * 12, 12);
				if (!std::isfinite(P.x) || !std::isfinite(P.y) || !std::isfinite(P.z))
				{
					return false;
				}
				float Z = .54f * P.x + .842f * P.z;
				auto R = Point(.842f * P.x - .54f * P.z, -.924f * P.y + .383f * Z, -.383f * P.y - .924f * Z);
				Bounds.modify(R);
				Vertices.push_back(R);
			}
			for (u32 I = 0; I < Faces * 3; ++I)
			{
				u32 Index = F.Word(4 + I * 8);
				if (Index >= Count)
				{
					return false;
				}
				Indices.push_back(Index + Offset);
			}
		}
		if (Indices.empty())
		{
			return false;
		}
		const Fvector Mid = Fvector().lerp(Bounds.min, Bounds.max, .5f);
		const float Scale = .89f / std::max({.00001f, (Bounds.max.x - Bounds.min.x) / W, (Bounds.max.y - Bounds.min.y) / H});
		for (auto& V : Vertices)
		{
			V.sub(Mid).mul(Scale).add(Point(W * .5f, H * .5f, 1024));
		}
		for (size_t I = 0; I < Indices.size(); I += 3)
		{
			Raster(Vertices[Indices[I]], Vertices[Indices[I + 1]], Vertices[Indices[I + 2]], Tint);
		}
		auto& Rt = UI->Views[0].RTFreez;
		if (!Rt || !Rt->pSurface || !Rt->pSurface->GetRawTexture())
		{
			return false;
		}
		auto* Target = static_cast<IDirect3DTexture9*>(Rt->pSurface->GetRawTexture());
		ComPtr<IDirect3DDevice9> PreviewDevice;
		D3DLOCKED_RECT Lock;
		if (FAILED(Target->GetDevice(&PreviewDevice)) ||
			FAILED(PreviewDevice->CreateTexture(W, H, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &Result, nullptr)) ||
			FAILED(Result->LockRect(0, &Lock, nullptr, 0)))
		{
			return false;
		}
		for (int Y = 0; Y < H; ++Y)
		{
			memcpy(static_cast<u8*>(Lock.pBits) + Y * Lock.Pitch, Pixels[Y], W * 4);
		}
		Result->UnlockRect(0);
		return true;
	}
};

enum Category
{
	All,
	Metro,
	Static,
	Dynamic,
	Mutant,
	NPC,
	Vegetation,
	Ground,
	Weapons,
	Vehicles,
	Custom
};

const char* Title(int K)
{
	const char* En[] = {"All models", "Metro", "Static", "Dynamic", "Mutants", "NPC", "Vegetation", "Terrain", "Weapons", "Vehicles", "My models"};
	const char* Ru[] = {u8"Все модели"_ui, "Metro", u8"Статика"_ui, u8"Динамика"_ui, u8"Мутанты"_ui, "NPC", u8"Растительность"_ui, u8"Рельеф"_ui, u8"Оружие"_ui, u8"Транспорт"_ui, u8"Мои модели"_ui};
	return NetAnomaly::English() ? En[K] : Ru[K];
}

struct Entry
{
	xr_string Key;
	int Type;

	explicit Entry(const xr_string& Name)
		: Key(Name), Type(Static)
	{
		if (Key.starts_with("studio_models\\metro\\"))
		{
			Type = Key.ends_with("campfire_webp") ? Static : Mutant;
		}
		else if (Key.starts_with("studio_models\\plants\\") || Key.starts_with("vegetation\\") || Key.Contains("_detail"))
		{
			Type = Vegetation;
		}
		else if (Key.starts_with("studio_models\\"))
		{
			Type = Custom;
		}
		else if (Key.starts_with("lostzone\\actors\\") || Key == "barman")
		{
			Type = NPC;
		}
		else if (Key.starts_with("lostzone\\monsters\\") || Key == "burer")
		{
			Type = Mutant;
		}
		else if (Key.Contains("\\vehicles\\"))
		{
			Type = Vehicles;
		}
		else if (Key.Contains("\\weapons\\"))
		{
			Type = Weapons;
		}
		else if (Key.starts_with("lostzone\\"))
		{
			Type = Dynamic;
		}
		else if (Key.ends_with("_terrain"))
		{
			Type = Ground;
		}
	}

	const char* Caption() const
	{
		auto* Name = strrchr(Key.c_str(), '\\');
		Name = Name ? Name + 1 : Key.c_str();
		const char* Friendly = Name;
		if (Key.starts_with("studio_models\\metro\\"))
		{
			const char* Slugs[] = {"lostzone_toplyak", "lostzone_toplyak_d1afbc73", "lostzone_toplyak_f61e1265", "lostzone_toplyak_descendant", "lostzone_toplyak_descendant_ec0fd2e8", "lostzone_toplyak_descendant_lod1", "lostzone_toplyak_descendant_lod2", "lostzone_parusnik", "bibliotekar_novosibirsk"};
			const char* Ru[] = {u8"Король · LOD0"_ui, u8"Король · d1afbc"_ui, u8"Король · f61e12"_ui, u8"Потомок · LOD0"_ui, u8"Потомок · ec0fd2"_ui, u8"Потомок · LOD1"_ui, u8"Потомок · LOD2"_ui, u8"Парусник"_ui, u8"Библиотекарь"_ui};
			const char* En[] = {u8"King · LOD0"_ui, u8"King · d1afbc"_ui, u8"King · f61e12"_ui, u8"Spawn · LOD0"_ui, u8"Spawn · ec0fd2"_ui, u8"Spawn · LOD1"_ui, u8"Spawn · LOD2"_ui, "Sailback", "Librarian"};
			for (int I = 0; I < 9; ++I)
			{
				if (!strcmp(Name, Slugs[I]))
				{
					Friendly = Label(En[I], Ru[I]);
				}
			}
		}
		return Friendly;
	}

	bool Contains(const xr_string& Token) const
	{
		if (Token.empty() || Key.find(Token) != xr_string::npos)
		{
			return true;
		}
		if (Key.starts_with("studio_models\\metro\\"))
		{
			xr_string Text = Caption();
			NetAnomaly::CommandSearch::Fold(Text);
			return Text.find(Token) != xr_string::npos;
		}
		return false;
	}

	xr_string File() const
	{
		return "rawdata\\objects\\" + Key + ".object";
	}
};

struct Picture
{
	ComPtr<IDirect3DTexture9> Image;
	int Last = 0;
};

class Panel
{
	Plant Recipe;
	int Seed = 123;
	float Intensity = .2f;
	float Scale = 1;
	int Page = 0;
	int Kind = Metro;
	int Location = 0;
	bool Dirty = true;
	char Search[96] = {};
	xr_vector<xr_string> Maps;
	xr_vector<Entry> Items;
	xr_vector<u32> Filter;
	xr_map<xr_string, Picture> Cache;
	xr_string Current, Message;
	bool Rendered = false;

	void Scan()
	{
		Items.clear();
		Maps.clear();
		std::error_code Error;
		for (const auto& Item : Path::directory_iterator("sdk-data/Models", Error))
		{
			if (Item.path().extension() == ".lst")
			{
				Maps.emplace_back(Item.path().stem().string().c_str());
			}
		}
		std::sort(Maps.begin(), Maps.end());
		if (Location > int(Maps.size()))
		{
			Location = 0;
		}
		const Path::path Root = "rawdata/objects";
		auto Collect = [&](const char* Folder)
		{
			for (const auto& Item : Path::recursive_directory_iterator(Root / Folder, Path::directory_options::skip_permission_denied, Error))
			{
				if (Item.path().extension() == ".object")
				{
					auto Name = Item.path().lexically_relative(Root);
					Items.emplace_back(Name.replace_extension().make_preferred().string().c_str());
				}
			}
		};
		if (!Location)
		{
			Collect("studio_models");
			Collect("vegetation");
			if (Kind != Metro && Kind != Custom && Kind != Ground && Kind != Vegetation)
			{
				Collect("lostzone");
			}
			for (auto Key : {"barman", "burer"})
			{
				if (Path::exists(Root / (xr_string(Key) + ".object").c_str()))
				{
					Items.emplace_back(Key);
				}
			}
		}
		if (Location || Kind == All || Kind == Static || Kind == Vegetation || Kind == Ground)
		{
			for (size_t I = 0; I < Maps.size(); ++I)
			{
				if (Location && Location != int(I + 1))
				{
					continue;
				}
				std::ifstream Input(("sdk-data/Models/" + Maps[I] + ".lst").c_str());
				std::string Line;
				while (std::getline(Input, Line))
				{
					if (Line.empty() || Line.find("..") != std::string::npos || Line.find(':') != std::string::npos)
					{
						continue;
					}
					if (Line.starts_with("levels\\") || (Location && Line.starts_with("lostzone\\")))
					{
						Items.emplace_back(Line.c_str());
					}
				}
			}
			if (Maps.empty())
			{
				Collect("levels");
			}
		}
		Dirty = false;
		Match();
	}

	void Match()
	{
		Filter.clear();
		xr_string Token = Search;
		NetAnomaly::CommandSearch::Fold(Token);
		for (u32 I = 0; I < Items.size(); ++I)
		{
			const auto& Row = Items[I];
			if ((Kind == All || Kind == Row.Type || (Kind == Dynamic && (Row.Type == Vehicles || Row.Type == Weapons)) || (Kind == Metro && Row.Key.starts_with("studio_models\\metro\\"))) &&
				Row.Contains(Token))
			{
				Filter.push_back(I);
			}
		}
	}

	void Display(const xr_string& Name, bool Success, int Missing = 0)
	{
		if (Success)
		{
			Dirty = true;
			if (Open(Name))
			{
				Message = Missing ? Label("Missing textures, using base colour", u8"Не все текстуры найдены, использован базовый цвет"_ui) : Name.c_str();
				Current = "studio_models\\" + Name;
				return;
			}
		}
		Message = Label("Failed or cancelled. See log.", u8"Операция отменена или не удалась. Подробности в журнале."_ui);
	}

	void Select(const Entry& Row)
	{
		// Copy a map or library source only when it is opened for editing.
		if (Row.Type == Custom)
		{
			if (ExecCommand(COMMAND_LOAD, Row.File()))
			{
				Current = Row.Key;
				Message = Row.Key;
			}
			return;
		}
		auto Base = Row.Key.substr(Row.Key.find_last_of("\\") + 1);
		if (Base.length() > 72)
		{
			Base.resize(72);
		}
		const auto Name = Unique("work\\" + Base);
		std::error_code Error;
		Path::create_directories("rawdata/objects/studio_models/work", Error);
		Display(Name, Path::copy_file(Row.File().c_str(), Destination(Name).c_str(), Path::copy_options::none, Error));
	}

	void Card(const Entry& Row, float Width, float Height)
	{
		const auto At = ImGui::GetCursorScreenPos();
		const auto Size = ImVec2(Width, Height);
		ImGui::PushID(Row.Key.c_str());
		const bool Click = ImGui::InvisibleButton("asset", Size);
		const bool Hover = ImGui::IsItemHovered();
		auto* Draw = ImGui::GetWindowDrawList();
		const ImVec2 End(At.x + Width, At.y + Height);
		const float Caption = ImGui::GetFontSize() * 1.55f;

		Draw->AddRectFilled(At, End, Hover ? IM_COL32(69, 69, 67, 255) : IM_COL32(42, 43, 44, 255), 3);
		Draw->AddRectFilled(At, {End.x, End.y - Caption}, IM_COL32(31, 32, 34, 255), 3);
		if (!Cache.count(Row.Key) && !Rendered && UI->Views[0].RTFreez && UI->Views[0].RTFreez->pSurface)
		{
			Rendered = true;
			auto& Pic = Cache[Row.Key];
			const u32 Tint = Row.Type == Vegetation ? 0xb9d68e : Row.Type == Mutant ? 0xe9c5a5
															 : Row.Type == NPC		? 0xadcfda
																					: 0xd7d5cd;
			auto View = xr_make_unique<Thumbnail>();
			if (!View->Render(Row.File(), Tint, Pic.Image))
			{
				Pic.Image.Reset();
			}
		}
		if (auto Found = Cache.find(Row.Key); Found != Cache.end())
		{
			Found->second.Last = ImGui::GetFrameCount();
			if (Found->second.Image)
			{
				Draw->AddImage((ImTextureID)Found->second.Image.Get(), At, {End.x, End.y - Caption});
			}
			else
			{
				Draw->AddText({At.x + 6, At.y + 6}, 0xffaaaaaa, Label("No preview", u8"Нет превью"_ui));
			}
		}
		Draw->PushClipRect({At.x + 4, End.y - Caption}, {End.x - 3, End.y}, true);
		const char* Friendly = Row.Caption();
		Draw->AddText({At.x + 5, End.y - Caption * .84f}, IM_COL32(231, 231, 228, 255), Friendly);
		Draw->PopClipRect();
		if (Hover || Current == Row.Key)
		{
			Draw->AddRect(At, End, IM_COL32(245, 188, 93, 255), 3, 0, 1.5f);
		}
		if (Hover)
		{
			ImGui::SetTooltip("%s\n%s   |   %s", Row.Key.c_str(), Title(Row.Type), Row.Type == Custom ? Label("Open", u8"Открыть"_ui) : Label("Edit a copy", u8"Редактировать копию"_ui));
		}
		if (Click)
		{
			Select(Row);
			Current = Row.Key;
		}
		ImGui::PopID();
	}

	void Library()
	{
		Rendered = false;
		if (Cache.size() > 128)
		{
			for (auto It = Cache.begin(); It != Cache.end();)
			{
				if (It->second.Last < ImGui::GetFrameCount() - 1)
				{
					It = Cache.erase(It);
				}
				else
				{
					++It;
				}
			}
		}
		bool Reset = false;
		ImGui::SetNextItemWidth(178);
		if (ImGui::BeginCombo("##kind", Title(Kind)))
		{
			for (int I = All; I <= Custom; ++I)
			{
				if (ImGui::Selectable(Title(I), I == Kind))
				{
					Kind = I;
					if (I == Metro || I == Custom)
					{
						Location = 0;
					}
					Dirty = true;
				}
			}
			ImGui::EndCombo();
		}
		ImGui::SameLine();
		ImGui::SetNextItemWidth(186);
		auto MapName = [&](int I)
		{ return I ? Maps[I - 1].c_str() : Label("All locations", u8"Все локации"_ui); };
		if (ImGui::BeginCombo("##location", MapName(Location)))
		{
			for (int I = 0; I <= int(Maps.size()); ++I)
			{
				if (ImGui::Selectable(MapName(I), Location == I))
				{
					Location = I;
					if (I && (Kind == Metro || Kind == Custom))
					{
						Kind = All;
					}
					Dirty = true;
				}
			}
			ImGui::EndCombo();
		}
		ImGui::SameLine();
		ImGui::SetNextItemWidth(200);
		if (ImGui::InputTextWithHint("##find", Label("Search by name", u8"Поиск по названию"_ui), Search, sizeof(Search)))
		{
			Match();
			Reset = true;
		}
		ImGui::SameLine();
		if (ImGui::Button(ICON_FA_ROTATE_RIGHT "##refresh"))
		{
			Cache.clear();
			Dirty = true;
		}
		if (Dirty)
		{
			Scan();
			Reset = true;
		}
		ImGui::SameLine();
		ImGui::TextDisabled("%zu", Filter.size());
		if (!Filter.empty())
		{
			ImGui::SameLine();
			ImGui::TextDisabled("%s", Label("Click to open   /   Library sources are copied", u8"Открыть по клику   /   Для исходников создаётся копия"_ui));
		}
		if (ImGui::BeginChild("##grid", ImVec2(0, 0)))
		{
			if (Reset)
			{
				ImGui::SetScrollY(0);
			}
			if (Filter.empty())
			{
				ImGui::TextDisabled("%s", Label("No matching models", u8"По заданным фильтрам моделей нет"_ui));
			}
			const float Span = ImGui::GetContentRegionAvail().x, Gap = ImGui::GetStyle().ItemSpacing.x;
			const int Columns = std::max(1, int(Span / (ImGui::GetFontSize() * 9.7f)));
			const float Width = std::max(10.f, (Span + Gap) / Columns - Gap), Height = Width * .625f + ImGui::GetFontSize() * 1.55f;
			ImGuiListClipper List;
			List.Begin((int(Filter.size()) + Columns - 1) / Columns, Height + ImGui::GetStyle().ItemSpacing.y);
			while (List.Step())
			{
				for (int R = List.DisplayStart; R < List.DisplayEnd; ++R)
				{
					for (int C = 0; C < Columns && R * Columns + C < int(Filter.size()); ++C)
					{
						if (C)
						{
							ImGui::SameLine();
						}
						Card(Items[Filter[R * Columns + C]], Width, Height);
					}
				}
			}
		}
		ImGui::EndChild();
	}

	void Create()
	{
		auto Field = [](float W = 155.f)
		{ ImGui::SetNextItemWidth(W); };
		Field();
		const char* Types[] = {Label("Tree", u8"Дерево"_ui), Label("Shrub", u8"Куст"_ui), Label("Grass", u8"Трава"_ui), Label("Flower", u8"Цветок"_ui)};
		int Pick = Recipe.Kind;
		if (ImGui::Combo("##species", &Pick, Types, 4))
		{
			Recipe.Preset(Pick);
		}
		ImGui::SameLine();
		Field();
		ImGui::InputInt(Label("Seed", u8"Зерно"_ui), &Seed);
		ImGui::SameLine();
		if (ImGui::Button(ICON_FA_DICE "##random"))
		{
			Seed = int((u32(Seed) * 1664525u + 1013904223u) & 0x7fffffffu);
		}
		ImGui::SameLine();
		ImGui::Checkbox(Label("Autumn", u8"Осень"_ui), &Recipe.Autumn);
		ImGui::SameLine();
		if (ImGui::Button(Label("Grow model", u8"Создать растение"_ui)))
		{
			const char* Keys[] = {"tree", "shrub", "grass", "flower"};
			string64 Base;
			xr_sprintf(Base, "plants\\%s_%d", Keys[Recipe.Kind], Seed);
			auto Name = Unique(Base);
			Display(Name, Grow(Recipe, Seed, Name));
		}
		if (ImGui::BeginTable("##parameters", 3))
		{
			auto Cell = [&]()
			{ImGui::TableNextColumn();Field(std::max(80.f,ImGui::GetContentRegionAvail().x*.57f)); };
			Cell();
			ImGui::SliderFloat(Label("Height", u8"Высота"_ui), &Recipe.Height, .05f, 25.f, "%.2f m", ImGuiSliderFlags_AlwaysClamp);
			Cell();
			ImGui::SliderFloat(Label("Spread", u8"Размах"_ui), &Recipe.Spread, .06f, 1.3f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
			Cell();
			ImGui::SliderFloat(Label("Bend", u8"Наклон"_ui), &Recipe.Bend, 0, .7f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
			Cell();
			ImGui::SliderInt(Label("Stems / branches", u8"Стебли / ветви"_ui), &Recipe.Branches, 1, 80, "%d", ImGuiSliderFlags_AlwaysClamp);
			Cell();
			ImGui::SliderFloat(Label("Leaf size", u8"Размер листа"_ui), &Recipe.LeafSize, .005f, .25f, "%.3f", ImGuiSliderFlags_AlwaysClamp);
			if (Recipe.Kind == 2 || Recipe.Kind == 3)
			{
				Cell();
				ImGui::SliderInt(Label("Segments", u8"Сегменты"_ui), &Recipe.Segments, 3, 16, "%d", ImGuiSliderFlags_AlwaysClamp);
			}
			if (Recipe.Kind == 2)
			{
				Cell();
				ImGui::SliderInt(Label("Blades", u8"Травинки"_ui), &Recipe.Leaves, 2, 16, "%d", ImGuiSliderFlags_AlwaysClamp);
				Cell();
				ImGui::SliderFloat(Label("Seed heads", u8"Колоски"_ui), &Recipe.Heads, 0.f, 1.f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
			}
			if (Recipe.Kind == 3)
			{
				const char* Colors[] = {Label("Ivory", u8"Кремовый"_ui), Label("Scarlet", u8"Алый"_ui), Label("Violet", u8"Фиолетовый"_ui), Label("Amber", u8"Янтарный"_ui), Label("Rose", u8"Розовый"_ui)};
				Cell();
				ImGui::Combo(Label("Petal colour", u8"Окрас"_ui), &Recipe.Palette, Colors, 5);
				Cell();
				ImGui::SliderInt(Label("Rows", u8"Ярусы"_ui), &Recipe.Rows, 1, 4, "%d", ImGuiSliderFlags_AlwaysClamp);
				Cell();
				ImGui::SliderFloat(Label("Cup", u8"Изгиб"_ui), &Recipe.Cup, -.5f, 1.3f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
			}
			if (Recipe.Kind != 2)
			{
				Cell();
				ImGui::SliderFloat(Label("Thickness", u8"Толщина"_ui), &Recipe.Thickness, .003f, .08f, "%.3f", ImGuiSliderFlags_AlwaysClamp);
				Cell();
				ImGui::SliderInt(Recipe.Kind == 3 ? Label("Petals", u8"Лепестки"_ui) : Label("Twigs", u8"Ответвления"_ui), &Recipe.Twigs, 2, 14, "%d", ImGuiSliderFlags_AlwaysClamp);
				Cell();
				ImGui::SliderInt(Label("Leaves", u8"Листья"_ui), &Recipe.Leaves, 1, 20, "%d", ImGuiSliderFlags_AlwaysClamp);
				Cell();
				ImGui::SliderInt(Label("Radial sides", u8"Грани ствола"_ui), &Recipe.Sides, 3, 14, "%d", ImGuiSliderFlags_AlwaysClamp);
			}
			ImGui::EndTable();
		}
	}

	void Variants()
	{
		auto* Source = ATools->CurrentObject();
		if (!Source || !Source->MeshCount() || (!Source->BoneCount() && Source->IsDynamic()))
		{
			ImGui::TextWrapped("%s", Label("Open a static or rigged mesh first.", u8"Откройте статический меш или персонажа со скелетом."_ui));
			return;
		}
		if (Source->BoneCount())
		{
			ImGui::TextWrapped("%s", Label("Body shape only. Skeleton and weights stay intact. Check clothing, animation and collision.", u8"Меняется только форма тела. Скелет и веса сохраняются. Проверьте одежду, движения и коллизию."_ui));
		}
		else
		{
			ImGui::TextDisabled("%s", Label("Proportions, taper, twist and bend. Preserves materials and topology.", u8"Пропорции, сужение, скручивание и изгиб. Материалы и топология сохраняются."_ui));
		}
		ImGui::SetNextItemWidth(158);
		ImGui::InputInt(Label("Seed", u8"Зерно"_ui), &Seed);
		ImGui::SameLine();
		ImGui::SetNextItemWidth(190);
		ImGui::SliderFloat(Label("Strength", u8"Сила"_ui), &Intensity, .01f, .55f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
		ImGui::SameLine();
		if (ImGui::Button(Label("Create variant", u8"Создать вариант"_ui)))
		{
			string64 Base;
			xr_sprintf(Base, "variants\\shape_%d", Seed);
			auto Name = Unique(Base);
			Display(Name, Variation(*Source, Seed, Intensity, Name));
			Seed = int((u32(Seed) + 1) & 0x7fffffff);
		}
	}

#include "ModelControls.inl"
	void ImportPage()
	{
		ImGui::TextWrapped("%s", Label("Static copy with UV0 and base colour. Rig, clips and PBR channels stay in the source file.", u8"Статическая копия с UV0 и базовым цветом. Скелет, клипы и каналы PBR остаются в исходном файле."_ui));
		ImGui::SetNextItemWidth(140);
		ImGui::DragFloat(Label("Scale", u8"Масштаб"_ui), &Scale, .01f, .001f, 1000.f, "%.3f", ImGuiSliderFlags_AlwaysClamp);
		ImGui::SameLine();
		if (ImGui::Button(Label("Choose a 3D file...", u8"Выбрать 3D-файл..."_ui)))
		{
			wchar_t File[2048] = {};
			OPENFILENAMEW Dialog = {};
			Dialog.lStructSize = sizeof(Dialog);
			Dialog.hwndOwner = GetActiveWindow();
			Dialog.lpstrFile = File;
			Dialog.nMaxFile = 2048;
			Dialog.lpstrFilter = L"3D models\0*.glb;*.gltf;*.fbx;*.obj;*.dae;*.3ds;*.stl;*.ply;*.lwo;*.x;*.ase;*.blend;*.3mf;*.dxf;*.off;*.ifc;*.md5mesh;*.smd;*.b3d;*.ms3d;*.x3d\0Assimp (*.*)\0*.*\0";
			Dialog.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST;
			if (GetOpenFileNameW(&Dialog))
			{
				Path::path Input(File);
				xr_string Stem;
				for (wchar_t C : Input.stem().wstring())
				{
					if (Stem.size() < 55 && ((C >= 'a' && C <= 'z') || (C >= 'A' && C <= 'Z') || (C >= '0' && C <= '9') || C == '_'))
					{
						Stem.push_back(char(C));
					}
				}
				xr_strlwr(Stem);
				auto Name = Unique("imports\\model_" + Stem);
				int Missing = 0;
				auto Done = Import(Input, Name, Scale, Missing);
				Display(Name, Done, Missing);
			}
		}
		ImGui::SameLine();
		ImGui::TextDisabled("GLB   glTF   FBX   OBJ   DAE   3DS   STL   PLY   LWO   ...");
	}

public:
	bool Draw()
	{
		const char* Tabs[] = {Label("Catalog", u8"Каталог"_ui), Label("Import 3D", u8"Импорт 3D"_ui), Label("Vegetation", u8"Растительность"_ui), Label("Variants", u8"Варианты"_ui), Label("Mesh & timeline", u8"Меш и анимация"_ui), Label("Transform", u8"Трансформация"_ui), Label("Motion generator", u8"Генератор движений"_ui)};
		for (int I = 0; I < 7; ++I)
		{
			if (I)
			{
				ImGui::SameLine();
			}
			if (Page == I)
			{
				ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(248, 199, 112, 255));
			}
			bool Chosen = ImGui::Button(Tabs[I]);
			if (Page == I)
			{
				ImGui::PopStyleColor();
			}
			if (Chosen)
			{
				Page = I;
			}
		}
		if (!Message.empty() && Page != 4)
		{
			ImGui::SameLine();
			ImGui::TextDisabled("%s", Message.c_str());
		}
		ImGui::Separator();
		switch (Page)
		{
			case 0:
				Library();
				break;
			case 1:
				ImportPage();
				break;
			case 2:
				Create();
				break;
			case 3:
				Variants();
				break;
			case 5:
				Modify();
				break;
			case 6:
				Animate();
				break;
			default:
				return false;
		}
		return true;
	}
	void ShowImport() { Page = 1; }
};
Panel* Browser = nullptr;
