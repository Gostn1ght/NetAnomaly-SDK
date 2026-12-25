Stage Live;
Growth Model;
Plant Previous;
Blueprint Design, LastDesign;
int LastPage = -1, LastSeed = 0;
float LastIntensity = -1;
bool Refresh = true;
bool WindEnabled = true;

bool Active() const
{
	return Page == 2 || Page == 7 || Page == 8 || Page == 3 || Page == 5;
}
void Slider(const char* Title, float& Value, float Low, float High)
{
	ImGui::SetNextItemWidth(-ImGui::GetContentRegionAvail().x * .43f);
	ImGui::SliderFloat(Title, &Value, Low, High, "%.3f", ImGuiSliderFlags_AlwaysClamp);
}
void CountSlider(const char* Title, int& Value, int Low, int High)
{
	ImGui::SetNextItemWidth(-ImGui::GetContentRegionAvail().x * .43f);
	ImGui::SliderInt(Title, &Value, Low, High, "%d", ImGuiSliderFlags_AlwaysClamp);
}
void PlantInspector()
{
	auto& P = Recipe;
	const bool Tree = P.Kind == 0 || (P.Kind >= 4 && P.Kind <= 7);
	ImGui::SeparatorText(Label("Silhouette", u8"Силуэт"_ui));
	Slider(Label("Height (m)", u8"Высота (м)"_ui), P.Height, .05f, Tree ? 30.f : 4.f);
	Slider(Label("Spread", u8"Размах"_ui), P.Spread, .06f, 1.3f);
	Slider(Label("Lean", u8"Наклон"_ui), P.Bend, 0, .7f);
	if (P.Kind != 2)
	{
		Slider(Label("Thickness", u8"Толщина"_ui), P.Thickness, .002f, .08f);
	}
	if (Tree)
	{
		Slider(Label("Kinks", u8"Изгиб"_ui), P.Crook, 0, .13f);
		CountSlider(Label("Roots", u8"Корни"_ui), P.Roots, 0, 14);
		CountSlider(Label("Sides", u8"Грани"_ui), P.Sides, 5, 24);
		ImGui::SeparatorText(Label("Crown", u8"Крона"_ui));
		Slider(Label("Base", u8"Начало"_ui), P.Clearance, .04f, .84f);
		Slider(Label("Branch lift", u8"Подъём"_ui), P.Angle, -.4f, 1.5f);
		Slider(Label("Droop", u8"Прогиб"_ui), P.Sag, 0, 1.4f);
		CountSlider(Label("Forks", u8"Развилки"_ui), P.Forks, 1, 4);
	}
	CountSlider(Tree ? Label("Branches", u8"Ветви"_ui) : Label("Stems", u8"Стебли"_ui), P.Branches, 1, Tree ? 42 : 80);
	if (Tree || P.Kind == 1 || P.Kind == 3)
	{
		CountSlider(P.Kind == 3 ? Label("Petals", u8"Лепестки"_ui) : Label("Twigs", u8"Побеги"_ui), P.Twigs, 2, Tree ? 10 : 16);
	}
	CountSlider(P.Kind == 2 ? Label("Blades", u8"Травинки"_ui) : Label("Leaves", u8"Листья"_ui), P.Leaves, 1, Tree ? 20 : 30);
	Slider(Label("Leaf size", u8"Размер"_ui), P.LeafSize, .004f, P.Kind == 8 ? .55f : Tree ? .085f
																						   : .25f);
	if (P.Kind == 3 || P.Kind == 2)
	{
		CountSlider(Label("Segments", u8"Сегменты"_ui), P.Segments, 3, 16);
	}
	if (P.Kind == 2)
	{
		Slider(Label("Seed heads", u8"Колоски"_ui), P.Heads, 0, 1);
	}
	if (P.Kind == 3)
	{
		CountSlider(Label("Colour", u8"Цвет"_ui), P.Palette, 0, 4);
		CountSlider(Label("Rows", u8"Ряды"_ui), P.Rows, 1, 4);
		Slider(Label("Cup", u8"Чаша"_ui), P.Cup, -.5f, 1.3f);
	}
	ImGui::Checkbox(Label("Autumn", u8"Осень"_ui), &P.Autumn);
}
void PropInspector()
{
	auto& P = Design;
	ImGui::SeparatorText(Label("Dimensions", u8"Размеры"_ui));
	Slider(Label("Height (m)", u8"Высота (м)"_ui), P.Height, .2f, 8.f);
	Slider(Label("Radius (m)", u8"Радиус (м)"_ui), P.Radius, .08f, 4.f);
	CountSlider(Label("Paint", u8"Краска"_ui), P.Paint, 0, 4);
	if (P.Kind != 1 && P.Kind != 2)
	{
		CountSlider(Label("Sides", u8"Грани"_ui), P.Sides, 8, 96);
	}
	if (P.Kind < 2)
	{
		ImGui::SeparatorText(Label("Assembly", u8"Сборка"_ui));
		CountSlider(Label("Bands", u8"Рёбра"_ui), P.Count, 1, 12);
		Slider(Label("Rim", u8"Обод"_ui), P.Rim, .01f, .09f);
		if (!P.Kind)
		{
			Slider(Label("Supports", u8"Опоры"_ui), P.Feet, .13f, .55f);
		}
		ImGui::Checkbox(Label("Fittings", u8"Фурнитура"_ui), &P.Handles);
	}
}
void EditInspector()
{
	ImGui::SeparatorText(Label("Select", u8"Выбор"_ui));
	ImGui::RadioButton(Label("1  Vertex", u8"1  Вершина"_ui), &Live.Mode, 0);
	ImGui::RadioButton(Label("2  Edge", u8"2  Ребро"_ui), &Live.Mode, 3);
	ImGui::RadioButton(Label("3  Triangle", u8"3  Грань"_ui), &Live.Mode, 1);
	ImGui::RadioButton(Label("Tab  Mesh", u8"Tab  Меш"_ui), &Live.Mode, 2);
	ImGui::Text("%s   %u", Label("Selected", u8"Выделено"_ui), u32(Live.Selected.size()));
	ImGui::Checkbox(Label("Proportional editing", u8"Мягкое выделение"_ui), &Live.Soft);
	if (Live.Soft)
	{
		Slider(Label("Radius", u8"Радиус"_ui), Live.Radius, Live.Span * .001f, Live.Span);
	}
	ImGui::SeparatorText(Label("Transform", u8"Трансформация"_ui));
	ImGui::BeginDisabled(Live.Selected.empty() || (Live.Action && Live.Action <= 3));
	auto Row = [&](const char* Name, float* Values, float Step, float Low, float High)
	{
		ImGui::TextUnformatted(Name);
		ImGui::PushID(Name);
		ImGui::SetNextItemWidth(-1);
		if (ImGui::DragFloat3("##delta", Values, Step, Low, High, "%.3f", ImGuiSliderFlags_AlwaysClamp))
		{
			Live.StartEdit(4);
			Live.PreviewEdit();
		}
		if (ImGui::IsItemDeactivated() && Live.Action == 4)
		{
			Live.EndEdit(true);
		}
		ImGui::PopID();
	};
	Row(Label("G   Move", u8"G   Сдвиг"_ui), Live.Shift, Live.Span * .001f, -1000, 1000);
	Row(Label("R   Rotate", u8"R   Поворот"_ui), Live.Rotation, .35f, -360, 360);
	Row(Label("S   Scale", u8"S   Масштаб"_ui), Live.Stretch, .005f, .01f, 20);
	ImGui::EndDisabled();
	ImGui::TextWrapped("%s", Label("X / Y / Z constrain   Enter confirm   Esc cancel", u8"X / Y / Z ось   Enter подтвердить   Esc отменить"_ui));
}
void Rebuild()
{
	bool Reset = LastPage != Page || Refresh;
	auto* Object = ATools->CurrentObject();
	if (Page == 2 || Page == 7)
	{
		if (Reset || (Page == 2 ? (Previous != Recipe || LastSeed != Seed) : LastDesign != Design))
		{
			Model = Growth{};
			if (Page == 2)
			{
				GeneratePlant(Recipe, Seed, Model);
			}
			else
			{
				Fabricate(Design, Model);
			}
			if (Reset)
			{
				Live.AutoFrame = true;
			}
			Live.Populate(Model, Page == 2, Reset);
			Previous = Recipe;
			LastDesign = Design;
		}
	}
	else if (Object && Object->MeshCount())
	{
		Reset |= Live.Source != Object;
		if (Reset || (Page == 3 && (LastSeed != Seed || LastIntensity != Intensity)))
		{
			Live.Load(*Object, Page == 8, Reset);
			if (Page == 3)
			{
				Deformation Shape(*Object, Seed, Intensity);
				for (auto& B : Live.Batches)
				{
					for (auto& V : B.Base)
					{
						Shape.Transform(V);
					}
				}
				Live.Fit(false);
				for (auto& B : Live.Batches)
				{
					Live.Shade(B);
				}
			}
		}
	}
	else
	{
		Live.Clear();
	}
	LastPage = Page;
	Refresh = false;
	Live.Wind = WindEnabled;
	LastIntensity = Intensity;
	LastSeed = Seed;
}
void Choices()
{
	const char* Plants[] = {Label("Oak", u8"Дуб"_ui), Label("Shrub", u8"Куст"_ui), Label("Grass", u8"Трава"_ui), Label("Flowers", u8"Цветы"_ui), Label("Pine", u8"Сосна"_ui), Label("Willow", u8"Ива"_ui), Label("Birch", u8"Берёза"_ui), Label("Maple", u8"Клён"_ui), Label("Fern", u8"Папоротник"_ui), Label("Reeds", u8"Камыш"_ui)};
	const char* Props[] = {Label("Industrial tank", u8"Резервуар"_ui), Label("Cargo crate", u8"Грузовой ящик"_ui), Label("Box", u8"Блок"_ui), Label("Ellipsoid", u8"Эллипсоид"_ui), Label("Cylinder", u8"Цилиндр"_ui)};
	if (Page == 2)
	{
		for (int I : {0, 6, 7, 5, 4, 1, 2, 3, 8, 9})
		{
			if (!I)
			{
				ImGui::SeparatorText(Label("Trees", u8"Деревья"_ui));
			}
			if (I == 1)
			{
				ImGui::SeparatorText(Label("Understory", u8"Подлесок и травы"_ui));
			}
			if (ImGui::Selectable(Plants[I], Recipe.Kind == I, 0, {0, 22}))
			{
				Recipe.Preset(I);
				Refresh = true;
			}
		}
	}
	else if (Page == 7)
	{
		ImGui::SeparatorText(Label("New from scratch", u8"С нуля"_ui));
		for (int I = 0; I < 5; ++I)
		{
			if (I == 2)
			{
				ImGui::SeparatorText(Label("Primitives", u8"Примитивы"_ui));
			}
			if (ImGui::Selectable(Props[I], Design.Kind == I, 0, {0, 22}))
			{
				Design = Blueprint();
				Design.Kind = I;
				if (I > 0)
				{
					Design.Height = Design.Radius * 2;
				}
				Refresh = true;
			}
		}
	}
	else if (auto* Object = ATools->CurrentObject())
	{
		ImGui::SeparatorText(Label("Geometry", u8"Геометрия"_ui));
		for (int I = 0; I < int(Object->MeshCount()); ++I)
		{
			ImGui::PushID(I);
			if (ImGui::Selectable(*Object->Meshes()[I]->Name(), Live.MeshIndex == I) && Page == 5 && !Live.Action && I < int(Live.Batches.size()))
			{
				Live.PickMesh(I, true);
			}
			ImGui::PopID();
		}
	}
	ImGui::Separator();
	ImGui::TextDisabled("%u  %s", Live.Triangles, Label("triangles", u8"треугольников"_ui));
	if (ImGui::Button(Label("F   Frame", u8"F   В кадр"_ui)))
	{
		Live.AutoFrame = true;
		Live.Fit();
	}
	ImGui::SameLine();
	ImGui::Checkbox(Label("Wire", u8"Каркас"_ui), &Live.Wire);
	ImGui::Checkbox(Label("Textures", u8"Текстуры"_ui), &Live.Textured);
	if (Page == 2 || Page == 7)
	{
		ImGui::Checkbox(Label("Auto frame", u8"Автокадрирование"_ui), &Live.AutoFrame);
	}
	if (Page == 2 || Page == 7)
	{
		if (ImGui::Button(Label("Reset shape", u8"Сбросить форму"_ui)))
		{
			if (Page == 2)
			{
				Recipe.Preset(Recipe.Kind);
			}
			else
			{
				int I = Design.Kind;
				Design = Blueprint();
				Design.Kind = I;
				if (I)
				{
					Design.Height = Design.Radius * 2;
				}
			}
			Refresh = true;
		}
	}
}
void WorkshopBar()
{
	auto* Object = ATools->CurrentObject();
	if (Page == 2 || Page == 3)
	{
		ImGui::SetNextItemWidth(128);
		ImGui::InputInt(Label("Seed", u8"Зерно"_ui), &Seed);
		ImGui::SameLine();
		if (ImGui::Button(Label("Randomise", u8"Случайный"_ui)))
		{
			Seed = int((u32(Seed) * 1664525u + 1013904223u) & 0x7fffffffu);
		}
		ImGui::SameLine();
	}
	if (Page == 2 || Page == 7 || Page == 3)
	{
		ImGui::BeginDisabled(Page == 3 && (!Object || !Object->MeshCount() || (!Object->BoneCount() && Object->IsDynamic())));
		if (ImGui::Button(Label("Save copy .object", u8"Сохранить копию .object"_ui)))
		{
			Rebuild();
			const char* Species[] = {"oak", "shrub", "grass", "flowers", "pine", "willow", "birch", "maple", "fern", "reeds"};
			const char* Forms[] = {"tank", "crate", "box", "sphere", "cylinder"};
			string128 Key;
			if (Page == 7)
			{
				xr_sprintf(Key, "props\\%s", Forms[Design.Kind]);
			}
			else if (Page == 2)
			{
				xr_sprintf(Key, "plants\\%s_%d", Species[Recipe.Kind], Seed);
			}
			else
			{
				xr_sprintf(Key, "variants\\shape_%d", Seed);
			}
			auto Name = Unique(Key);
			Display(Name, Page == 3 ? Variation(*Object, Seed, Intensity, Name) : StoreModel(Model, Name, Page == 2));
			if (Current == "studio_models\\" + Name)
			{
				Page = 5;
				Refresh = true;
			}
		}
		ImGui::EndDisabled();
		ImGui::TextDisabled("%s", Label("Live preview   /   Save a copy to edit its vertices", u8"Живое превью   /   Сохраните копию для редактирования вершин"_ui));
	}
	else if (Page == 5)
	{
		ImGui::BeginDisabled(Live.Action != 0);
		if (ImGui::Button(Label("Save as...", u8"Сохранить как..."_ui)))
		{
			ExecCommand(COMMAND_SAVE, 0, 1);
		}
		ImGui::SameLine();
		if (ImGui::Button(Label("Undo", u8"Отменить"_ui)))
		{
			ExecCommand(COMMAND_UNDO);
			Refresh = true;
		}
		ImGui::SameLine();
		if (ImGui::Button(Label("Redo", u8"Повторить"_ui)))
		{
			ExecCommand(COMMAND_REDO);
			Refresh = true;
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		ImGui::TextDisabled("%s", Label("Click a vertex   /   Shift adds to selection   /   A selects mesh   /   G R S then X Y Z", u8"Выберите вершину   /   Shift добавить   /   A весь меш   /   G R S затем X Y Z"_ui));
	}
	else
	{
		ImGui::TextWrapped("%s", Label("Preview only. Wind does not modify the source mesh.", u8"Ветер работает в превью. Геометрия исходного меша сохраняется без изгиба."_ui));
	}
	if (Page == 2 || Page == 8)
	{
		ImGui::SeparatorText(Label("Wind preview", u8"Ветер в превью"_ui));
		ImGui::Checkbox(Label("Wind", u8"Ветер"_ui), &WindEnabled);
		ImGui::SameLine();
		if (ImGui::BeginTable("##wind", 3, ImGuiTableFlags_SizingStretchSame))
		{
			ImGui::TableNextColumn();
			Slider(Label("Strength", u8"Сила"_ui), Live.Breeze, 0, 1);
			ImGui::TableNextColumn();
			Slider(Label("Direction", u8"Направление"_ui), Live.Heading, -180, 180);
			ImGui::TableNextColumn();
			Slider(Label("Speed", u8"Скорость"_ui), Live.Speed, 0, 3);
			ImGui::EndTable();
		}
	}
	if (Page == 5)
	{
		ImGui::SeparatorText(Label("Mesh tools", u8"Инструменты меша"_ui));
		ImGui::BeginDisabled(Live.Action || Live.MeshIndex < 0);
		if (ImGui::Button(Label("Invert", u8"Инвертировать"_ui)))
		{
			Live.SelectionOp(0);
		}
		ImGui::SameLine();
		if (ImGui::Button(Label("Grow selection", u8"Расширить выбор"_ui)))
		{
			Live.SelectionOp(1);
		}
		ImGui::SameLine();
		if (ImGui::Button(Label("Deselect", u8"Снять выделение"_ui)))
		{
			Live.Selected.clear();
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		ImGui::BeginDisabled(Live.Action || Live.Selected.empty());
		if (ImGui::Button(Label("Smooth", u8"Сгладить"_ui)))
		{
			Live.SmoothOrFlatten(-1);
		}
		ImGui::SameLine();
		ImGui::TextUnformatted(Label("Flatten", u8"Выровнять"_ui));
		for (int I = 0; I < 3; ++I)
		{
			ImGui::SameLine();
			if (ImGui::Button(I == 0 ? " X " : I == 1 ? " Y "
													  : " Z "))
			{
				Live.SmoothOrFlatten(I);
			}
		}
		ImGui::EndDisabled();
	}
}

public:
void OnLoad()
{
	Refresh = true;
}
Panel()
{
	if (Path::exists("import\\isolated.flag"))
	{
		if (strstr(GetCommandLineA(), "-studio-nursery"))
		{
			Page = 2;
		}
		if (strstr(GetCommandLineA(), "-studio-flowers"))
		{
			Recipe.Preset(3);
			Page = 2;
		}
		if (strstr(GetCommandLineA(), "-studio-sculpt-check") && Path::exists(Destination("props\\fixture").c_str()) && Open("props\\fixture"))
		{
			Page = 5;
		}
		if (strstr(GetCommandLineA(), "-studio-fabricator"))
		{
			Page = 7;
		}
	}
}
bool Viewport()
{
	if (!Active())
	{
		LastPage = -1;
		return false;
	}
	if (Page != 2 && Page != 7 && (!ATools->CurrentObject() || !ATools->CurrentObject()->MeshCount()))
	{
		Page = 0;
		LastPage = -1;
		return false;
	}
	Rebuild();
	if (ImGui::Begin(NetAnomaly::ActorWorkspace::Outliner()))
	{
		Choices();
	}
	ImGui::End();
	if (ImGui::Begin(NetAnomaly::ActorWorkspace::Details()))
	{
		if (Page == 2)
		{
			PlantInspector();
		}
		if (Page == 7)
		{
			PropInspector();
		}
		if (Page == 5)
		{
			EditInspector();
		}
		if (Page == 8)
		{
			ImGui::TextWrapped("%s", Label("Use the wind controls below the scene. The base stays fixed.", u8"Управление ветром под сценой. Основание растения закреплено."_ui));
		}
		if (Page == 3)
		{
			Slider(Label("Strength", u8"Сила"_ui), Intensity, 0, .55f);
		}
	}
	ImGui::End();
	Rebuild();
	Live.DrawScene(Page == 5);
	return true;
}

private:
