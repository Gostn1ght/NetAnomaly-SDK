#pragma once

// Private to ActorEditor: the other native tools keep their own saved layouts.
#include <imgui_internal.h>

namespace NetAnomaly::ActorWorkspace
{
inline constexpr char Outliner[] = "Asset Outliner###NA.Actor.Outliner";
inline constexpr char Details[] = "Details###NA.Actor.Details";
inline constexpr char Preview[] = "Preview Settings###NA.Actor.Preview";
inline constexpr char Timeline[] = "Animation Timeline###NA.Actor.Timeline";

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
    if (!reset && ImGui::FindWindowSettingsByID(ImHashStr(Timeline)))
        return true;

    ImGui::DockBuilderRemoveNodeDockedWindows(root, false);
    ImGui::DockBuilderRemoveNodeChildNodes(root);

    ImGuiID upper = 0, middleRight = 0, center = 0;
    const auto bottom = ImGui::DockBuilderSplitNode(root, ImGuiDir_Down, 0.30f, nullptr, &upper);
    const auto left = ImGui::DockBuilderSplitNode(upper, ImGuiDir_Left, 0.19f, nullptr, &middleRight);
    const auto right = ImGui::DockBuilderSplitNode(middleRight, ImGuiDir_Right, 0.27f, nullptr, &center);

    ImGui::DockBuilderDockWindow("Render##0", center);
    ImGui::DockBuilderDockWindow(Outliner, left);
    ImGui::DockBuilderDockWindow(Details, right);
    ImGui::DockBuilderDockWindow(Preview, right);
    ImGui::DockBuilderDockWindow(Timeline, bottom);
    ImGui::DockBuilderFinish(root);
    return true;
}
}
