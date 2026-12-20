#include "stdafx.h"
#include "../../Studio/Language.h"
#include "IconsFontAwesome6.h"
#include "../Editor/Utils/ContentView.h"
#include <imgui_internal.h>
#include "../xrECore/Editor/UILogForm.h"
#include <algorithm>
#include <array>
#pragma execution_character_set("utf-8")

namespace
{
    const char* SceneWindow() { return NetAnomaly::Label("\xef\x97\xbd  Scene###lzSceneTools", "\xef\x97\xbd  \xd0\xa1\xd1\x86\xd0\xb5\xd0\xbd\xd0\xb0###lzSceneTools"); }
    const char* InspectorWindow()
    {
        return NetAnomaly::Label(ICON_FA_SLIDERS "  Object properties###StudioLevelDetails", ICON_FA_SLIDERS "  \xd0\xa1\xd0\xb2\xd0\xbe\xd0\xb9\xd1\x81\xd1\x82\xd0\xb2\xd0\xb0 \xd0\xbe\xd0\xb1\xd1\x8a\xd0\xb5\xd0\xba\xd1\x82\xd0\xb0###StudioLevelDetails");
    }

    using Pane = UILeftBarForm::Pane;
    struct PaneLabel { Pane Value; const char* Title; const char* Tab; };
    auto ScenePanes()
    {
        return std::array<PaneLabel, 8>{{
        { Pane::Classes, NetAnomaly::Label("Classes", "\xd0\x9a\xd0\xbb\xd0\xb0\xd1\x81\xd1\x81\xd1\x8b"), NetAnomaly::Label("Classes###classes", "\xd0\x9a\xd0\xbb\xd0\xb0\xd1\x81\xd1\x81\xd1\x8b###classes") },
        { Pane::Actions, NetAnomaly::Label("Actions", "\xd0\x94\xd0\xb5\xd0\xb9\xd1\x81\xd1\x82\xd0\xb2\xd0\xb8\xd1\x8f"), NetAnomaly::Label("Actions###actions", "\xd0\x94\xd0\xb5\xd0\xb9\xd1\x81\xd1\x82\xd0\xb2\xd0\xb8\xd1\x8f###actions") },
        { Pane::Items, NetAnomaly::Label("Class assets", "\xd0\xa1\xd0\xbf\xd0\xb8\xd1\x81\xd0\xbe\xd0\xba \xd0\xb0\xd1\x81\xd1\x81\xd0\xb5\xd1\x82\xd0\xbe\xd0\xb2 \xd0\xba\xd0\xbb\xd0\xb0\xd1\x81\xd1\x81\xd0\xb0"), NetAnomaly::Label("List###items", "\xd0\xa1\xd0\xbf\xd0\xb8\xd1\x81\xd0\xbe\xd0\xba###items") },
        { Pane::Snap, NetAnomaly::Label("Snap", "\xd0\x9f\xd1\x80\xd0\xb8\xd0\xb2\xd1\x8f\xd0\xb7\xd0\xba\xd0\xb0"), NetAnomaly::Label("Snap###snap", "\xd0\x9f\xd1\x80\xd0\xb8\xd0\xb2\xd1\x8f\xd0\xb7\xd0\xba\xd0\xb0###snap") },
        { Pane::Properties, NetAnomaly::Label("Object properties", "\xd0\xa1\xd0\xb2\xd0\xbe\xd0\xb9\xd1\x81\xd1\x82\xd0\xb2\xd0\xb0 \xd0\xbe\xd0\xb1\xd1\x8a\xd0\xb5\xd0\xba\xd1\x82\xd0\xb0"), NetAnomaly::Label("Details###prop", "\xd0\xa1\xd0\xb2\xd0\xbe\xd0\xb9\xd1\x81\xd1\x82\xd0\xb2\xd0\xb0###prop") },
        { Pane::World, NetAnomaly::Label("World properties", "\xd0\xa1\xd0\xb2\xd0\xbe\xd0\xb9\xd1\x81\xd1\x82\xd0\xb2\xd0\xb0 \xd0\xbc\xd0\xb8\xd1\x80\xd0\xb0"), NetAnomaly::Label("World###world", "\xd0\x9c\xd0\xb8\xd1\x80###world") },
        { Pane::Placed, NetAnomaly::Label("Placed objects", "\xd0\x9e\xd0\xb1\xd1\x8a\xd0\xb5\xd0\xba\xd1\x82\xd1\x8b \xd0\xbd\xd0\xb0 \xd0\xba\xd0\xb0\xd1\x80\xd1\x82\xd0\xb5"), NetAnomaly::Label("Placed###placed", "\xd0\x9d\xd0\xb0 \xd0\xba\xd0\xb0\xd1\x80\xd1\x82\xd0\xb5###placed") },
        { Pane::Log, NetAnomaly::Label("Log", "\xd0\x96\xd1\x83\xd1\x80\xd0\xbd\xd0\xb0\xd0\xbb"), NetAnomaly::Label("Log###log", "\xd0\x96\xd1\x83\xd1\x80\xd0\xbd\xd0\xb0\xd0\xbb###log") },
    }};
    }


    Pane FirstEnabled(int mask)
    {
        for (const PaneLabel& entry : ScenePanes())
            if (mask & UILeftBarForm::PaneBit(entry.Value))
                return entry.Value;
        return Pane::None;
    }

    bool PrepareSceneDock(bool& initialized, bool& separateInspector)
    {
        if (initialized)
            return true;
        // The Project workspace creates the bottom split first. Only split
        // the central view above it, including when migrating an old layout.
        // Leave deliberately moved/docked versions of the new pane alone.
        if (ImGui::FindWindowSettingsByID(ImHashStr(SceneWindow())))
        {
            separateInspector = ImGui::FindWindowSettingsByID(ImHashStr(InspectorWindow())) != nullptr;
            initialized = true;
            return true;
        }

        ImGuiWindow* host = ImGui::FindWindowByName("MyDockspace");
        if (!host || !ImGui::FindWindowSettingsByID(ImHashStr("###lzBottomWorkspace")))
            return false;

        const ImGuiID root = host->GetID("MyDockspace");
        ImGuiDockNode* center = ImGui::DockBuilderGetCentralNode(root);
        if (!center || !center->IsLeafNode() || center->Size.x < 1.f)
            return false;

        ImGuiID tools = 0;
        const float width = GUIManager->ScaleByDpi(265.f);
        if (center->Size.x >= GUIManager->ScaleByDpi(1000.f))
        {
            const float Available = center->Size.x;
            const float Side = std::clamp(width / Available, .165f, .225f);
            ImGuiID Inspector = 0;
            ImGuiID Remaining = 0;
            ImGui::DockBuilderSplitNode(center->ID, ImGuiDir_Left, Side, &Inspector, &Remaining);
            ImGui::DockBuilderSplitNode(Remaining, ImGuiDir_Right, Side / (1.f - Side), &tools, nullptr);
            ImGui::DockBuilderDockWindow(InspectorWindow(), Inspector);
            separateInspector = true;
            static_cast<CLevelPreferences*>(EPrefs)->SceneSidebarMask |= UILeftBarForm::PaneBit(Pane::Properties);
        }
        else if (center->Size.x >= GUIManager->ScaleByDpi(525.f))
        {
            const float ratio = std::clamp(width / center->Size.x, .17f, .37f);
            ImGui::DockBuilderSplitNode(center->ID, ImGuiDir_Left, ratio, &tools, nullptr);
        }
        else
        {
            // On a very narrow display use a dock tab, not a floating window
            // over the scene. The bottom project panel is still separate.
            tools = center->ID;
        }
        if (!tools)
            return false;

        ImGui::DockBuilderDockWindow(SceneWindow(), tools);
        ImGui::DockBuilderFinish(root);
        // The inspector is submitted first in the two-sided layout. Its dock
        // assignment must not be overridden by the scene window's dock ID.
        if (!separateInspector)
        {
            ImGui::SetNextWindowDockID(tools, ImGuiCond_Always);
        }

        // A missing new pane also identifies pre-sidebar user profiles.
        // Console preferences can opt in again after this one-time migration.
        psDeviceFlags.set(rsStatistic, false);
        initialized = true;
        Msg("* [Workspace] scene tools grouped; tools dock 0x%08X, statistics off on first use", tools);
        return true;
    }

    struct ToolRow
    {
        ObjClassID Class;
        const char* Label;
    };

    void DrawClass(const ToolRow& row)
    {
        auto* tool = Scene->GetTool(row.Class);
        if (!tool)
            return;

        ImGui::PushID(static_cast<int>(row.Class));
        ImGui::BeginDisabled(!tool->IsEnabled());

        const bool visible = tool->IsVisible();
        if (ImGui::SmallButton(visible ? ICON_FA_EYE : ICON_FA_EYE_SLASH))
        {
            tool->m_EditFlags.set(ESceneToolBase::flVisible, !visible);
            UI->RedrawScene();
        }
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("%s", visible ? NetAnomaly::Label("Hide this class", "\xd0\xa1\xd0\xba\xd1\x80\xd1\x8b\xd1\x82\xd1\x8c \xd0\xbe\xd0\xb1\xd1\x8a\xd0\xb5\xd0\xba\xd1\x82\xd1\x8b \xd1\x8d\xd1\x82\xd0\xbe\xd0\xb3\xd0\xbe \xd0\xba\xd0\xbb\xd0\xb0\xd1\x81\xd1\x81\xd0\xb0") : NetAnomaly::Label("Show this class", "\xd0\x9f\xd0\xbe\xd0\xba\xd0\xb0\xd0\xb7\xd0\xb0\xd1\x82\xd1\x8c \xd0\xbe\xd0\xb1\xd1\x8a\xd0\xb5\xd0\xba\xd1\x82\xd1\x8b \xd1\x8d\xd1\x82\xd0\xbe\xd0\xb3\xd0\xbe \xd0\xba\xd0\xbb\xd0\xb0\xd1\x81\xd1\x81\xd0\xb0"));

        ImGui::SameLine();
        const bool active = LTools->GetTarget() == row.Class;
        const char* Icon = ICON_FA_CIRCLE;
        switch (row.Class)
        {
        case OBJCLASS_SCENEOBJECT: Icon = ICON_FA_CUBE; break;
        case OBJCLASS_TERRAIN: Icon = ICON_FA_MOUNTAIN; break;
        case OBJCLASS_DO: Icon = ICON_FA_SEEDLING; break;
        case OBJCLASS_LIGHT: Icon = ICON_FA_LIGHTBULB; break;
        case OBJCLASS_SPAWNPOINT: Icon = ICON_FA_LOCATION_DOT; break;
        case OBJCLASS_WAY: Icon = ICON_FA_ROUTE; break;
        case OBJCLASS_GROUP: Icon = ICON_FA_LAYER_GROUP; break;
        case OBJCLASS_SOUND_SRC:
        case OBJCLASS_SOUND_ENV: Icon = ICON_FA_VOLUME_HIGH; break;
        case OBJCLASS_PS: Icon = ICON_FA_FIRE; break;
        default: break;
        }
        ImGui::TextColored(ImGui::GetStyleColorVec4(active ? ImGuiCol_SliderGrab : ImGuiCol_TextDisabled), "%s", Icon);
        ImGui::SameLine();
        if (active)
        {
            ImGui::PushStyleColor(ImGuiCol_Header, IM_COL32(248, 195, 109, 255));
            ImGui::PushStyleColor(ImGuiCol_HeaderHovered, IM_COL32(255, 214, 143, 255));
            ImGui::PushStyleColor(ImGuiCol_HeaderActive, IM_COL32(229, 171, 82, 255));
            ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(26, 25, 22, 255));
        }
        if (ImGui::Selectable(row.Label, active, 0, {0, ImGui::GetTextLineHeight() + 3.f}))
            ExecCommand(COMMAND_CHANGE_TARGET, active ? OBJCLASS_DUMMY : row.Class);
        if (active)
        {
            ImGui::PopStyleColor(4);
        }

