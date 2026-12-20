#include "stdafx.h"
#include "../Studio/PanelControls.h"
#include "TerrainPanels.h"
#include "TerrainWeights.h"
#include "TerrainLayerUI.h"

namespace
{
	void BrushSlider(const char* Caption, float* Value, float Minimum, float Maximum, const char* Format, ImGuiSliderFlags Flags)
	{
		const float Width = ImGui::GetContentRegionAvail().x;
		const float Font = ImGui::GetFontSize();
		const float LabelWidth = std::min(Width * .34f, Font * 7.f);
		const float FieldWidth = Font * 4.6f;
		ImGui::PushID(Caption);
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted(Caption);
		if (Width > Font * 15.f)
		{
			ImGui::SameLine(ImGui::GetCursorPosX() + LabelWidth);
		}
		const float Remaining = ImGui::GetContentRegionAvail().x;
		const bool Wide = Remaining > FieldWidth * 2.f;
		const float TrackWidth = Wide ? Remaining - FieldWidth - ImGui::GetStyle().ItemSpacing.x : Remaining;
		ImGui::SetNextItemWidth(TrackWidth);
		if (Wide)
		{
			ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetIO().KeyCtrl || ImGui::GetIO().WantTextInput ? ImGui::GetColorU32(ImGuiCol_Text) : IM_COL32(0, 0, 0, 0));
		}
		ImGui::SliderFloat("##value", Value, Minimum, Maximum, Format, Flags);
		if (Wide)
		{
			ImGui::PopStyleColor();
			ImGui::SameLine();
			char Number[32];
			xr_sprintf(Number, Format, *Value);
			const auto Start = ImGui::GetCursorScreenPos();
			auto* Draw = ImGui::GetWindowDrawList();
			Draw->AddRectFilled(Start, {Start.x + FieldWidth, Start.y + ImGui::GetFrameHeight()}, ImGui::GetColorU32(ImGuiCol_FrameBg), 1.f);
			Draw->AddText({Start.x + FieldWidth - ImGui::CalcTextSize(Number).x - 5.f, Start.y + ImGui::GetStyle().FramePadding.y}, ImGui::GetColorU32(ImGuiCol_Text), Number);
			ImGui::Dummy({FieldWidth, ImGui::GetFrameHeight()});
		}
		ImGui::PopID();
	}

	constexpr int Resolutions[] = { 129, 257, 513, 1025, 2049 };
	constexpr const char* ResolutionNames[] = { "129", "257", "513", "1025", "2049" };
	constexpr int ExportSteps[] = { 1, 2, 4 };
	constexpr const char* ExportStepNames[] = { "1", "2", "4" };
	constexpr int TexSizes[] = { 1024, 2048, 4096 };
	constexpr const char* TexSizeNames[] = { "1024", "2048", "4096" };

	template<size_t N>
	int IndexOf(const int (&values)[N], int value)
	{
		for (size_t i = 0; i < N; ++i)
			if (values[i] == value)
				return int(i);
		return 0;
	}

	bool InputString(const char* label, xr_string& value)
	{
		char buffer[256];
		xr_strcpy(buffer, value.c_str());
		if (!ImGui::InputText(label, buffer, sizeof(buffer))) return false;
		value = buffer;
		return true;
	}
}

void UILeftBarForm::Draw()
{
	if (ImGui::Begin(NetAnomaly::TerrainPanelTitle(), nullptr))
	{
		DrawProject();
		if (ImGui::Checkbox(NetAnomaly::Label("3D material preview", "\xd0\x9c\xd0\xb0\xd1\x82\xd0\xb5\xd1\x80\xd0\xb8\xd0\xb0\xd0\xbb\xd1\x8b \xd0\xb2 3D"), &TTools->MaterialPreview))
			TTools->InvalidateRender();
		if (TTools->MaterialPreview && !TTools->MaterialDrawn() && !TTools->GrassOverlay)
			ImGui::TextDisabled(NetAnomaly::Label("Flat view / awaiting visible terrain", "\xd0\x9f\xd0\xbb\xd0\xbe\xd1\x81\xd0\xba\xd0\xb8\xd0\xb9 \xd0\xb2\xd0\xb8\xd0\xb4 \xd0\xb4\xd0\xbe \xd0\xbf\xd0\xbe\xd1\x8f\xd0\xb2\xd0\xbb\xd0\xb5\xd0\xbd\xd0\xb8\xd1\x8f \xd1\x80\xd0\xb5\xd0\xbb\xd1\x8c\xd0\xb5\xd1\x84\xd0\xb0"));
		DrawLayers();
		DrawExport();

		ImGui::Separator();
		if (TTools->CursorValid())
		{
			const Fvector& c = TTools->Cursor();
			ImGui::Text(NetAnomaly::Label("Cursor: %.1f, %.1f  height %.2f m", "\xd0\x9a\xd1\x83\xd1\x80\xd1\x81\xd0\xbe\xd1\x80 %.1f, %.1f  \xd0\xb2\xd1\x8b\xd1\x81\xd0\xbe\xd1\x82\xd0\xb0 %.2f \xd0\xbc"), c.x, c.z, c.y);
		}
		ImGui::TextDisabled(NetAnomaly::Label("LMB - brush, Shift+mouse - camera", "\xd0\x9b\xd0\x9a\xd0\x9c \xe2\x80\x94 \xd0\xba\xd0\xb8\xd1\x81\xd1\x82\xd1\x8c, Shift + \xd0\xbc\xd1\x8b\xd1\x88\xd1\x8c \xe2\x80\x94 \xd0\xba\xd0\xb0\xd0\xbc\xd0\xb5\xd1\x80\xd0\xb0"));
	}
	ImGui::End();
	if (ImGui::Begin(NetAnomaly::BrushPanelTitle(), nullptr))
	{
		DrawBrush();
	}
	ImGui::End();
}

