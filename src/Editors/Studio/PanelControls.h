#pragma once
#include <imgui.h>
#include <algorithm>
#include <cmath>

namespace NetAnomaly::Panel
{
inline float ColumnWidth(int Count)
{
	return std::max(1.f, std::floor((ImGui::GetContentRegionAvail().x - (Count - 1) * ImGui::GetStyle().ItemSpacing.x) / Count));
}

inline bool Choice(const char* Caption, bool Selected, float Width)
{
	if (Selected)
	{
		ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(248, 194, 108, 255));
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, IM_COL32(255, 212, 139, 255));
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, IM_COL32(228, 169, 80, 255));
		ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(33, 29, 24, 255));
	}
	const bool Clicked = ImGui::Button(Caption, {Width, ImGui::GetFrameHeight()});
	if (Selected)
	{
		ImGui::PopStyleColor(4);
	}
	if (ImGui::IsItemHovered() && ImGui::CalcTextSize(Caption, nullptr, true).x + ImGui::GetStyle().FramePadding.x * 2 > Width)
	{
		ImGui::SetTooltip("%s", Caption);
	}
	return Clicked;
}

inline void EmptySelection(const char* Hint)
{
	ImGui::Spacing();
	ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
	ImGui::TextWrapped("%s", Hint);
	ImGui::PopStyleColor();
	ImGui::Spacing();
}
}