        ImGui::EndDisabled();
        ImGui::PopID();
    }

    void DrawClasses()
    {
        const ToolRow main[] = {
            { OBJCLASS_SCENEOBJECT, NetAnomaly::Label("Objects", "\xd0\x9e\xd0\xb1\xd1\x8a\xd0\xb5\xd0\xba\xd1\x82\xd1\x8b") },
            { OBJCLASS_TERRAIN, NetAnomaly::Label("Terrain", "\xd0\xa2\xd0\xb5\xd1\x80\xd1\x80\xd0\xb5\xd0\xb9\xd0\xbd") },
            { OBJCLASS_DO, NetAnomaly::Label("Grass and details", "\xd0\xa2\xd1\x80\xd0\xb0\xd0\xb2\xd0\xb0 \xd0\xb8 \xd0\xb4\xd0\xb5\xd1\x82\xd0\xb0\xd0\xbb\xd0\xb8") },
            { OBJCLASS_LIGHT, NetAnomaly::Label("Lights", "\xd0\xa1\xd0\xb2\xd0\xb5\xd1\x82") },
            { OBJCLASS_SPAWNPOINT, NetAnomaly::Label("Spawns", "\xd0\xa1\xd0\xbf\xd0\xb0\xd0\xb2\xd0\xbd\xd1\x8b") },
            { OBJCLASS_WAY, NetAnomaly::Label("Paths", "\xd0\x9c\xd0\xb0\xd1\x80\xd1\x88\xd1\x80\xd1\x83\xd1\x82\xd1\x8b") },
            { OBJCLASS_GROUP, NetAnomaly::Label("Groups", "\xd0\x93\xd1\x80\xd1\x83\xd0\xbf\xd0\xbf\xd1\x8b") },
        };
        ImGui::SetNextItemOpen(true, ImGuiCond_Once);
        if (ImGui::CollapsingHeader(NetAnomaly::Label("Edit mode", "\xd0\xa0\xd0\xb5\xd0\xb6\xd0\xb8\xd0\xbc \xd1\x80\xd0\xb5\xd0\xb4\xd0\xb0\xd0\xba\xd1\x82\xd0\xb8\xd1\x80\xd0\xbe\xd0\xb2\xd0\xb0\xd0\xbd\xd0\xb8\xd1\x8f")))
        {
            for (const auto& row : main)
            {
                DrawClass(row);
            }
        }

        if (ImGui::CollapsingHeader(NetAnomaly::Label("Sound and effects", "\xd0\x97\xd0\xb2\xd1\x83\xd0\xba \xd0\xb8 \xd1\x8d\xd1\x84\xd1\x84\xd0\xb5\xd0\xba\xd1\x82\xd1\x8b")))
        {
            const ToolRow rows[] = {
                { OBJCLASS_SOUND_SRC, NetAnomaly::Label("Sound sources", "\xd0\x98\xd1\x81\xd1\x82\xd0\xbe\xd1\x87\xd0\xbd\xd0\xb8\xd0\xba\xd0\xb8 \xd0\xb7\xd0\xb2\xd1\x83\xd0\xba\xd0\xb0") },
                { OBJCLASS_SOUND_ENV, NetAnomaly::Label("Sound environment", "\xd0\x97\xd0\xb2\xd1\x83\xd0\xba\xd0\xbe\xd0\xb2\xd0\xbe\xd0\xb5 \xd0\xbe\xd0\xba\xd1\x80\xd1\x83\xd0\xb6\xd0\xb5\xd0\xbd\xd0\xb8\xd0\xb5") },
                { OBJCLASS_PS, NetAnomaly::Label("Particles", "\xd0\xa7\xd0\xb0\xd1\x81\xd1\x82\xd0\xb8\xd1\x86\xd1\x8b") },
                { OBJCLASS_GLOW, NetAnomaly::Label("Glows", "\xd0\xa1\xd0\xb2\xd0\xb5\xd1\x87\xd0\xb5\xd0\xbd\xd0\xb8\xd0\xb5") },
                { OBJCLASS_FOG_VOL, NetAnomaly::Label("Fog", "\xd0\xa2\xd1\x83\xd0\xbc\xd0\xb0\xd0\xbd") },
                { OBJCLASS_PUDDLES, NetAnomaly::Label("Puddles", "\xd0\x9b\xd1\x83\xd0\xb6\xd0\xb8") },
            };
            for (const auto& row : rows)
                DrawClass(row);
        }
        if (ImGui::CollapsingHeader(NetAnomaly::Label("Build and navigation", "\xd0\xa1\xd0\xb1\xd0\xbe\xd1\x80\xd0\xba\xd0\xb0 \xd0\xb8 \xd0\xbd\xd0\xb0\xd0\xb2\xd0\xb8\xd0\xb3\xd0\xb0\xd1\x86\xd0\xb8\xd1\x8f")))
        {
            const ToolRow rows[] = {
                { OBJCLASS_SHAPE, NetAnomaly::Label("Shapes", "\xd0\xa4\xd0\xbe\xd1\x80\xd0\xbc\xd1\x8b") },
                { OBJCLASS_AIMAP, NetAnomaly::Label("AI navigation", "\xd0\x9d\xd0\xb0\xd0\xb2\xd0\xb8\xd0\xb3\xd0\xb0\xd1\x86\xd0\xb8\xd1\x8f \xd0\x98\xd0\x98") },
                { OBJCLASS_SECTOR, NetAnomaly::Label("Sectors", "\xd0\xa1\xd0\xb5\xd0\xba\xd1\x82\xd0\xbe\xd1\x80\xd1\x8b") },
                { OBJCLASS_PORTAL, NetAnomaly::Label("Portals", "\xd0\x9f\xd0\xbe\xd1\x80\xd1\x82\xd0\xb0\xd0\xbb\xd1\x8b") },
                { OBJCLASS_WM, NetAnomaly::Label("Decals", "\xd0\x94\xd0\xb5\xd0\xba\xd0\xb0\xd0\xbb\xd0\xb8") },
            };
            for (const auto& row : rows)
                DrawClass(row);
        }
    }

    void DrawSnap(bool& useList, bool& snapEdit, int& selection)
    {
        if (ImGui::Checkbox(NetAnomaly::Label("Snap to list", "\xd0\x9f\xd1\x80\xd0\xb8\xd0\xb2\xd1\x8f\xd0\xb7\xd1\x8b\xd0\xb2\xd0\xb0\xd1\x82\xd1\x8c\xd1\x81\xd1\x8f \xd0\xba \xd1\x81\xd0\xbf\xd0\xb8\xd1\x81\xd0\xba\xd1\x83"), &useList))
            static_cast<CLevelPreferences*>(EPrefs)->OpenSnapList = useList;
        ImGui::Checkbox(NetAnomaly::Label("Click to add or remove", "\xd0\x9c\xd0\xb5\xd0\xbd\xd1\x8f\xd1\x82\xd1\x8c \xd1\x81\xd0\xbf\xd0\xb8\xd1\x81\xd0\xbe\xd0\xba \xd0\xba\xd0\xbb\xd0\xb8\xd0\xba\xd0\xbe\xd0\xbc (+/\xe2\x88\x92)"), &snapEdit);

        if (ImGui::BeginCombo("##snapCommands", NetAnomaly::Label("List actions", "\xd0\x94\xd0\xb5\xd0\xb9\xd1\x81\xd1\x82\xd0\xb2\xd0\xb8\xd1\x8f \xd1\x81\xd0\xbe \xd1\x81\xd0\xbf\xd0\xb8\xd1\x81\xd0\xba\xd0\xbe\xd0\xbc")))
        {
            if (ImGui::Selectable(NetAnomaly::Label("Create from selection", "\xd0\xa1\xd0\xbe\xd0\xb7\xd0\xb4\xd0\xb0\xd1\x82\xd1\x8c \xd0\xb8\xd0\xb7 \xd0\xb2\xd1\x8b\xd0\xb4\xd0\xb5\xd0\xbb\xd0\xb5\xd0\xbd\xd0\xbd\xd0\xbe\xd0\xb3\xd0\xbe")))
                ExecCommand(COMMAND_SET_SNAP_OBJECTS);
            if (ImGui::Selectable(NetAnomaly::Label("Select listed objects", "\xd0\x92\xd1\x8b\xd0\xb4\xd0\xb5\xd0\xbb\xd0\xb8\xd1\x82\xd1\x8c \xd0\xbe\xd0\xb1\xd1\x8a\xd0\xb5\xd0\xba\xd1\x82\xd1\x8b \xd0\xb8\xd0\xb7 \xd1\x81\xd0\xbf\xd0\xb8\xd1\x81\xd0\xba\xd0\xb0")))
                ExecCommand(COMMAND_SELECT_SNAP_OBJECTS);
            ImGui::Separator();
            if (ImGui::Selectable(NetAnomaly::Label("Add selected", "\xd0\x94\xd0\xbe\xd0\xb1\xd0\xb0\xd0\xb2\xd0\xb8\xd1\x82\xd1\x8c \xd0\xb2\xd1\x8b\xd0\xb4\xd0\xb5\xd0\xbb\xd0\xb5\xd0\xbd\xd0\xbd\xd0\xbe\xd0\xb5")))
                ExecCommand(COMMAND_ADD_SEL_SNAP_OBJECTS);
            if (ImGui::Selectable(NetAnomaly::Label("Remove selected", "\xd0\xa3\xd0\xb1\xd1\x80\xd0\xb0\xd1\x82\xd1\x8c \xd0\xb2\xd1\x8b\xd0\xb4\xd0\xb5\xd0\xbb\xd0\xb5\xd0\xbd\xd0\xbd\xd0\xbe\xd0\xb5")))
                ExecCommand(COMMAND_DEL_SEL_SNAP_OBJECTS);
            ImGui::EndCombo();
        }
        if (ImGui::Button(NetAnomaly::Label("Clear list", "\xd0\x9e\xd1\x87\xd0\xb8\xd1\x81\xd1\x82\xd0\xb8\xd1\x82\xd1\x8c \xd1\x81\xd0\xbf\xd0\xb8\xd1\x81\xd0\xbe\xd0\xba")))
        {
            if (ELog.DlgMsg(mtConfirmation, mbYes | mbNo, "Are you sure to clear snap objects?") == mrYes)
                ExecCommand(COMMAND_CLEAR_SNAP_OBJECTS);
        }

        ImGui::Separator();
        ObjectList* list = Scene->GetSnapList(true);
        if (!list || list->empty())
        {
            ImGui::TextWrapped(NetAnomaly::Label("Select objects and add them using List actions.", "\xd0\xa1\xd0\xbf\xd0\xb8\xd1\x81\xd0\xbe\xd0\xba \xd0\xbf\xd1\x83\xd1\x81\xd1\x82. \xd0\x92\xd1\x8b\xd0\xb4\xd0\xb5\xd0\xbb\xd0\xb8 \xd0\xbe\xd0\xb1\xd1\x8a\xd0\xb5\xd0\xba\xd1\x82\xd1\x8b \xd0\xb8 \xd0\xb4\xd0\xbe\xd0\xb1\xd0\xb0\xd0\xb2\xd1\x8c \xd0\xb8\xd1\x85 \xd1\x87\xd0\xb5\xd1\x80\xd0\xb5\xd0\xb7 \xc2\xab\xd0\x94\xd0\xb5\xd0\xb9\xd1\x81\xd1\x82\xd0\xb2\xd0\xb8\xd1\x8f \xd1\x81\xd0\xbe \xd1\x81\xd0\xbf\xd0\xb8\xd1\x81\xd0\xba\xd0\xbe\xd0\xbc\xc2\xbb."));
            selection = 0;
            return;
        }

        const int count = static_cast<int>(list->size());
        selection = std::clamp(selection, 0, count - 1);
        const int rows = std::max(2, static_cast<int>(ImGui::GetContentRegionAvail().y / ImGui::GetTextLineHeightWithSpacing()));
        ImGui::SetNextItemWidth(-1);
        ImGui::ListBox("##snapListContents", &selection,
            [](void* data, int index, const char** label) -> bool
            {
                auto i = static_cast<ObjectList*>(data)->begin();
                std::advance(i, index);
                *label = (*i)->GetName();
                return true;
            }, list, count, rows);
    }
}

