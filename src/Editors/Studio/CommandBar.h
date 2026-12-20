#pragma once
#include "Language.h"
#include "IconsFontAwesome6.h"
#include <imgui.h>

namespace NetAnomaly
{
class CommandBar
{
public:
	CommandBar()
	{
		const auto* View = ImGui::GetMainViewport();
		Height = XRay::ImGui::GetEditorSize(XRay::ImGui::EEditorSizes::ButtonSize);
		const float Padding = XRay::ImGui::GetEditorSize(XRay::ImGui::EEditorSizes::ToolbarPadding);
		Compact = View->Size.x < ImGui::GetFontSize() * 59.f;
		ImGui::SetNextWindowPos({View->Pos.x, View->Pos.y + UI->GetMenuBarHeight()});
		ImGui::SetNextWindowSize({View->Size.x, Height + 2 * Padding});
		ImGui::SetNextWindowViewport(View->ID);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, {2, 2});
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {6, Padding});
		ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.f);
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {2, 0});
		ImGui::PushStyleColor(ImGuiCol_WindowBg, IM_COL32(69, 69, 69, 255));
		ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(58, 58, 58, 255));
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, IM_COL32(98, 87, 68, 255));
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, IM_COL32(117, 89, 48, 255));
		ImGui::Begin("TOOLBAR", nullptr, ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
	}

	~CommandBar()
	{
		ImGui::End();
		ImGui::PopStyleColor(4);
		ImGui::PopStyleVar(5);
	}

	void Separate() const
	{
		const auto Start = ImGui::GetCursorScreenPos();
		ImGui::GetWindowDrawList()->AddLine({Start.x + 4, Start.y + 2}, {Start.x + 4, Start.y + Height - 2}, IM_COL32(39, 39, 39, 255));
		ImGui::Dummy({9, Height});
		ImGui::SameLine();
	}

	bool Action(const char* Id, const char* Icon, const char* Caption, bool ShowText = false, bool Selected = false, bool Enabled = true) const
	{
		const float Font = ImGui::GetFontSize();
		const bool Visible = ShowText && !Compact;
		const float Width = Height + (Visible ? ImGui::CalcTextSize(Caption).x + Font * .65f : 0);
		ImGui::BeginDisabled(!Enabled);
		ImGui::PushID(Id);
		const auto Start = ImGui::GetCursorScreenPos();
		if (Selected)
		{
			ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(109, 82, 44, 255));
		}
		const bool Pressed = ImGui::Button("##action", {Width, Height});
		if (Selected)
		{
			ImGui::PopStyleColor();
		}
		const float Y = Start.y + (Height - Font) * .5f;
		auto* Draw = ImGui::GetWindowDrawList();
		Draw->AddText({Start.x + (Height - ImGui::CalcTextSize(Icon).x) * .5f, Y}, ImGui::GetColorU32(ImGuiCol_SliderGrab), Icon);
		if (Visible)
		{
			Draw->AddText({Start.x + Height, Y}, ImGui::GetColorU32(ImGuiCol_Text), Caption);
		}
		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("%s", Caption);
		}
		ImGui::PopID();
		ImGui::EndDisabled();
		ImGui::SameLine();
		return Pressed;
	}

private:
	float Height;
	bool Compact;
};
}
