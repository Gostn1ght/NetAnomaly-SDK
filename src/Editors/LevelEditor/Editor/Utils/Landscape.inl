#pragma once
#include <string_view>

namespace Landscape
{
	using StaticDent::Utf8;
	using NetAnomaly::Label;

	struct Settings
	{
		bool Visible = false;
		bool Focus = false;
		bool Pending = false;
		int Tab = 0;
		int Mode = 0;
		float Radius = 6.f;
		float Amount = .35f;
		float Height = 0.f;
		float Strength = .6f;
		float Width = 32.f;
		float Length = 32.f;
		int Cells = 32;
		Fvector Center{0,0,0};
		xr_string Message;
		xr_string Name;
		xr_string Reference;
		StaticDent::Brush Stroke;
	};
	static Settings State;

	static bool Ready()
	{
		return UI && !UI->IsLoading && !StudioWalk::IsActive() && !CViewportMesh::Active() && StaticDent::Available();
	}

	static bool Ground(CSceneObject* Item)
	{
		if (!Item || !Item->Visible() || !Item->GetReference())
		{
			return false;
		}
		const std::string_view Name(Item->RefName());
		if (Name.ends_with("_terrain") || Name.starts_with("edits\\land_"))
		{
			return true;
		}
		for (auto* Mesh : Item->GetReference()->Meshes())
		{
			if (Mesh->Name() == "landGrid")
			{
				return true;
			}
		}
		for (auto* Material : Item->m_Surfaces)
		{
			if (Material && Material->_Texture() && std::string_view(Material->_Texture()).starts_with("terrain\\"))
			{
				return true;
			}
		}
		return false;
	}

	static CSceneObject* Target()
	{
		auto* Selected = StaticDent::Selected();
		return Ground(Selected) ? Selected : nullptr;
	}

	static void Select(CSceneObject* Item)
	{
		Scene->SelectObjects(false, OBJCLASS_SCENEOBJECT);
		Item->Select(1);
		UI->RedrawScene();
	}

	static void Cancel()
	{
		State.Stroke.Stroke.clear();
		State.Pending = false;
	}

	void Open()
	{
		Cancel();
		State.Visible = State.Focus = true;
		State.Tab = 0;
		State.Message.clear();
	}

	void Menu()
	{
		if (ImGui::MenuItem(Label(ICON_FA_PAINTBRUSH "  Landscape###LandscapeMenu", ICON_FA_PAINTBRUSH "  " "\xd0\xa0\xd0\xb5\xd0\xbb\xd1\x8c\xd0\xb5\xd1\x84###LandscapeMenu")))
		{
			Open();
		}
	}