UILeftBarForm::UILeftBarForm()
{
    auto* prefs = static_cast<CLevelPreferences*>(EPrefs);
    bDrawSnapListObjects = prefs->OpenSnapList;
    m_SnapListMode = false;
    m_SnapItem_Current = 0;
    if (prefs->SceneSidebarActive >= 0 && prefs->SceneSidebarActive < static_cast<int>(Pane::None))
        m_Request = static_cast<Pane>(prefs->SceneSidebarActive);
    if (!HasPane(m_Request))
        m_Request = FirstEnabled(prefs->SceneSidebarMask);
}

UILeftBarForm::~UILeftBarForm()
{
}

bool UILeftBarForm::HasPane(Pane pane) const
{
    const auto* prefs = static_cast<CLevelPreferences*>(EPrefs);
    return prefs && (prefs->SceneSidebarMask & PaneBit(pane)) != 0;
}

void UILeftBarForm::SetPane(Pane pane, bool shown)
{
    const int bit = PaneBit(pane);
    if (!bit)
        return;

    auto* prefs = static_cast<CLevelPreferences*>(EPrefs);
    if (shown)
    {
        prefs->SceneSidebarMask |= bit;
        prefs->SceneSidebarActive = static_cast<int>(pane);
        m_Request = pane;
        m_FocusRequest = true;
    }
    else
    {
        prefs->SceneSidebarMask &= ~bit;
        if (prefs->SceneSidebarActive == static_cast<int>(pane) || m_Request == pane)
        {
            m_Request = FirstEnabled(prefs->SceneSidebarMask);
            prefs->SceneSidebarActive = m_Request == Pane::None ? -1 : static_cast<int>(m_Request);
        }
    }

    // Only the sidebar UI state changes; snap rules and scene data are untouched.
    Msg("* [Workspace] sidebar panels=0x%02X changed=%d shown=%d", prefs->SceneSidebarMask, static_cast<int>(pane), int(shown));
}

