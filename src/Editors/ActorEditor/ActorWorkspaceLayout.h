#pragma once

// Private to ActorEditor: the other native tools keep their own saved layouts.
#include <imgui_internal.h>
#include "../Studio/Language.h"

namespace NetAnomaly::ActorWorkspace
{
inline const char* Outliner()
{
	return NetAnomaly::Label("\xef\x97\x97  Asset Outliner###NA.Actor.Outliner", "\xef\x97\x97  \xd0\x94\xd0\xb5\xd1\x80\xd0\xb5\xd0\xb2\xd0\xbe\x20\xd0\xbc\xd0\xbe\xd0\xb4\xd0\xb5\xd0\xbb\xd0\xb8###NA.Actor.Outliner");
}
inline const char* Details()
{
	return NetAnomaly::Label("\xef\x87\x9e  Details###NA.Actor.Details", "\xef\x87\x9e  \xd0\xa1\xd0\xb2\xd0\xbe\xd0\xb9\xd1\x81\xd1\x82\xd0\xb2\xd0\xb0###NA.Actor.Details");
}
inline const char* Preview()
{
	return NetAnomaly::Label("\xef\x81\xae  Preview Settings###NA.Actor.Preview", "\xef\x81\xae  \xd0\x9f\xd1\x80\xd0\xb5\xd0\xb4\xd0\xbf\xd1\x80\xd0\xbe\xd1\x81\xd0\xbc\xd0\xbe\xd1\x82\xd1\x80###NA.Actor.Preview");
}
inline const char* Timeline()
{
	return NetAnomaly::Label("Model Workshop###NA.Actor.Timeline", "\xd0\x9c\xd0\xb0\xd1\x81\xd1\x82\xd0\xb5\xd1\x80\xd1\x81\xd0\xba\xd0\xb0\xd1\x8f\x20\xd0\xbc\xd0\xbe\xd0\xb4\xd0\xb5\xd0\xbb\xd0\xb5\xd0\xb9###NA.Actor.Timeline");
}

inline bool Prepare(bool reset)
{
    // Match XrUIManager::Draw's existing host and ID without creating a second dockspace.
    const auto* host = ImGui::FindWindowByName("MyDockspace");
    if (!host)
        return false;

    const ImGuiID root = ImHashStr("MyDockspace", 0, host->ID);
    const auto* node = ImGui::DockBuilderGetNode(root);
    if (!node || node->Size.x < 480.f || node->Size.y < 320.f)
        return false;

    // A user can intentionally undock the timeline. Its saved window, not its DockId,
    // determines whether this editor has already been initialized.
    if (!reset && ImGui::FindWindowSettingsByID(ImHashStr(Timeline())))
        return true;

    ImGui::DockBuilderRemoveNodeDockedWindows(root, false);
    ImGui::DockBuilderRemoveNodeChildNodes(root);

    ImGuiID upper = 0, middleRight = 0, center = 0;
    const auto bottom = ImGui::DockBuilderSplitNode(root, ImGuiDir_Down, 0.30f, nullptr, &upper);
    const auto left = ImGui::DockBuilderSplitNode(upper, ImGuiDir_Left, 0.19f, nullptr, &middleRight);
    const auto right = ImGui::DockBuilderSplitNode(middleRight, ImGuiDir_Right, 0.27f, nullptr, &center);

    ImGui::DockBuilderDockWindow("Render##0", center);
    ImGui::DockBuilderDockWindow(Outliner(), left);
    ImGui::DockBuilderDockWindow(Details(), right);
    ImGui::DockBuilderDockWindow(Preview(), right);
    ImGui::DockBuilderDockWindow(Timeline(), bottom);
    ImGui::DockBuilderFinish(root);
    return true;
}
}