	static CSceneObject* Add(const Fvector& Center, float Width, float Length, int Cells, CSceneObject* Neighbor = nullptr, int Edge = 0)
	{
		if (!Ready() || !(Width >= 1 && Width <= 1024 && Length >= 1 && Length <= 1024) ||
			Cells < 2 || Cells > 128 || !(fabsf(Center.x) <= 50000 && fabsf(Center.y) <= 50000 && fabsf(Center.z) <= 50000))
		{
			return nullptr;
		}
		const char* Texture = "grnd\\grnd_earth_02";
		if (!FS.exist("$game_textures$", "grnd\\grnd_earth_02.dds"))
		{
			return nullptr;
		}
		const int Row = Cells + 1;
		xr_vector<Fvector> Vertices(Row * Row);
		xr_vector<st_Face> Faces(2 * Cells * Cells);
		for (int Z = 0; Z <= Cells; ++Z)
		{
			for (int X = 0; X <= Cells; ++X)
			{
				const int I = Z * Row + X;
				float Y = 0;
				if (Neighbor)
				{
					const int Border = Edge == 0 ? Z * Row : Edge == 1 ? Z * Row + Cells : Edge == 2 ? X : Cells * Row + X;
					const float Falloff = float(Edge == 0 ? X : Edge == 1 ? Cells - X : Edge == 2 ? Z : Cells - Z) / Cells;
					Y = Neighbor->GetReference()->Meshes()[0]->GetVertices()[Border].y * Neighbor->GetScale().y * Falloff;
				}
				Vertices[I].set((float(X) / Cells - .5f) * Width, Y, (float(Z) / Cells - .5f) * Length);
				if (X == Cells || Z == Cells)
				{
					continue;
				}
				const int Indices[] = {I, I + Row, I + 1, I + 1, I + Row, I + Row + 1};
				for (int K = 0; K < 6; ++K)
				{
					auto& Pair = Faces[(Z * Cells + X) * 2 + K / 3].pv[K % 3];
					Pair.pindex = Pair.vmref = Indices[K];
				}
			}
		}

		FILETIME Time;
		GetSystemTimeAsFileTime(&Time);
		string128 Ref;
		xr_sprintf(Ref, "edits\\land_%08x%08x", Time.dwHighDateTime, Time.dwLowDateTime);
		string_path Path, Dir;
		FS.update_path(Dir, _objects_, "edits\\");
		if (!CreateDirectoryA(Dir, nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
		{
			return nullptr;
		}
		FS.update_path(Path, _objects_, (xr_string(Ref) + ".object").c_str());
		if (GetFileAttributesA(Path) != INVALID_FILE_ATTRIBUTES || (GetFileAttributesA(Dir) & FILE_ATTRIBUTE_REPARSE_POINT))
		{
			return nullptr;
		}
		CEditableObject Model(Ref);
		auto* Mesh = new CEditableMesh(&Model);
		Model.AppendMesh(Mesh);
		Mesh->SetName("landGrid");
		Mesh->Create(Faces.data(), u32(Faces.size()), Vertices.data(), u32(Vertices.size()), nullptr, 0);
		auto* UV = new st_VMap("Texture", vmtUV, false);
		Mesh->m_VMaps.push_back(UV);
		Mesh->m_VMRefs.resize(Vertices.size());
		for (u32 I = 0; I < Vertices.size(); ++I)
		{
			UV->appendUV((Center.x + Vertices[I].x) / 4.f, -(Center.z + Vertices[I].z) / 4.f);
			UV->appendVI(int(I));
			auto& Entry = Mesh->m_VMRefs[I];
			Entry.count = 1;
			Entry.pts = xr_alloc<st_VMapPt>(1);
			Entry.pts[0].vmap_index = 0;
			Entry.pts[0].index = I;
		}
		auto* Surface = Mesh->GetSurfaceByFaceID(0);
		Surface->SetName("ground");
		Surface->SetShader("default");
		Surface->SetShaderXRLC("default");
		Surface->SetGameMtl("default");
		Surface->SetTexture(Texture);
		Surface->SetVMap("Texture");
		Surface->SetFVF(D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_TEX1);
		Model.UpdateBox();
		if (!Model.Save(Path))
		{
			return nullptr;
		}
		FS.rescan_path(Dir, true, false);
		string256 Name;
		Scene->GenObjectName(OBJCLASS_SCENEOBJECT, Name, "landscape");
		auto* Item = new CSceneObject(nullptr, Name);
		if (!Item->SetReference(Ref) || !Item->Valid())
		{
			xr_delete(Item);
			return nullptr;
		}
		Item->SetPosition(Center);
		Item->SetLoadedState();
		if (!Scene->GetUndoCount())
		{
			Scene->UndoSave();
		}
		Scene->SelectObjects(false, OBJCLASS_SCENEOBJECT);
		Scene->AppendObject(Item, true);
		Select(Item);
		return Item;
	}

	static bool Aligned(CSceneObject* Item)
	{
		return Item && !StaticDent::Check(Item) && Item->GetRotation().square_magnitude() < .000001f &&
			Item->GetScale().x > .001f && Item->GetScale().z > .001f && Item->GetScale().y > .001f;
	}

	static int Grid(CSceneObject* Item)
	{
		if (!Aligned(Item) || Item->GetReference()->MeshCount() != 1)
		{
			return 0;
		}
		auto* Mesh = Item->GetReference()->Meshes()[0];
		const int Row = int(sqrtf(float(Mesh->GetVCount())));
		return Mesh->Name() == "landGrid" && Row >= 3 && Row <= 129 && Row * Row == Mesh->GetVCount() ? Row - 1 : 0;
	}

	static CSceneObject* Extend(CSceneObject* Item, int Edge)
	{
		const int Cells = Grid(Item);
		if (!Cells)
		{
			return nullptr;
		}
		Fvector Size, Center = Item->GetPosition();
		Item->GetReference()->GetBox().getsize(Size);
		Size.mul(Item->GetScale());
		const int Axis = Edge < 2 ? 0 : 2;
		Center[Axis] += Edge % 2 ? Size[Axis] : -Size[Axis];
		return Add(Center, Size.x, Size.z, Cells, Item, Edge);
	}

	static bool Stretch(CSceneObject* Item, float X, float Z, int Edge = -1)
	{
		if (!Ready() || !Aligned(Item) || !(X >= .05f && X <= 10 && Z >= .05f && Z <= 10))
		{
			return false;
		}
		Fvector Scale = Item->GetScale();
		Scale.x *= X;
		Scale.z *= Z;
		if (Scale.x > 1000 || Scale.z > 1000 || Scale.x < .005f || Scale.z < .005f)
		{
			return false;
		}
		if (!Scene->GetUndoCount())
		{
			Scene->UndoSave();
		}
		if (Edge >= 0)
		{
			const int Axis = Edge < 2 ? 0 : 2;
			const Fbox& Box = Item->GetReference()->GetBox();
			const float Anchor = Edge % 2 ? Box.min[Axis] : Box.max[Axis];
			Fvector P = Item->GetPosition();
			P[Axis] += (Item->GetScale()[Axis] - Scale[Axis]) * Anchor;
			Item->SetPosition(P);
		}
		Item->SetScale(Scale);
		Item->UpdateTransform(true);
		Scene->GetOTool(OBJCLASS_SCENEOBJECT)->SetChanged(true);
		Scene->UndoSave();
		UI->UpdateScene();
		return true;
	}

	static bool Hit(CSceneObject* Item, int X, int Y, Fvector& Point)
	{
		Ivector2 Pixel;
		Pixel.set(X, Y);
		Fvector Origin, Direction;
		UI->Views[0].m_Camera.MouseRayFromPoint(Origin, Direction, Pixel);
		float Range = 5000.f;
		SRayPickInfo Pick;
		Pick.inf.range = Range;
		if (!Item->RayPick(Range, Origin, Direction, &Pick))
		{
			return false;
		}
		Fvector World;
		World.mad(Origin, Direction, Pick.inf.range);
		Item->_ITransform().transform_tiny(Point, World);
		return std::isfinite(Point.x) && std::isfinite(Point.y) && std::isfinite(Point.z);
	}

	static bool Commit(CSceneObject* Item, StaticDent::Brush& Brush)
	{
		xr_string Result;
		if (const char* Issue = StaticDent::Apply(Item, Brush, Result))
		{
			State.Message = Issue;
			Msg("! [Landscape] %s", Issue);
			return false;
		}
		State.Message = Label("Stroke applied. Ctrl+Z to undo.", Utf8(u8"Мазок применён. Ctrl+Z — отменить."));
		return true;
	}

	static void Draw(ImVec2 Pos, ImVec2 Size, float Top);

	bool Canvas(ImVec2 Pos, ImVec2 Size, float Top)
	{
		if (State.Visible && !StudioWalk::IsActive())
		{
			Draw(Pos, Size, Top);
		}
		if (!State.Visible || State.Tab != 0 || !Ready() || UI->Views[0].m_Camera.IsMoving() || Size.y <= Top + 1)
		{
			Cancel();
			return false;
		}
		auto* Item = Target();
		if (!Item || !Aligned(Item))
		{
			Cancel();
			return false;
		}
		if (State.Name != Item->GetName() || State.Reference != Item->RefName())
		{
			Cancel();
			State.Name = Item->GetName();
			State.Reference = Item->RefName();
		}
		auto& Brush = State.Stroke;
		if (ImGui::IsKeyPressed(ImGuiKey_Escape))
		{
			Cancel();
			State.Tab = 1;
			return false;
		}
		if (ImGui::IsMouseDown(ImGuiMouseButton_Right))
		{
			Cancel();
			return false;
		}
		ImGui::SetCursorScreenPos({Pos.x, Pos.y + Top});
		ImGui::InvisibleButton("##LandStroke", {Size.x, Size.y - Top});
		const ImVec2 Mouse = ImGui::GetMousePos();
		const bool Down = ImGui::IsItemActive() && ImGui::IsMouseDown(0);
		Fvector Point;
		if ((ImGui::IsItemHovered() || Down) && Mouse.x >= Pos.x && Mouse.x < Pos.x + Size.x &&
			Mouse.y >= Pos.y + Top && Mouse.y < Pos.y + Size.y &&
			Hit(Item, int(Mouse.x - Pos.x), int(Mouse.y - Pos.y), Point))
		{
			const auto& Scale = Item->GetScale();
			const float R = State.Radius;
			auto* Draw = ImGui::GetWindowDrawList();
			Draw->PushClipRect({Pos.x, Pos.y + Top}, {Pos.x + Size.x, Pos.y + Size.y}, true);
			ImVec2 Last;
			bool Valid = false;
			const u32 Color = IM_COL32(255, 191, 76, 255);
			for (int I = 0; I <= 48; ++I)
			{
				const float Angle = PI_MUL_2 * I / 48.f;
				Fvector Local = Point, World;
				Local.x += R * cosf(Angle) / Scale.x;
				Local.z += R * sinf(Angle) / Scale.z;
				Item->_Transform().transform_tiny(World, Local);
				const auto& M = Device.mFullTransform;
				const float W = World.x * M._14 + World.y * M._24 + World.z * M._34 + M._44;
				if (W < .01f)
				{
					Valid = false;
					continue;
				}
				Fvector Projected;
				M.transform(Projected, World);
				const ImVec2 Next(Pos.x + (1 + Projected.x) * Size.x * .5f, Pos.y + (1 - Projected.y) * Size.y * .5f);
				if (Valid)
				{
					Draw->AddLine(Last, Next, Color, 2.f);
				}
				Last = Next;
				Valid = true;
			}
			Draw->AddCircleFilled(Mouse, 3.f, Color);
			Draw->PopClipRect();
			if (Down && Brush.Stroke.size() < 128)
			{
				if (Brush.Stroke.empty())
				{
					Brush.Terrain = true;
					Brush.point = Point;
					Brush.Flatten = State.Mode == 2;
					Brush.Target = (State.Height - Item->GetPosition().y) / Scale.y;
					Brush.Strength = State.Strength;
					Brush.Scale = Scale;
					Brush.radius = R;
					Brush.depth = (State.Mode == 1 ? 1.f : -1.f) * std::min(.35f * R, State.Amount) / Scale.y;
				}
				Fvector Delta;
				Delta.sub(Point, Brush.Stroke.empty() ? Point : Brush.Stroke.back()).mul(Scale);
				Delta.y = 0.f;
				if (Brush.Stroke.empty() || Delta.square_magnitude() > R * R * .04f)
				{
					Brush.Stroke.push_back(Point);
				}
			}
		}
		if (!Brush.Stroke.empty() && ImGui::IsMouseReleased(0))
		{
			State.Pending = true;
		}
		return true;
	}

	static void Panel()
	{
		if (!Ready())
		{
			Cancel();
			ImGui::TextWrapped("%s", Label("Return to the level viewport.", Utf8(u8"Вернитесь в 3D-вид уровня.")));
			return;
		}
		auto* Item = Target();
		if (State.Pending)
		{
			if (Item && State.Name == Item->GetName() && State.Reference == Item->RefName())
			{
				Commit(Item, State.Stroke);
			}
			Cancel();
		}
		const auto Button = [](const char* Name) { return ImGui::Button(Name, {-1, 0}); };
		const auto Choice = [](const char* Name, int& Current, int Value)
		{
			if (Value)
			{
				ImGui::SameLine();
			}
			if (Current == Value)
			{
				ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(151, 99, 32, 255));
			}
			const bool Click = ImGui::Button(Name, { (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x * (2 - Value)) / (3 - Value), 0 });
			if (Current == Value)
			{
				ImGui::PopStyleColor();
			}
			if (Click)
			{
				Cancel();
				Current = Value;
				State.Message.clear();
			}
		};
		Choice(Label("Brush", Utf8(u8"Кисть")), State.Tab, 0);
		Choice(Label("Resize", Utf8(u8"Размер")), State.Tab, 1);
		Choice(Label("+ Terrain", Utf8(u8"+ Участок")), State.Tab, 2);
		ImGui::Spacing();
		if (State.Tab != 2)
		{
			ImGui::SetNextItemWidth(-1.f);
			if (ImGui::BeginCombo("##ground", Item ? Item->GetName() : Label("Select terrain", Utf8(u8"Выбрать террейн"))))
			{
				for (auto* Object : Scene->ListObj(OBJCLASS_SCENEOBJECT))
				{
					auto* Candidate = static_cast<CSceneObject*>(Object);
					if (Ground(Candidate) && ImGui::Selectable(Candidate->GetName(), Candidate == Item))
					{
						Select(Candidate);
						Item = Candidate;
						State.Message.clear();
					}
				}
				ImGui::EndCombo();
			}
			if (!Item && Button(Label("Find map terrain", Utf8(u8"Найти рельеф карты"))))
			{
				for (auto* Object : Scene->ListObj(OBJCLASS_SCENEOBJECT))
				{
					auto* Candidate = static_cast<CSceneObject*>(Object);
					if (Ground(Candidate))
					{
						Select(Candidate);
						Item = Candidate;
						break;
					}
				}
			}
			if (!Item)
			{
				ImGui::TextWrapped("%s", Label("Pick a terrain mesh or create a patch.", Utf8(u8"Выберите рельеф из списка или создайте участок.")));
			}
			else if (!Aligned(Item))
			{
				const char* Issue = StaticDent::Check(Item);
				ImGui::TextWrapped("%s", Issue ? Issue : Label("Reset object rotation first.", Utf8(u8"Сначала сбросьте поворот объекта.")));
			}
		}
		ImGui::Separator();
		ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x * .56f);
		if (State.Tab == 0)
		{
			Choice(Label("Raise", Utf8(u8"Поднять")), State.Mode, 0);
			Choice(Label("Lower", Utf8(u8"Опустить")), State.Mode, 1);
			Choice(Label("Flatten", Utf8(u8"Выровнять")), State.Mode, 2);
			ImGui::SliderFloat(Label("Radius, m", Utf8(u8"Радиус, м")), &State.Radius, .25f, 64.f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
			if (State.Mode == 2)
			{
				ImGui::DragFloat(Label("Height Y", Utf8(u8"Высота Y")), &State.Height, .05f, -10000, 10000);
				ImGui::SliderFloat(Label("Strength", Utf8(u8"Сила")), &State.Strength, .01f, .98f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
			}
			else
			{
				ImGui::SliderFloat(Label("Step, m", Utf8(u8"Шаг, м")), &State.Amount, .01f, State.Radius * .35f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
			}
			ImGui::TextWrapped("%s", Label("Drag LMB on the terrain. Release to apply. Esc cancels. Ctrl+Z undoes a stroke.", Utf8(u8"Ведите ЛКМ по земле. Отпустите для применения. Esc — сброс, Ctrl+Z — отмена мазка.")));
		}
		else if (State.Tab == 1)
		{
			static float X = 1, Z = 1;
			ImGui::DragFloat(Label("Stretch X", Utf8(u8"Растянуть X")), &X, .01f, .05f, 10, "%.2fx", ImGuiSliderFlags_AlwaysClamp);
			ImGui::DragFloat(Label("Stretch Z", Utf8(u8"Растянуть Z")), &Z, .01f, .05f, 10, "%.2fx", ImGuiSliderFlags_AlwaysClamp);
			ImGui::BeginDisabled(!Aligned(Item));
			if (Button(Label("Apply scale", Utf8(u8"Применить масштаб"))) && Stretch(Item, X, Z))
			{
				X = Z = 1;
				State.Message = Label("Resized", Utf8(u8"Размер изменён"));
			}
			ImGui::EndDisabled();
			ImGui::TextWrapped("%s", Label("Only this mesh scales. Other objects stay in place.", Utf8(u8"Масштабируется только земля. Здания и объекты остаются на месте.")));
			ImGui::Separator();
			const bool Tile = Grid(Item) > 0;
			static float Extra = 5.f;
			if (Tile)
			{
				ImGui::TextWrapped("%s", Label("Extend grid with an adjacent tile", Utf8(u8"Пристыковать участок к краю сетки")));
			}
			else
			{
				ImGui::TextWrapped("%s", Label("Extend mesh with the opposite edge fixed", Utf8(u8"Расширить меш, закрепив противоположный край")));
				ImGui::DragFloat(Label("Extend, m", Utf8(u8"Расширить, м")), &Extra, .25f, .1f, 500.f, "%.1f", ImGuiSliderFlags_AlwaysClamp);
			}
			ImGui::BeginDisabled(!Aligned(Item));
			const char* Directions[] = {"-X", "+X", "-Z", "+Z"};
			for (int I = 0; I < 4; ++I)
			{
				if (I)
				{
					ImGui::SameLine();
				}
				if (ImGui::Button(Directions[I], {ImGui::GetFontSize() * 3, 0}))
				{
					bool Ok = false;
					if (Tile)
					{
						Ok = Extend(Item, I) != nullptr;
					}
					else
					{
						Fvector Size;
						Item->GetReference()->GetBox().getsize(Size);
						const int Axis = I < 2 ? 0 : 2;
						const float Span = Size[Axis] * Item->GetScale()[Axis];
						if (Span > .001f)
						{
							const float Ratio = 1.f + Extra / Span;
							Ok = Stretch(Item, I < 2 ? Ratio : 1.f, I < 2 ? 1.f : Ratio, I);
						}
					}
					State.Message = Ok ? Label("Extended", Utf8(u8"Участок расширен")) : Label("Cannot extend", Utf8(u8"Расширение не выполнено"));
				}
			}
			ImGui::EndDisabled();
		}
		else
		{
			ImGui::DragFloat3(Label("Center XYZ", Utf8(u8"Центр XYZ")), &State.Center.x, .1f);
			if (Button(Label("Below camera", Utf8(u8"Под камерой"))))
			{
				State.Center = UI->Views[0].m_Camera.GetPosition();
				State.Center.y -= 2.f;
			}
			ImGui::DragFloat(Label("Width X", Utf8(u8"Ширина X")), &State.Width, .5f, 1, 1024, "%.1f", ImGuiSliderFlags_AlwaysClamp);
			ImGui::DragFloat(Label("Length Z", Utf8(u8"Длина Z")), &State.Length, .5f, 1, 1024, "%.1f", ImGuiSliderFlags_AlwaysClamp);
			ImGui::SliderInt(Label("Cells / side", Utf8(u8"Ячеек на ось")), &State.Cells, 2, 128, "%d", ImGuiSliderFlags_AlwaysClamp);
			if (Button(Label("+ Create terrain", Utf8(u8"+ Создать террейн"))))
			{
				if (Add(State.Center, State.Width, State.Length, State.Cells))
				{
					State.Tab = 0;
					State.Message = Label("Ready to sculpt", Utf8(u8"Участок готов к правке"));
				}
				else
				{
					State.Message = Label("Check dimensions, texture and write access.", Utf8(u8"Проверьте размер, текстуру и доступ к папке объектов."));
				}
			}
		}
		ImGui::PopItemWidth();
		ImGui::Separator();
		if (Button(Label("Mesh cross section...", Utf8(u8"Профиль меша…"))))
		{
			StaticDent::open = true;
			State.Visible = false;
		}
		ImGui::TextWrapped("%s", State.Message.c_str());
	}

	static void Draw(ImVec2 Pos, ImVec2 Size, float Top)
	{
		if (State.Focus && Ready())
		{
			if (!Target())
			{
				for (auto* Object : Scene->ListObj(OBJCLASS_SCENEOBJECT))
				{
					auto* Candidate = static_cast<CSceneObject*>(Object);
					if (Ground(Candidate))
					{
						Select(Candidate);
						break;
					}
				}
			}
			State.Focus = false;
		}
		const float Em = ImGui::GetFontSize();
		const ImVec2 Origin = ImGui::GetCursorScreenPos();
		const float Width = std::min(Size.x - 16.f, Em * 23.f);
		const float Height = std::min(Size.y - Top - 20.f, Em * 21.f);
		if (Width < 100 || Height < 60)
		{
			return;
		}
		ImGui::SetCursorScreenPos({Pos.x + 8, Pos.y + Top + 8});
		ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(46, 46, 46, 251));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {9, 8});
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {6, 6});
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {5, 4});
		if (ImGui::BeginChild("##LandscapeEdit", {Width, Height}, true))
		{
			ImGui::TextColored({1.f,.78f,.42f,1.f}, "%s", Label("Landscape", Utf8(u8"Рельеф")));
			ImGui::SameLine(ImGui::GetWindowWidth() - 15.f - Em * 1.8f);
			if (ImGui::SmallButton("X##CloseLandscape"))
			{
				Cancel();
				State.Visible = false;
			}
			Panel();
		}
		ImGui::EndChild();
		ImGui::PopStyleVar(3);
		ImGui::PopStyleColor();
		ImGui::SetCursorScreenPos(Origin);
	}

	bool MapSmoke(bool Create)
	{
		auto& Items = Scene->ListObj(OBJCLASS_SCENEOBJECT);
		if (Items.size() != 1)
		{
			return false;
		}
		auto* Item = static_cast<CSceneObject*>(Items.front());
		Open();
		UI->Views[0].m_Camera.Set(0.f, -.65f, 0.f, -181.f, 18.f, 470.f);
		Select(Item);
		if (!Create)
		{
			return Ground(Item) && PortalUtils.FindSector(Item, Item->GetReference()->Meshes()[0]) && Item->GetScale().x > 1.f;
		}
		if (!Item->RefCompare("levels\\escape\\escape_terrain"))
		{
			return false;
		}
		auto* Sector = static_cast<CSector*>(Scene->GetOTool(OBJCLASS_SECTOR)->CreateObject(nullptr, "qa_terrain_sector"));
		if (!Sector->AddMesh(Item, Item->GetReference()->Meshes()[0]))
		{
			xr_delete(Sector);
			return false;
		}
		Scene->AppendObject(Sector, true);
		StaticDent::Brush Brush;
		Brush.Terrain = true;
		Brush.radius = 14.f;
		Brush.depth = -.5f;
		Brush.point.set(-181.f, 5.f, 484.f);
		Brush.Stroke.push_back(Brush.point);
		if (!Commit(Item, Brush) || PortalUtils.FindSector(Item, Item->GetReference()->Meshes()[0]) != Sector)
		{
			return false;
		}
		Fbox Before, After;
		Item->GetBox(Before);
		if (!Stretch(Item, 1.01f, 1.f, 1))
		{
			return false;
		}
		Item->GetBox(After);
		return fabsf(After.min.x - Before.min.x) < .01f && After.max.x > Before.max.x;
	}

	bool Smoke(bool Create)
	{
		Open();
		UI->Views[0].m_Camera.Set(0.f, -.52f, 0.f, 0.f, 7.f, -11.f);
		if (!Create)
		{
			if (Scene->ObjCount(OBJCLASS_SCENEOBJECT) != 2)
			{
				return false;
			}
			for (auto* Object : Scene->ListObj(OBJCLASS_SCENEOBJECT))
			{
				auto* Tile = static_cast<CSceneObject*>(Object);
				if (Grid(Tile) == 16 && Tile->GetScale().x == 1.5f && Tile->GetReference()->Meshes()[0]->GetVertices()[144].y > .49f)
				{
					Select(Tile);
					return true;
				}
			}
			return false;
		}
		Fvector Center;
		Center.set(0,0,0);
		auto* Item = Add(Center, 16, 16, 16);
		if (!Item || Grid(Item) != 16)
		{
			Msg("! [Landscape QA] grid");
			return false;
		}
		StaticDent::Brush B;
		B.Terrain = true;
		B.point = Center;
		B.radius = 3;
		B.depth = -.5f;
		B.Stroke.push_back(Center);
		B.Stroke.push_back(Fvector().set(1,0,0));
		if (!Commit(Item, B) || !Stretch(Item, 1.5f, 1.f) || !Extend(Item, 1))
		{
			return false;
		}
		B.Scale = Item->GetScale();
		B.Stroke.clear();
		if (!fsimilar(B.Weight(Fvector().set(1,0,0)), B.Weight(Fvector().set(0,0,1.5f))) ||
			B.Weight(Fvector().set(2,0,0)) != 0.f)
		{
			return false;
		}
		if (Scene->ObjCount(OBJCLASS_SCENEOBJECT) != 2 || Item->GetReference()->Meshes()[0]->GetVertices()[144].y < .49f || !Scene->Undo())
		{
			return false;
		}
		LUI->LoaderEvent.wait();
		if (Scene->ObjCount(OBJCLASS_SCENEOBJECT) != 1 || !Scene->Redo())
		{
			return false;
		}
		LUI->LoaderEvent.wait();
		return Scene->ObjCount(OBJCLASS_SCENEOBJECT) == 2;
	}
}
