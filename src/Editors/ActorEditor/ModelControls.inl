void Animate()
{
	auto* Object = ATools->CurrentObject();
	if (!Object || !Object->BoneCount())
	{
		ImGui::TextWrapped("%s", Label("Open a rigged .object from NPC or Mutants. Static imports have no rig.", u8"Откройте .object со скелетом из NPC или мутантов. Статический импорт не содержит костей."_ui));
		return;
	}
	static int Mode = 0, Head = -1;
	static bool Frame = false;
	static float Amplitude = .8f, Rate = 1.f;
	static xr_string Rig;
	xr_string Identity;
	for (auto* Bone : Object->Bones())
	{
		Identity += *Bone->Name();
		Identity += "|";
	}
	if (Rig != Identity)
	{
		Rig = Identity;
		Head = -1;
		Frame = false;
	}
	const char* Types[] = {Label("Idle", u8"Покой"_ui), Label("Look around", u8"Осмотреться"_ui)};
	ImGui::SetNextItemWidth(158);
	ImGui::Combo("##cycle", &Mode, Types, 2);
	ImGui::SameLine();
	ImGui::SetNextItemWidth(200);
	const char* Auto = Label("Auto", u8"Автоматически"_ui);
	if (ImGui::BeginCombo(Label("Head", u8"Голова"_ui), Head > 0 ? *Object->Bones()[Head]->Name() : Auto))
	{
		if (ImGui::Selectable(Auto, Head < 0))
		{
			Head = -1;
		}
		for (int I = 1; I < Object->BoneCount(); ++I)
		{
			if (ImGui::Selectable(*Object->Bones()[I]->Name(), Head == I))
			{
				Head = I;
			}
		}
		ImGui::EndCombo();
	}
	ImGui::SameLine();
	auto* Clip = ATools->GetCurrentMotion();
	if (Clip)
	{
		ImGui::Checkbox(Label("Use current frame", u8"Взять текущий кадр"_ui), &Frame);
	}
	else
	{
		Frame = false;
	}
	ImGui::SetNextItemWidth(200);
	ImGui::SliderFloat(Label("Amplitude", u8"Амплитуда"_ui), &Amplitude, .2f, 1.35f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
	ImGui::SameLine();
	ImGui::SetNextItemWidth(200);
	ImGui::SliderFloat(Label("Rate", u8"Темп"_ui), &Rate, .6f, 1.8f, "%.2fx", ImGuiSliderFlags_AlwaysClamp);
	ImGui::SameLine();
	if (ImGui::Button(Label("Generate cycle", u8"Создать цикл"_ui)))
	{
		RigFit Fit;
		Fit.Create(*Object, Mode, Head, Amplitude, Rate, Frame ? Clip : nullptr, Object->m_SMParam.t_current);
		Message = Fit.Reason;
	}
	ImGui::TextWrapped("%s", Label("Pose-based upper body cycle. Supports are locked. Edit keys in Mesh & timeline, then save the object.", u8"Цикл для верхней части тела. Опорные цепи фиксированы. Измените ключи в «Меш и анимация» и сохраните объект."_ui));
}

void Modify()
{
	auto* Object = ATools->CurrentObject();
	if (!Object || !Object->MeshCount())
	{
		ImGui::TextDisabled("%s", Label("Open a model first.", u8"Откройте модель."_ui));
		return;
	}
	static int Part = 0, Vertex = 0;
	static bool Soft = false;
	static float Radius = .15f, Shift[3] = {}, Angles[3] = {}, ScaleXYZ[3] = {1, 1, 1};
	Part = std::clamp(Part, 0, Object->MeshCount() - 1);
	ImGui::SetNextItemWidth(220);
	if (ImGui::BeginCombo(Label("Mesh", u8"Меш"_ui), *Object->Meshes()[Part]->Name()))
	{
		for (int I = 0; I < Object->MeshCount(); ++I)
		{
			ImGui::PushID(I);
			if (ImGui::Selectable(*Object->Meshes()[I]->Name(), Part == I))
			{
				Part = I;
				Vertex = 0;
			}
			ImGui::PopID();
		}
		ImGui::EndCombo();
	}
	auto* Mesh = Object->Meshes()[Part];
	if (!Mesh->GetVCount())
	{
		return;
	}
	ImGui::SameLine();
	ImGui::Text("%u V   %u F", Mesh->GetVCount(), Mesh->GetFCount());
	ImGui::SameLine();
	ImGui::Checkbox(Label("Soft selection", u8"Мягкое выделение"_ui), &Soft);
	if (Soft)
	{
		ImGui::SameLine();
		ImGui::SetNextItemWidth(135);
		ImGui::InputInt(Label("Vertex", u8"Вершина"_ui), &Vertex);
		Vertex = std::clamp(Vertex, 0, int(Mesh->GetVCount()) - 1);
		ImGui::SameLine();
		ImGui::SetNextItemWidth(140);
		ImGui::DragFloat(Label("Radius", u8"Радиус"_ui), &Radius, .005f, .001f, 250.f, "%.3f m", ImGuiSliderFlags_AlwaysClamp);
	}
	ImGui::SetNextItemWidth(260);
	ImGui::DragFloat3(Label("Move", u8"Сдвиг"_ui), Shift, .001f, -1000, 1000, "%.3f", ImGuiSliderFlags_AlwaysClamp);
	ImGui::SameLine();
	ImGui::SetNextItemWidth(260);
	ImGui::DragFloat3(Label("Rotate", u8"Поворот"_ui), Angles, .1f, -360, 360, "%.1f", ImGuiSliderFlags_AlwaysClamp);
	ImGui::SameLine();
	ImGui::SetNextItemWidth(260);
	ImGui::DragFloat3(Label("Scale", u8"Масштаб"_ui), ScaleXYZ, .005f, .01f, 20, "%.3f", ImGuiSliderFlags_AlwaysClamp);
	if (ImGui::Button(Label("Apply", u8"Применить"_ui)))
	{
		Fmatrix R;
		R.setXYZi(deg2rad(Angles[0]), deg2rad(Angles[1]), deg2rad(Angles[2]));
		Fvector P = Soft ? Mesh->Vertices()[Vertex] : Fvector().lerp(Mesh->m_Box.min, Mesh->m_Box.max, .5f);
		for (u32 I = 0; I < Mesh->GetVCount(); ++I)
		{
			auto& V = Mesh->Vertices()[I];
			auto D = Fvector().sub(V, P);
			float T = Soft ? std::max(0.f, 1.f - D.magnitude() / Radius) : 1.f;
			D.mul(Point(ScaleXYZ[0], ScaleXYZ[1], ScaleXYZ[2]));
			R.transform_dir(D);
			D.add(P).add(Point(Shift[0], Shift[1], Shift[2]));
			V = Fvector().lerp(V, D, T * T * (3 - 2 * T));
		}
		Object->EvictObject();
		Mesh->UnloadRenderBuffers();
		Mesh->UnloadSVertices(true);
		Mesh->UnloadVNormals(true);
		Mesh->UnloadFNormals(true);
		xr_free(Mesh->m_Normals);
		Mesh->RecomputeBBox();
		Object->UpdateBox();
		ATools->OnGeometryModified();
		for (int I = 0; I < 3; ++I)
		{
			Angles[I] = Shift[I] = 0;
			ScaleXYZ[I] = 1;
		}
	}
	ImGui::SameLine();
	if (ImGui::Button(Label("Undo", u8"Отменить"_ui)))
	{
		ExecCommand(COMMAND_UNDO);
	}
	ImGui::SameLine();
	if (ImGui::Button(Label("Redo", u8"Повторить"_ui)))
	{
		ExecCommand(COMMAND_REDO);
	}
}