void UILeftBarForm::DrawProject()
{
	ImGui::SetNextItemOpen(true, ImGuiCond_Once);
	if (!ImGui::CollapsingHeader(NetAnomaly::Label("Project", "\xd0\x9f\xd1\x80\xd0\xbe\xd0\xb5\xd0\xba\xd1\x82")))
		return;

	CTerrainData& data = TTools->Data;
	xr_strcpy(m_NameBuffer, data.Name.c_str());
	if (ImGui::InputText(NetAnomaly::Label("Name", "\xd0\x98\xd0\xbc\xd1\x8f"), m_NameBuffer, sizeof(m_NameBuffer), ImGuiInputTextFlags_CharsNoBlank))
	{
		data.Name = m_NameBuffer;
		TTools->Modified();
	}

	if (GetFileAttributesA(TTools->ProjectPath("brush_lab").c_str()) != INVALID_FILE_ATTRIBUTES && ImGui::Button(NetAnomaly::Label("Open brush lab", "\xd0\xa2\xd0\xb5\xd1\x81\xd1\x82 \xd0\xba\xd0\xb8\xd1\x81\xd1\x82\xd0\xb8")))
		TTools->OpenMaterialExample();
	ImGui::TextDisabled(NetAnomaly::Label("Name: A-Z, 0-9, dash or underscore", "\xd0\x98\xd0\xbc\xd1\x8f \xd0\xb8\xd0\xb7 A\xe2\x80\x93Z, 0\xe2\x80\x93""9, \xd0\xb4\xd0\xb5\xd1\x84\xd0\xb8\xd1\x81\xd0\xb0 \xd0\xb8 \xd0\xbf\xd0\xbe\xd0\xb4\xd1\x87\xd1\x91\xd1\x80\xd0\xba\xd0\xb8\xd0\xb2\xd0\xb0\xd0\xbd\xd0\xb8\xd1\x8f"));
	ImGui::Text(NetAnomaly::Label("Grid %u x %u, %.0f m, cell %.2f m", "\xd0\xa1\xd0\xb5\xd1\x82\xd0\xba\xd0\xb0 %u x %u, %.0f \xd0\xbc, \xd1\x88\xd0\xb0\xd0\xb3 %.2f \xd0\xbc"), data.Resolution, data.Resolution, data.Size, data.IsValid() ? data.CellSize() : 0.f);

	if (ImGui::TreeNode(NetAnomaly::Label("New terrain", "\xd0\x9d\xd0\xbe\xd0\xb2\xd1\x8b\xd0\xb9 \xd1\x80\xd0\xb5\xd0\xbb\xd1\x8c\xd0\xb5\xd1\x84")))
	{
		int res = IndexOf(Resolutions, TTools->NewResolution);
		if (ImGui::Combo(NetAnomaly::Label("Resolution", "\xd0\xa0\xd0\xb0\xd0\xb7\xd1\x80\xd0\xb5\xd1\x88\xd0\xb5\xd0\xbd\xd0\xb8\xd0\xb5"), &res, ResolutionNames, IM_ARRAYSIZE(ResolutionNames)))
			TTools->NewResolution = Resolutions[res];
		ImGui::InputFloat(NetAnomaly::Label("Size, m", "\xd0\xa0\xd0\xb0\xd0\xb7\xd0\xbc\xd0\xb5\xd1\x80, \xd0\xbc"), &TTools->NewSize, 16.f, 128.f, "%.0f");
		ImGui::InputFloat(NetAnomaly::Label("Base height, m", "\xd0\x92\xd1\x8b\xd1\x81\xd0\xbe\xd1\x82\xd0\xb0, \xd0\xbc"), &TTools->NewHeight, 1.f, 10.f, "%.1f");
		TTools->NewSize = std::clamp(TTools->NewSize, 16.f, 8192.f);

		if (ImGui::Button(NetAnomaly::Label("Create", "\xd0\xa1\xd0\xbe\xd0\xb7\xd0\xb4\xd0\xb0\xd1\x82\xd1\x8c")))
			ExecCommand(COMMAND_CLEAR);
		ImGui::TreePop();
	}

	if (ImGui::Button(NetAnomaly::Label("Save", "\xd0\xa1\xd0\xbe\xd1\x85\xd1\x80\xd0\xb0\xd0\xbd\xd0\xb8\xd1\x82\xd1\x8c")))
	{
		ExecCommand(COMMAND_SAVE);
		m_ProjectsListed = false;
	}
	ImGui::SameLine();
	if (ImGui::Button(NetAnomaly::Label("Undo", "\xd0\x9e\xd1\x82\xd0\xbc\xd0\xb5\xd0\xbd\xd0\xb0")))
		TTools->Undo();
	ImGui::SameLine();
	if (ImGui::Button(NetAnomaly::Label("Redo", "\xd0\x9f\xd0\xbe\xd0\xb2\xd1\x82\xd0\xbe\xd1\x80")))
		TTools->Redo();

	if (ImGui::TreeNode(NetAnomaly::Label("Open", "\xd0\x9e\xd1\x82\xd0\xba\xd1\x80\xd1\x8b\xd1\x82\xd1\x8c")))
	{
		if (!m_ProjectsListed || ImGui::Button(NetAnomaly::Label("Refresh", "\xd0\x9e\xd0\xb1\xd0\xbd\xd0\xbe\xd0\xb2\xd0\xb8\xd1\x82\xd1\x8c")))
		{
			TTools->ListProjects(m_Projects);
			m_ProjectsListed = true;
		}

		for (const xr_string& name : m_Projects)
		{
			if (ImGui::Selectable(name.c_str()))
				TTools->LoadProject(name.c_str());
		}
		ImGui::TreePop();
	}
}

