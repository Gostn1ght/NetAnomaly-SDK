#pragma once
#include <imgui_internal.h>

namespace NetAnomaly::VisualWorkspace
{
inline bool ResetRequested = false;

inline void Prepare(const char* Inspector)
{
	static bool Initialized = false;
	if (Initialized && !ResetRequested)
	{
		return;
	}
	const auto* Host = ImGui::FindWindowByName("MyDockspace");
	if (!Host)
	{
		return;
	}
	const ImGuiID Root = ImHashStr("MyDockspace", 0, Host->ID);
	const auto* Node = ImGui::DockBuilderGetNode(Root);
	if (!Node || Node->Size.x < 480.f || Node->Size.y < 320.f)
	{
		return;
	}
	Initialized = true;
	if (!ResetRequested && (Node->ChildNodes[0] || Node->ChildNodes[1]))
	{
		return;
	}
	ResetRequested = false;
	ImGui::DockBuilderRemoveNodeDockedWindows(Root, false);
	ImGui::DockBuilderRemoveNodeChildNodes(Root);
	ImGuiID Remaining = 0;
	ImGuiID Center = 0;
	const auto Library = ImGui::DockBuilderSplitNode(Root, ImGuiDir_Left, 0.22f, nullptr, &Remaining);
	const auto Properties = ImGui::DockBuilderSplitNode(Remaining, ImGuiDir_Right, 0.28f, nullptr, &Center);
	ImGui::DockBuilderDockWindow("LeftBar", Library);
	ImGui::DockBuilderDockWindow(Inspector, Properties);
	ImGui::DockBuilderDockWindow("Render##0", Center);
	ImGui::DockBuilderFinish(Root);
}
}
