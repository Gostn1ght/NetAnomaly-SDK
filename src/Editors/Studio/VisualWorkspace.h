#pragma once
#include <imgui_internal.h>
#include "Language.h"

namespace NetAnomaly::VisualWorkspace
{
inline const char* LibraryTitle()
{
	return NetAnomaly::Label("\xef\x86\x87  Library###StudioLibrary", "\xef\x86\x87  \xd0\x91\xd0\xb8\xd0\xb1\xd0\xbb\xd0\xb8\xd0\xbe\xd1\x82\xd0\xb5\xd0\xba\xd0\xb0\x23\x23\x23\x53\x74\x75\x64\x69\x6f\x4c\x69\x62\x72\x61\x72\x79");
}

inline const char* InspectorTitle()
{
	return NetAnomaly::Label("\xef\x87\x9e  Details###StudioInspector", "\xef\x87\x9e  \xd0\xa1\xd0\xb2\xd0\xbe\xd0\xb9\xd1\x81\xd1\x82\xd0\xb2\xd0\xb0\x23\x23\x23\x53\x74\x75\x64\x69\x6f\x49\x6e\x73\x70\x65\x63\x74\x6f\x72");
}

inline bool ResetRequested = false;

inline void Prepare()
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
	if (!ResetRequested && ImGui::FindWindowSettingsByID(ImHashStr(LibraryTitle())) && (Node->ChildNodes[0] || Node->ChildNodes[1]))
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
	ImGui::DockBuilderDockWindow(LibraryTitle(), Library);
	ImGui::DockBuilderDockWindow(InspectorTitle(), Properties);
	ImGui::DockBuilderDockWindow("Render##0", Center);
	ImGui::DockBuilderFinish(Root);
}
}