void UILeftBarForm::DrawBrush()
{
	ImGui::SetNextItemOpen(true, ImGuiCond_Once);
	if (!ImGui::CollapsingHeader(NetAnomaly::Label("Brush", "\xd0\x9a\xd0\xb8\xd1\x81\xd1\x82\xd1\x8c")))
		return;

	const float Third = NetAnomaly::Panel::ColumnWidth(3);
	const float Half = NetAnomaly::Panel::ColumnWidth(2);
	const auto Mode = [](const char* Caption, ETerrainBrush Value, float Width)
	{
		if (NetAnomaly::Panel::Choice(Caption, TTools->Brush == Value, Width))
		{
			if (Value == ETerrainBrush::Paint || Value == ETerrainBrush::Grass)
			{
				TTools->SetGrassOverlay(Value == ETerrainBrush::Grass);
			}
			TTools->Brush = Value;
		}
	};
	Mode(NetAnomaly::Label("Raise", "\xd0\x9f\xd0\xbe\xd0\xb4\xd0\xbd\xd1\x8f\xd1\x82\xd1\x8c"), ETerrainBrush::Raise, Third);
	ImGui::SameLine();
	Mode(NetAnomaly::Label("Lower", "\xd0\x9e\xd0\xbf\xd1\x83\xd1\x81\xd1\x82\xd0\xb8\xd1\x82\xd1\x8c"), ETerrainBrush::Lower, Third);
	ImGui::SameLine();
	Mode(NetAnomaly::Label("Smooth", "\xd0\xa1\xd0\xb3\xd0\xbb\xd0\xb0\xd0\xb4\xd0\xb8\xd1\x82\xd1\x8c"), ETerrainBrush::Smooth, Third);
	Mode(NetAnomaly::Label("Flatten", "\xd0\x92\xd1\x8b\xd1\x80\xd0\xbe\xd0\xb2\xd0\xbd\xd1\x8f\xd1\x82\xd1\x8c"), ETerrainBrush::Flatten, Third);
	ImGui::SameLine();
	Mode(NetAnomaly::Label("Noise", "\xd0\xa8\xd1\x83\xd0\xbc"), ETerrainBrush::Noise, Third);
	ImGui::SameLine();
	Mode(NetAnomaly::Label("Paint", "\xd0\x9a\xd1\x80\xd0\xb0\xd1\x81\xd0\xba\xd0\xb0"), ETerrainBrush::Paint, Third);
	Mode(NetAnomaly::Label("Grass density", "\xd0\x93\xd1\x83\xd1\x81\xd1\x82\xd0\xbe\xd1\x82\xd0\xb0 \xd1\x82\xd1\x80\xd0\xb0\xd0\xb2\xd1\x8b"), ETerrainBrush::Grass, Half);
	bool overlay = TTools->GrassOverlay;
	ImGui::SameLine();
	if (ImGui::Checkbox(NetAnomaly::Label("Heat map", "\xd0\x9a\xd0\xb0\xd1\x80\xd1\x82\xd0\xb0 \xd0\xbf\xd0\xbb\xd0\xbe\xd1\x82\xd0\xbd\xd0\xbe\xd1\x81\xd1\x82\xd0\xb8"), &overlay))
		TTools->SetGrassOverlay(overlay);
	if (TTools->Brush == ETerrainBrush::Grass)
	{
		ImGui::SliderInt(NetAnomaly::Label("Target", "\xd0\x9f\xd0\xbb\xd0\xbe\xd1\x82\xd0\xbd\xd0\xbe\xd1\x81\xd1\x82\xd1\x8c"), &TTools->GrassPercent, 0, 100, "%d%%");
		if (ImGui::Button(NetAnomaly::Label("Erase", "\xd0\xa1\xd1\x82\xd0\xb5\xd1\x80\xd0\xb5\xd1\x82\xd1\x8c"))) TTools->GrassPercent = 0;
		ImGui::SameLine();
		if (ImGui::Button(NetAnomaly::Label("Sparse", "\xd0\xa0\xd0\xb5\xd0\xb4\xd0\xba\xd0\xbe"))) TTools->GrassPercent = 20;
		ImGui::SameLine();
		if (ImGui::Button(NetAnomaly::Label("Dense", "\xd0\x93\xd1\x83\xd1\x81\xd1\x82\xd0\xbe"))) TTools->GrassPercent = 100;
		ImGui::TextWrapped(NetAnomaly::Label("Green = dense. Save this project, then apply it to grass slots in Level Editor > Detail Objects.", "\xd0\x97\xd0\xb5\xd0\xbb\xd1\x91\xd0\xbd\xd1\x8b\xd0\xb9 \xd1\x86\xd0\xb2\xd0\xb5\xd1\x82 \xd0\xbe\xd0\xb7\xd0\xbd\xd0\xb0\xd1\x87\xd0\xb0\xd0\xb5\xd1\x82 \xd0\xb3\xd1\x83\xd1\x81\xd1\x82\xd1\x83\xd1\x8e \xd1\x82\xd1\x80\xd0\xb0\xd0\xb2\xd1\x83. \xd0\xa1\xd0\xbe\xd1\x85\xd1\x80\xd0\xb0\xd0\xbd\xd0\xb8\xd1\x82\xd0\xb5 \xd0\xbf\xd1\x80\xd0\xbe\xd0\xb5\xd0\xba\xd1\x82 \xd0\xb8 \xd0\xbf\xd1\x80\xd0\xb8\xd0\xbc\xd0\xb5\xd0\xbd\xd0\xb8\xd1\x82\xd0\xb5 \xd0\xb5\xd0\xb3\xd0\xbe \xd0\xb2 \xd1\x80\xd0\xb0\xd0\xb7\xd0\xb4\xd0\xb5\xd0\xbb\xd0\xb5 \xc2\xab\xd0\xa2\xd1\x80\xd0\xb0\xd0\xb2\xd0\xb0 \xd0\xb8 \xd0\xb4\xd0\xb5\xd1\x82\xd0\xb0\xd0\xbb\xd0\xb8\xc2\xbb \xd1\x83\xd1\x80\xd0\xbe\xd0\xb2\xd0\xbd\xd1\x8f."));
		if (TTools->CursorValid())
		{
			float gx, gz;
			const auto& p = TTools->Cursor();
			const auto& data = TTools->Data;
			if (data.WorldToGrid(p.x, p.z, gx, gz))
			{
				const u32 i = u32(gz + 0.5f) * data.Resolution + u32(gx + 0.5f);
				ImGui::Text(NetAnomaly::Label("Under brush: %.0f%%", "\xd0\x9f\xd0\xbe\xd0\xb4 \xd0\xba\xd0\xb8\xd1\x81\xd1\x82\xd1\x8c\xd1\x8e %.0f%%"), data.Grass[i] * (100.f / 255.f));
			}
		}
	}

	ImGui::Spacing();
	ImGui::Separator();
	ImGui::Spacing();
	const float minRadius = TTools->Data.IsValid() ? std::max(.01f, TTools->Data.CellSize()) : .5f;
	const float maxRadius = std::max(200.f, minRadius*2.f);
	TTools->BrushRadius = std::clamp(TTools->BrushRadius,minRadius,maxRadius);
	BrushSlider(NetAnomaly::Label("Radius, m", "\xd0\xa0\xd0\xb0\xd0\xb4\xd0\xb8\xd1\x83\xd1\x81, \xd0\xbc"), &TTools->BrushRadius, minRadius, maxRadius, "%.2f",
		ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
	if (TTools->Brush == ETerrainBrush::Paint)
	{
		auto& data = TTools->Data;
		ImGui::Checkbox(NetAnomaly::Label("Blend edges only", "\xd0\xa2\xd0\xbe\xd0\xbb\xd1\x8c\xd0\xba\xd0\xbe \xd0\xb3\xd1\x80\xd0\xb0\xd0\xbd\xd0\xb8\xd1\x86\xd1\x8b"), &TTools->SmoothMaterials);
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip(NetAnomaly::Label("Smooth the four material channels. Height and grass stay intact.", "\xd0\xa1\xd0\xb3\xd0\xbb\xd0\xb0\xd0\xb6\xd0\xb8\xd0\xb2\xd0\xb0\xd0\xb5\xd1\x82 \xd1\x87\xd0\xb5\xd1\x82\xd1\x8b\xd1\x80\xd0\xb5 \xd0\xba\xd0\xb0\xd0\xbd\xd0\xb0\xd0\xbb\xd0\xb0 \xd0\xbc\xd0\xb0\xd1\x82\xd0\xb5\xd1\x80\xd0\xb8\xd0\xb0\xd0\xbb\xd0\xb0, \xd1\x81\xd0\xbe\xd1\x85\xd1\x80\xd0\xb0\xd0\xbd\xd1\x8f\xd1\x8f \xd0\xb2\xd1\x8b\xd1\x81\xd0\xbe\xd1\x82\xd1\x83 \xd0\xb8 \xd1\x82\xd1\x80\xd0\xb0\xd0\xb2\xd1\x83."));
		if (ImGui::Button(NetAnomaly::Label("Soft soil", "\xd0\x93\xd1\x80\xd1\x83\xd0\xbd\xd1\x82"))) { TTools->PaintSoftness = .88f; TTools->PaintOpacity = .62f; TTools->SmoothMaterials = false; }
		ImGui::SameLine();
		if (ImGui::Button(NetAnomaly::Label("Road", "\xd0\x94\xd0\xbe\xd1\x80\xd0\xbe\xd0\xb3\xd0\xb0"))) { TTools->PaintSoftness = .25f; TTools->PaintOpacity = 1.f; TTools->SmoothMaterials = false; }
		ImGui::SameLine();
		if (ImGui::Button(NetAnomaly::Label("Feather", "\xd0\xa0\xd0\xb0\xd1\x81\xd1\x82\xd1\x83\xd1\x88\xd1\x91\xd0\xb2\xd0\xba\xd0\xb0"))) { TTools->PaintSoftness = .72f; TTools->PaintOpacity = .8f; TTools->SmoothMaterials = true; }
		int opacity = int(TTools->PaintOpacity * 100.f + .5f);
		int softness = int(TTools->PaintSoftness * 100.f + .5f);
		if (ImGui::SliderInt(NetAnomaly::Label("Opacity", "\xd0\x9d\xd0\xb5\xd0\xbf\xd1\x80\xd0\xbe\xd0\xb7\xd1\x80."), &opacity, 1, 100, "%d%%", ImGuiSliderFlags_AlwaysClamp))
			TTools->PaintOpacity = opacity / 100.f;
		if (ImGui::SliderInt(NetAnomaly::Label("Softness", "\xd0\x9c\xd1\x8f\xd0\xb3\xd0\xba\xd0\xbe\xd1\x81\xd1\x82\xd1\x8c"), &softness, 0, 100, "%d%%", ImGuiSliderFlags_AlwaysClamp))
			TTools->PaintSoftness = softness / 100.f;
		if (!ImGui::GetIO().WantTextInput && !ImGui::IsAnyItemActive())
		{
			if (ImGui::IsKeyPressed(ImGuiKey_LeftBracket)) TTools->BrushRadius = std::max(minRadius, TTools->BrushRadius / 1.15f);
			if (ImGui::IsKeyPressed(ImGuiKey_RightBracket)) TTools->BrushRadius = std::min(maxRadius, TTools->BrushRadius * 1.15f);
		}
		const float pixels = std::max(36.f, std::min(67.f, (ImGui::GetContentRegionAvail().x - 30.f) / 4.f));
		float under[4] = {};
		if (TTools->CursorValid())
		{
			const auto& point = TTools->Cursor();
			float gx, gz;
			if (data.WorldToGrid(point.x, point.z, gx, gz)) data.WeightsAt(gx, gz, under);
		}
		for (int l = 0; l < 4; ++l)
		{
			if (l) ImGui::SameLine(0, 6.f);
			ImGui::PushID(l);
			const auto& layer = data.Layers[l];
			const ImVec2 p = ImGui::GetCursorScreenPos();
			if (ImGui::InvisibleButton("material", ImVec2(pixels,pixels + ImGui::GetTextLineHeight() + 5.f)))
			{
				TTools->PaintLayer = l;
				TTools->SmoothMaterials = false;
			}
			auto* draw = ImGui::GetWindowDrawList();
			const bool hovered = ImGui::IsItemHovered();
			const bool active = l == TTools->PaintLayer && !TTools->SmoothMaterials;
			const u32 border = active ? IM_COL32(241,183,77,255) : hovered ? IM_COL32(191,203,210,255) : IM_COL32(72,81,91,255);
			constexpr int tiles = 22;
			for (int y = 0; y < tiles; ++y)
				for (int x = 0; x < tiles; ++x)
				{
					const float cell = pixels / float(tiles);
					const u32 c = layer.Sample(float(x) / tiles * layer.TileMeters, -float(y) / tiles * layer.TileMeters);
					draw->AddRectFilled({p.x + x*cell,p.y + y*cell}, {p.x + (x+1)*cell+.15f,p.y + (y+1)*cell+.15f},
						IM_COL32(color_get_R(c),color_get_G(c),color_get_B(c),255));
				}
			draw->AddRect(p, {p.x + pixels,p.y + pixels}, border, 1.f, 0, active ? 2.5f : 1.f);
			char label[20];
			if (TTools->CursorValid())
				xr_sprintf(label,"%c %d%%","RGBA"[l],int(under[l] * 100.f + .5f));
			else
				xr_sprintf(label,"%c  %d","RGBA"[l],l+1);
			draw->AddText({p.x,p.y + pixels + 3.f}, active ? border : ImGui::GetColorU32(ImGuiCol_Text),label);
			if (hovered) ImGui::SetTooltip(NetAnomaly::Label("%s\n%s\nRepeat: %.2f m", "%s\n%s\n\xd0\x9f\xd0\xbe\xd0\xb2\xd1\x82\xd0\xbe\xd1\x80 %.2f \xd0\xbc"),layer.Name.c_str(),
				layer.Texture.empty() ? NetAnomaly::Label("Solid colour", "\xd0\xa1\xd0\xbf\xd0\xbb\xd0\xbe\xd1\x88\xd0\xbd\xd0\xbe\xd0\xb9 \xd1\x86\xd0\xb2\xd0\xb5\xd1\x82") : layer.Texture.c_str(), layer.TileMeters);
			ImGui::PopID();
		}
		const auto& current = data.Layers[TTools->PaintLayer];
		ImGui::TextWrapped(NetAnomaly::Label("Active: %s", "\xd0\x92\xd1\x8b\xd0\xb1\xd1\x80\xd0\xb0\xd0\xbd\xd0\xbe %s"), TTools->SmoothMaterials ? NetAnomaly::Label("Smooth transitions", "\xd0\x9f\xd0\xbb\xd0\xb0\xd0\xb2\xd0\xbd\xd1\x8b\xd0\xb5 \xd0\xbf\xd0\xb5\xd1\x80\xd0\xb5\xd1\x85\xd0\xbe\xd0\xb4\xd1\x8b") : current.Name.c_str());
		const ImVec2 pos = ImGui::GetCursorScreenPos();
		const auto maxWidth = ImGui::GetContentRegionAvail().x;
		ImGui::Dummy({maxWidth, 34.f});
		auto* list = ImGui::GetWindowDrawList();
		list->AddRectFilled(pos,{pos.x+maxWidth,pos.y+30.f},IM_COL32(26,30,34,255),4.f);
		for (int step=0; step < 80; ++step)
		{
			const float alpha = TTools->PaintOpacity * TerrainWeights::Tip(std::fabs((step+.5f)/40.f-1.f),TTools->PaintSoftness);
			const float width = maxWidth/80.f;
			list->AddRectFilled({pos.x+step*width,pos.y+29.f-alpha*27.f},{pos.x+(step+1)*width+.15f,pos.y+29.f},IM_COL32(93,187,172,212));
		}
		ImGui::TextWrapped(NetAnomaly::Label("[ ] size. One stroke, one opacity. Release and paint again to build up.", "[ ] \xd0\xbc\xd0\xb5\xd0\xbd\xd1\x8f\xd1\x8e\xd1\x82 \xd1\x80\xd0\xb0\xd0\xb7\xd0\xbc\xd0\xb5\xd1\x80. \xd0\x94\xd0\xbb\xd1\x8f \xd1\x83\xd1\x81\xd0\xb8\xd0\xbb\xd0\xb5\xd0\xbd\xd0\xb8\xd1\x8f \xd1\x8d\xd1\x84\xd1\x84\xd0\xb5\xd0\xba\xd1\x82\xd0\xb0 \xd0\xbe\xd1\x82\xd0\xbf\xd1\x83\xd1\x81\xd1\x82\xd0\xb8\xd1\x82\xd0\xb5 \xd0\xba\xd0\xbd\xd0\xbe\xd0\xbf\xd0\xba\xd1\x83 \xd0\xb8 \xd0\xbf\xd0\xbe\xd0\xb2\xd1\x82\xd0\xbe\xd1\x80\xd0\xb8\xd1\x82\xd0\xb5 \xd0\xbc\xd0\xb0\xd0\xb7\xd0\xbe\xd0\xba."));
		if (data.IsValid() && TTools->BrushRadius * TTools->PaintSoftness < data.CellSize() * 1.5f)
			ImGui::TextWrapped(NetAnomaly::Label("For a softer edge increase radius or grid resolution.", "\xd0\x94\xd0\xbb\xd1\x8f \xd0\xbc\xd1\x8f\xd0\xb3\xd0\xba\xd0\xbe\xd0\xb3\xd0\xbe \xd0\xba\xd1\x80\xd0\xb0\xd1\x8f \xd1\x83\xd0\xb2\xd0\xb5\xd0\xbb\xd0\xb8\xd1\x87\xd1\x8c\xd1\x82\xd0\xb5 \xd1\x80\xd0\xb0\xd0\xb4\xd0\xb8\xd1\x83\xd1\x81 \xd0\xb8\xd0\xbb\xd0\xb8 \xd1\x80\xd0\xb0\xd0\xb7\xd1\x80\xd0\xb5\xd1\x88\xd0\xb5\xd0\xbd\xd0\xb8\xd0\xb5 \xd1\x81\xd0\xb5\xd1\x82\xd0\xba\xd0\xb8."));
	}
	else
	{
		BrushSlider(NetAnomaly::Label("Strength", "\xd0\xa1\xd0\xb8\xd0\xbb\xd0\xb0"), &TTools->BrushStrength, 0.05f, 50.f, "%.2f", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
		BrushSlider(NetAnomaly::Label("Falloff", "\xd0\x97\xd0\xb0\xd1\x82\xd1\x83\xd1\x85\xd0\xb0\xd0\xbd\xd0\xb8\xd0\xb5"), &TTools->BrushFalloff, 0.f, 1.f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
	}


}

void UILeftBarForm::DrawLayers()
{
	if (!ImGui::CollapsingHeader(NetAnomaly::Label("Layers", "\xd0\xa1\xd0\xbb\xd0\xbe\xd0\xb8")))
		return;

	CTerrainData& data = TTools->Data;
	for (u32 l = 0; l < CTerrainData::LayerCount; ++l)
	{
		ImGui::PushID(int(l));
		STerrainLayer& layer = data.Layers[l];

		float color[3] = { color_get_R(layer.PreviewColor) / 255.f, color_get_G(layer.PreviewColor) / 255.f, color_get_B(layer.PreviewColor) / 255.f };
		if (ImGui::ColorEdit3("##color", color, ImGuiColorEditFlags_NoInputs))
		{
			layer.PreviewColor = color_rgba(u32(color[0] * 255.f), u32(color[1] * 255.f), u32(color[2] * 255.f), 255);
			TTools->Modified();
			TTools->InvalidateRender();
		}
		ImGui::SameLine();
		if (InputString("##name", layer.Name)) TTools->Modified();
		if (ImGui::BeginCombo("DDS", layer.Texture.empty() ? NetAnomaly::Label("Solid colour", "\xd0\xa1\xd0\xbf\xd0\xbb\xd0\xbe\xd1\x88\xd0\xbd\xd0\xbe\xd0\xb9 \xd1\x86\xd0\xb2\xd0\xb5\xd1\x82") : layer.Texture.c_str()))
		{
			static xr_vector<xr_string> textures;
			static char filter[96]{};
			if (textures.empty() || ImGui::Button(NetAnomaly::Label("Refresh DDS list", "\xd0\x9e\xd0\xb1\xd0\xbd\xd0\xbe\xd0\xb2\xd0\xb8\xd1\x82\xd1\x8c \xd1\x81\xd0\xbf\xd0\xb8\xd1\x81\xd0\xbe\xd0\xba DDS")))
			{
				textures.clear();
				FS_FileSet files;
				FS.file_list(files, "$game_textures$", FS_ListFiles | FS_ClampExt, "*.dds");
				for (const auto& file : files)
				{
					const xr_string name = file.name;
					if (name.find("_bump") == xr_string::npos && name.find("_mask") == xr_string::npos &&
						!name.StartWith("ed\\") && !name.StartWith("ui\\") && name.size() <= 160)
						textures.push_back(name);
				}
			}
			ImGui::InputTextWithHint("##find", NetAnomaly::Label("Find texture...", "\xd0\x9f\xd0\xbe\xd0\xb8\xd1\x81\xd0\xba \xd1\x82\xd0\xb5\xd0\xba\xd1\x81\xd1\x82\xd1\x83\xd1\x80\xd1\x8b..."), filter, sizeof(filter));
			auto apply = [&](const char* name)
			{
				if (!layer.SetTexture(name))
				{
					ELog.DlgMsg(mtError, "Cannot read DDS: %s", name);
					return;
				}
				TTools->Modified();
				TTools->InvalidateRender();
			};
			if (ImGui::Selectable(NetAnomaly::Label("Solid colour", "\xd0\xa1\xd0\xbf\xd0\xbb\xd0\xbe\xd1\x88\xd0\xbd\xd0\xbe\xd0\xb9 \xd1\x86\xd0\xb2\xd0\xb5\xd1\x82"), layer.Texture.empty())) apply("");
			int shown = 0;
			for (const auto& name : textures)
			{
				if (filter[0] && !strstr(name.c_str(), filter)) continue;
				if (++shown > 120) { ImGui::TextDisabled(NetAnomaly::Label("Narrow the search...", "\xd0\xa3\xd1\x82\xd0\xbe\xd1\x87\xd0\xbd\xd0\xb8\xd1\x82\xd0\xb5 \xd0\xb7\xd0\xb0\xd0\xbf\xd1\x80\xd0\xbe\xd1\x81...")); break; }
				if (ImGui::Selectable(name.c_str(), name == layer.Texture)) apply(name.c_str());
			}
			ImGui::EndCombo();
		}
		if (!layer.Texture.empty())
		{
			if (layer.Pixels.empty()) ImGui::TextColored(ImVec4(1.f, 0.5f, 0.25f, 1.f), NetAnomaly::Label("Missing DDS; colour fallback", "\xd0\x9d\xd0\xb5\xd1\x82 DDS, \xd0\xb8\xd1\x81\xd0\xbf\xd0\xbe\xd0\xbb\xd1\x8c\xd0\xb7\xd1\x83\xd0\xb5\xd1\x82\xd1\x81\xd1\x8f \xd1\x86\xd0\xb2\xd0\xb5\xd1\x82"));
			if (ImGui::SliderFloat(NetAnomaly::Label("Tile, m", "\xd0\x9f\xd0\xbe\xd0\xb2\xd1\x82\xd0\xbe\xd1\x80, \xd0\xbc"), &layer.TileMeters, 0.25f, 512.f, "%.2f",
				ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp))
			{
				TTools->Modified();
				TTools->InvalidateRender();
			}
		}
		if (DrawTerrainLayerDetail(layer))
		{
			TTools->Modified();
			TTools->InvalidateRender();
		}
		ImGui::Separator();
		ImGui::PopID();
	}
	ImGui::TextDisabled(NetAnomaly::Label("Mask channels: R, G, B, A = layers 1-4", "\xd0\x9a\xd0\xb0\xd0\xbd\xd0\xb0\xd0\xbb\xd1\x8b R, G, B, A \xe2\x80\x94 \xd1\x81\xd0\xbb\xd0\xbe\xd0\xb8 1\xe2\x80\x93""4"));
}

void UILeftBarForm::DrawExport()
{
	ImGui::SetNextItemOpen(true, ImGuiCond_Once);
	if (!ImGui::CollapsingHeader(NetAnomaly::Label("Export", "\xd0\xad\xd0\xba\xd1\x81\xd0\xbf\xd0\xbe\xd1\x80\xd1\x82")))
		return;

	CTerrainData& data = TTools->Data;
	if (InputString(NetAnomaly::Label("Shader", "\xd0\xa8\xd0\xb5\xd0\xb9\xd0\xb4\xd0\xb5\xd1\x80"), data.Shader)) TTools->Modified();
	if (InputString(NetAnomaly::Label("Game material", "\xd0\x9c\xd0\xb0\xd1\x82\xd0\xb5\xd1\x80\xd0\xb8\xd0\xb0\xd0\xbb"), data.GameMtl)) TTools->Modified();
	if (InputString(NetAnomaly::Label("Thm template", "\xd0\xa8\xd0\xb0\xd0\xb1\xd0\xbb\xd0\xbe\xd0\xbd THM"), data.ThmTemplate)) TTools->Modified();
	if (ImGui::Button(NetAnomaly::Label("Use neutral RGBA THM", "\xd0\x9d\xd0\xb5\xd0\xb9\xd1\x82\xd1\x80\xd0\xb0\xd0\xbb\xd1\x8c\xd0\xbd\xd1\x8b\xd0\xb9 THM \xd0\xb4\xd0\xbb\xd1\x8f RGBA")))
	{
		data.ThmTemplate = "builtin\\rgba";
		TTools->Modified();
	}
	if (ImGui::IsItemHovered()) ImGui::SetTooltip(NetAnomaly::Label("Use when no game template is available. Saves a colour/weight pair, not a game shader.", "\xd0\x91\xd0\xb5\xd0\xb7 \xd0\xb8\xd0\xb3\xd1\x80\xd0\xbe\xd0\xb2\xd0\xbe\xd0\xb3\xd0\xbe \xd1\x88\xd0\xb0\xd0\xb1\xd0\xbb\xd0\xbe\xd0\xbd\xd0\xb0 \xd1\x81\xd0\xbe\xd1\x85\xd1\x80\xd0\xb0\xd0\xbd\xd1\x8f\xd1\x8e\xd1\x82\xd1\x81\xd1\x8f \xd1\x86\xd0\xb2\xd0\xb5\xd1\x82 \xd0\xb8 \xd0\xb2\xd0\xb5\xd1\x81\xd0\xb0 \xd0\xb1\xd0\xb5\xd0\xb7 \xd0\xb8\xd0\xb3\xd1\x80\xd0\xbe\xd0\xb2\xd0\xbe\xd0\xb3\xd0\xbe \xd1\x88\xd0\xb5\xd0\xb9\xd0\xb4\xd0\xb5\xd1\x80\xd0\xb0."));

	int step = IndexOf(ExportSteps, TTools->ExportStep);
	if (ImGui::Combo(NetAnomaly::Label("Mesh step", "\xd0\xa8\xd0\xb0\xd0\xb3 \xd1\x81\xd0\xb5\xd1\x82\xd0\xba\xd0\xb8"), &step, ExportStepNames, IM_ARRAYSIZE(ExportStepNames)))
		TTools->ExportStep = ExportSteps[step];

	int tex = IndexOf(TexSizes, TTools->ExportTexSize);
	if (ImGui::Combo(NetAnomaly::Label("Texture size", "\xd0\xa2\xd0\xb5\xd0\xba\xd1\x81\xd1\x82\xd1\x83\xd1\x80\xd0\xb0"), &tex, TexSizeNames, IM_ARRAYSIZE(TexSizeNames)))
		TTools->ExportTexSize = TexSizes[tex];

	ImGui::TextDisabled(NetAnomaly::Label("Object: %s", "\xd0\x9e\xd0\xb1\xd1\x8a\xd0\xb5\xd0\xba\xd1\x82 %s"), TTools->ObjectRef().c_str());

	if (ImGui::Button(NetAnomaly::Label("Export", "\xd0\xad\xd0\xba\xd1\x81\xd0\xbf\xd0\xbe\xd1\x80\xd1\x82")))
		TTools->Export();
	ImGui::SameLine();
	if (ImGui::Button(NetAnomaly::Label("Save to Level Library", "\xd0\x92 \xd0\xb1\xd0\xb8\xd0\xb1\xd0\xbb\xd0\xb8\xd0\xbe\xd1\x82\xd0\xb5\xd0\xba\xd1\x83 \xd1\x83\xd1\x80\xd0\xbe\xd0\xb2\xd0\xbd\xd1\x8f")))
		TTools->ExportToLevelLibrary();
}