void UILeftBarForm::Draw()
{
    if (!PrepareSceneDock(m_DockInitialized, m_SeparateInspector))
        return;

    if (m_SeparateInspector && HasPane(Pane::Properties))
    {
        if (m_Request == Pane::Properties)
        {
            ImGui::SetNextWindowFocus();
            m_FocusRequest = false;
            m_Request = Pane::None;
        }
        bool Visible = true;
        if (ImGui::Begin(InspectorWindow(), &Visible, ImGuiWindowFlags_NoCollapse))
        {
            auto* Properties = LTools->GetProperties();
            if (MainForm->GetPropertiesForm()->PropUpdateIsCompleted && Properties)
            {
                if (Properties->Empty())
                {
                    ImGui::TextDisabled("%s", NetAnomaly::Label("No selection", "\xd0\x9d\xd0\xb5\xd1\x82 \xd0\xb2\xd1\x8b\xd0\xb4\xd0\xb5\xd0\xbb\xd0\xb5\xd0\xbd\xd0\xb8\xd1\x8f"));
                    ImGui::Separator();
                    ImGui::TextWrapped("%s", NetAnomaly::Label("Select an object in the viewport to see its properties.", "\xd0\x92\xd1\x8b\xd0\xb1\xd0\xb5\xd1\x80\xd0\xb8\xd1\x82\xd0\xb5 \xd0\xbe\xd0\xb1\xd1\x8a\xd0\xb5\xd0\xba\xd1\x82 \xd0\xb2 \xd1\x81\xd1\x86\xd0\xb5\xd0\xbd\xd0\xb5, \xd1\x87\xd1\x82\xd0\xbe\xd0\xb1\xd1\x8b \xd1\x83\xd0\xb2\xd0\xb8\xd0\xb4\xd0\xb5\xd1\x82\xd1\x8c \xd0\xb5\xd0\xb3\xd0\xbe \xd1\x81\xd0\xb2\xd0\xbe\xd0\xb9\xd1\x81\xd1\x82\xd0\xb2\xd0\xb0."));
                }
                Properties->Draw();
            }
            else
            {
                ImGui::TextDisabled("%s", NetAnomaly::Label("Updating properties\xe2\x80\xa6", "\xd0\x9e\xd0\xb1\xd0\xbd\xd0\xbe\xd0\xb2\xd0\xbb\xd0\xb5\xd0\xbd\xd0\xb8\xd0\xb5 \xd1\x81\xd0\xb2\xd0\xbe\xd0\xb9\xd1\x81\xd1\x82\xd0\xb2\xe2\x80\xa6"));
            }
        }
        ImGui::End();
        if (!Visible)
        {
            SetPane(Pane::Properties, false);
        }
    }

    if (m_FocusRequest)
    {
        ImGui::SetNextWindowFocus();
        m_FocusRequest = false;
    }

    auto* prefs = static_cast<CLevelPreferences*>(EPrefs);
    Pane dismiss = Pane::None;
    ImGui::SetNextWindowSize(ImVec2(GUIManager->ScaleByDpi(265.f), GUIManager->ScaleByDpi(400.f)), ImGuiCond_FirstUseEver);
    if (ImGui::Begin(SceneWindow(), nullptr, ImGuiWindowFlags_NoCollapse))
    {
        if (ImGui::Button(NetAnomaly::Label("+  Panel###addScenePane", "+  \xd0\x9f\xd0\xb0\xd0\xbd\xd0\xb5\xd0\xbb\xd1\x8c###addScenePane")))
            ImGui::OpenPopup("##addScenePanePicker");
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("%s", NetAnomaly::Label("Add scene panel", "\xd0\x94\xd0\xbe\xd0\xb1\xd0\xb0\xd0\xb2\xd0\xb8\xd1\x82\xd1\x8c \xd0\xbf\xd0\xb0\xd0\xbd\xd0\xb5\xd0\xbb\xd1\x8c \xd0\xb2 \xc2\xab\xd0\xa1\xd1\x86\xd0\xb5\xd0\xbd\xd1\x83\xc2\xbb"));

        if (ImGui::BeginPopup("##addScenePanePicker"))
        {
            bool available = false;
            for (const PaneLabel& entry : ScenePanes())
            {
                if (HasPane(entry.Value))
                    continue;
                available = true;
                if (ImGui::MenuItem(entry.Title))
                    SetPane(entry.Value, true);
            }
            if (!available)
                ImGui::TextDisabled(NetAnomaly::Label("All panels added", "\xd0\x92\xd1\x81\xd0\xb5 \xd0\xbf\xd0\xb0\xd0\xbd\xd0\xb5\xd0\xbb\xd0\xb8 \xd1\x83\xd0\xb6\xd0\xb5 \xd0\xb4\xd0\xbe\xd0\xb1\xd0\xb0\xd0\xb2\xd0\xbb\xd0\xb5\xd0\xbd\xd1\x8b"));
            ImGui::EndPopup();
        }

        if ((prefs->SceneSidebarMask & ~(m_SeparateInspector ? PaneBit(Pane::Properties) : 0)) == 0)
            ImGui::TextWrapped(NetAnomaly::Label("Click + to add a panel.", "\xd0\x97\xd0\xb4\xd0\xb5\xd1\x81\xd1\x8c \xd0\xbf\xd0\xbe\xd0\xba\xd0\xb0 \xd0\xbf\xd1\x83\xd1\x81\xd1\x82\xd0\xbe. \xd0\x9d\xd0\xb0\xd0\xb6\xd0\xbc\xd0\xb8 \xc2\xab+\xc2\xbb, \xd1\x87\xd1\x82\xd0\xbe\xd0\xb1\xd1\x8b \xd0\xb4\xd0\xbe\xd0\xb1\xd0\xb0\xd0\xb2\xd0\xb8\xd1\x82\xd1\x8c \xd0\xbd\xd1\x83\xd0\xb6\xd0\xbd\xd1\x83\xd1\x8e \xd0\xbf\xd0\xb0\xd0\xbd\xd0\xb5\xd0\xbb\xd1\x8c."));
        else if (ImGui::BeginTabBar("##sceneToolsTabs", ImGuiTabBarFlags_FittingPolicyScroll | ImGuiTabBarFlags_TabListPopupButton))
        {
            for (const PaneLabel& entry : ScenePanes())
            {
                if (!HasPane(entry.Value) || (m_SeparateInspector && entry.Value == Pane::Properties))
                    continue;

                const auto flags = m_Request == entry.Value ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None;
                if (!ImGui::BeginTabItem(entry.Tab, nullptr, flags))
                    continue;
                prefs->SceneSidebarActive = static_cast<int>(entry.Value);
                if (m_Request == entry.Value)
                    m_Request = Pane::None;

                ImGui::PushID(static_cast<int>(entry.Value));
                if (ImGui::SmallButton("-##removeScenePane"))
                    dismiss = entry.Value;
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("%s", NetAnomaly::Label("Hide panel. Click + to restore it.", "\xd0\xa1\xd0\xba\xd1\x80\xd1\x8b\xd1\x82\xd1\x8c \xd0\xbf\xd0\xb0\xd0\xbd\xd0\xb5\xd0\xbb\xd1\x8c. \xd0\x92\xd0\xb5\xd1\x80\xd0\xbd\xd1\x83\xd1\x82\xd1\x8c \xd0\xbc\xd0\xbe\xd0\xb6\xd0\xbd\xd0\xbe \xd1\x87\xd0\xb5\xd1\x80\xd0\xb5\xd0\xb7 \xc2\xab+\xc2\xbb."));
                ImGui::SameLine();
                ImGui::TextUnformatted(entry.Title);
                ImGui::Separator();

                // Do not run pane widgets on the frame where it was hidden.
                // Apply the removal after closing the active tab and its bar.
                if (dismiss != entry.Value)
                {
                    switch (entry.Value)
                    {
                    case Pane::Classes:
                        if (ImGui::BeginChild("##sceneClasses"))
                            DrawClasses();
                        ImGui::EndChild();
                        break;
                    case Pane::Actions:
                    {
                        ImVec2 padding = ImGui::GetStyle().WindowPadding;
                        ImVec2 spacing = ImGui::GetStyle().ItemSpacing;
                        DrawObjectTool(padding, XRay::ImGui::GetEditorSize(XRay::ImGui::EEditorSizes::PanelPadding), spacing);
                        break;
                    }
                    case Pane::Items:
                    {
                        auto* tool = LTools->GetToolForm();
                        if (auto* object = smart_cast<UIObjectTool*>(tool))
                            object->DrawObjectsList();
                        else if (auto* spawn = smart_cast<UISpawnTool*>(tool))
                            spawn->DrawObjectsList();
                        else if (auto* particles = smart_cast<UIParticlesTool*>(tool))
                            particles->DrawObjectsList();
                        else
                            ImGui::TextWrapped(NetAnomaly::Label("Choose Objects, Spawns or Particles to see assets.", "\xd0\xa3 \xd1\x8d\xd1\x82\xd0\xbe\xd0\xb3\xd0\xbe \xd0\xba\xd0\xbb\xd0\xb0\xd1\x81\xd1\x81\xd0\xb0 \xd0\xbd\xd0\xb5\xd1\x82 \xd1\x81\xd0\xbf\xd0\xb8\xd1\x81\xd0\xba\xd0\xb0 \xd0\xb0\xd1\x81\xd1\x81\xd0\xb5\xd1\x82\xd0\xbe\xd0\xb2. \xd0\x92\xd1\x8b\xd0\xb1\xd0\xb5\xd1\x80\xd0\xb8 \xc2\xab\xd0\x9e\xd0\xb1\xd1\x8a\xd0\xb5\xd0\xba\xd1\x82\xd1\x8b\xc2\xbb, \xc2\xab\xd0\xa1\xd0\xbf\xd0\xb0\xd0\xb2\xd0\xbd\xd1\x8b\xc2\xbb \xd0\xb8\xd0\xbb\xd0\xb8 \xc2\xab\xd0\xa7\xd0\xb0\xd1\x81\xd1\x82\xd0\xb8\xd1\x86\xd1\x8b\xc2\xbb."));
                        break;
                    }
                    case Pane::Snap:
                        if (ImGui::BeginChild("##sceneSnap"))
                            DrawSnap(bDrawSnapListObjects, m_SnapListMode, m_SnapItem_Current);
                        ImGui::EndChild();
                        break;
                    case Pane::Properties:
                        if (ImGui::BeginChild("##sceneObjectProperties"))
                        {
                            if (MainForm->GetPropertiesForm()->PropUpdateIsCompleted && LTools->GetProperties())
                                LTools->GetProperties()->Draw();
                            else
                                ImGui::TextDisabled(NetAnomaly::Label("Updating properties\xe2\x80\xa6", "\xd0\x9e\xd0\xb1\xd0\xbd\xd0\xbe\xd0\xb2\xd0\xbb\xd1\x8f\xd1\x8e \xd1\x81\xd0\xb2\xd0\xbe\xd0\xb9\xd1\x81\xd1\x82\xd0\xb2\xd0\xb0\xe2\x80\xa6"));
                        }
                        ImGui::EndChild();
                        break;
                    case Pane::World:
                        if (ImGui::BeginChild("##sceneWorldProperties") && LTools->GetWorldProperties())
                            LTools->GetWorldProperties()->Draw();
                        ImGui::EndChild();
                        break;
                    case Pane::Placed:
                        if (Scene && Scene->valid() && !Scene->locked())
                            UIObjectList::DrawEmbedded();
                        else
                            ImGui::TextDisabled(NetAnomaly::Label("Open a level to see its objects.", "\xd0\x9e\xd1\x82\xd0\xba\xd1\x80\xd0\xbe\xd0\xb9 \xd0\xbb\xd0\xbe\xd0\xba\xd0\xb0\xd1\x86\xd0\xb8\xd1\x8e, \xd1\x87\xd1\x82\xd0\xbe\xd0\xb1\xd1\x8b \xd1\x83\xd0\xb2\xd0\xb8\xd0\xb4\xd0\xb5\xd1\x82\xd1\x8c \xd0\xbe\xd0\xb1\xd1\x8a\xd0\xb5\xd0\xba\xd1\x82\xd1\x8b."));
                        break;
                    case Pane::Log:
                        UILogForm::DrawEmbedded();
                        break;
                    case Pane::None:
                        break;
                    }
                }
                ImGui::PopID();
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
    }
    ImGui::End();
    if (dismiss != Pane::None)
        SetPane(dismiss, false);
}

void UILeftBarForm::DrawObjectTool(ImVec2& windowPadding, float panelPadding, ImVec2& itemSpacing)
{
    if (GContentView && ImGui::Button(NetAnomaly::Label("Spawns in Logic", "\xd0\xa1\xd0\xbf\xd0\xb0\xd0\xb2\xd0\xbd\xd1\x8b \xd0\xb2 \xd0\xbf\xd0\xb0\xd0\xbd\xd0\xb5\xd0\xbb\xd0\xb8 \xc2\xab\xd0\x9b\xd0\xbe\xd0\xb3\xd0\xb8\xd0\xba\xd0\xb0\xc2\xbb"), ImVec2(-1, 0)))
        GContentView->OpenLogicWorkspace();

    auto* tool = LTools->GetToolForm();
    if (!tool)
    {
        ImGui::TextWrapped(NetAnomaly::Label("Select a class to show tools.", "\xd0\x92\xd1\x8b\xd0\xb1\xd0\xb5\xd1\x80\xd0\xb8 \xd0\xba\xd0\xbb\xd0\xb0\xd1\x81\xd1\x81, \xd1\x87\xd1\x82\xd0\xbe\xd0\xb1\xd1\x8b \xd0\xbe\xd1\x82\xd0\xba\xd1\x80\xd1\x8b\xd1\x82\xd1\x8c \xd0\xb5\xd0\xb3\xd0\xbe \xd0\xb8\xd0\xbd\xd1\x81\xd1\x82\xd1\x80\xd1\x83\xd0\xbc\xd0\xb5\xd0\xbd\xd1\x82\xd1\x8b."));
        return;
    }

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, windowPadding + ImVec2(panelPadding, panelPadding));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(itemSpacing.y, itemSpacing.y));
    if (ImGui::BeginChild("##sceneToolActions", ImVec2(0, 0), ImGuiChildFlags_AlwaysUseWindowPadding))
        tool->Draw();
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
}
