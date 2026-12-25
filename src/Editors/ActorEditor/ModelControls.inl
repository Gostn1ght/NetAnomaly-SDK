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
