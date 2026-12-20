#include "stdafx.h"
#include "../Studio/Language.h"
#include "UITopBarForm.h"
#include "IconsFontAwesome6.h"

UITopBarForm::UITopBarForm()
{
    m_Simulate  = false;
}

UITopBarForm::~UITopBarForm() {}

void UITopBarForm::Draw()
{
	ImGuiViewport* viewport = ImGui::GetMainViewport();
    const float ButtonSize = XRay::ImGui::GetEditorSize(XRay::ImGui::EEditorSizes::ButtonSize);
    const float ToolbarPadding = XRay::ImGui::GetEditorSize(XRay::ImGui::EEditorSizes::ToolbarPadding);
    ImGui::SetNextWindowPos(ImVec2(viewport->Pos.x, viewport->Pos.y + UI->GetMenuBarHeight()));
	ImGui::SetNextWindowSize(ImVec2(viewport->Size.x, ButtonSize + ToolbarPadding * 2));
	ImGui::SetNextWindowViewport(viewport->ID);

	ImGuiWindowFlags window_flags = 0
		| ImGuiWindowFlags_NoDocking
		| ImGuiWindowFlags_NoTitleBar
		| ImGuiWindowFlags_NoResize
		| ImGuiWindowFlags_NoMove
		| ImGuiWindowFlags_NoScrollbar
		;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(2, 2));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(ToolbarPadding, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(ToolbarPadding * 0.5f, ToolbarPadding));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.f, 0.f, 0.f, 0.f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, XRay::ImGui::GetEditorColor(XRay::ImGui::EEditorColors::PanelBorderTint).Value);

    if (ImGui::Begin("TOOLBAR", nullptr, window_flags))
    {
        const auto button = [this, ButtonSize](const char* text, const char* tooltip, void (UITopBarForm::*action)())
        {
            if (ImGui::Button(text, ImVec2(0, ButtonSize)))
                (this->*action)();
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", tooltip);
            ImGui::SameLine(0, 4.f);
        };
        button(ICON_FA_FILE "##new", NetAnomaly::Label("New asset", "\xd0\x9d\xd0\xbe\xd0\xb2\xd0\xb0\xd1\x8f\x20\xd0\xbc\xd0\xbe\xd0\xb4\xd0\xb5\xd0\xbb\xd1\x8c"), &UITopBarForm::ClickNew);
        button(NetAnomaly::Label(ICON_FA_FILE_IMPORT "  Open", ICON_FA_FILE_IMPORT "  \xd0\x9e\xd1\x82\xd0\xba\xd1\x80\xd1\x8b\xd1\x82\xd1\x8c"), NetAnomaly::Label("Open a native actor asset", "\xd0\x9e\xd1\x82\xd0\xba\xd1\x80\xd1\x8b\xd1\x82\xd1\x8c\x20\xd0\xbc\xd0\xbe\xd0\xb4\xd0\xb5\xd0\xbb\xd1\x8c"), &UITopBarForm::ClickOpen);
        button(NetAnomaly::Label(ICON_FA_FLOPPY_DISK "  Save", ICON_FA_FLOPPY_DISK "  \xd0\xa1\xd0\xbe\xd1\x85\xd1\x80\xd0\xb0\xd0\xbd\xd0\xb8\xd1\x82\xd1\x8c"), NetAnomaly::Label("Save this asset", "\xd0\xa1\xd0\xbe\xd1\x85\xd1\x80\xd0\xb0\xd0\xbd\xd0\xb8\xd1\x82\xd1\x8c\x20\xd0\xbc\xd0\xbe\xd0\xb4\xd0\xb5\xd0\xbb\xd1\x8c"), &UITopBarForm::ClickSave);
        if (ImGui::Button(ICON_FA_FILE_IMPORT "##import", ImVec2(0, ButtonSize)))
            ExecCommand(COMMAND_IMPORT);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip(NetAnomaly::Label("Import a model", "\xd0\x98\xd0\xbc\xd0\xbf\xd0\xbe\xd1\x80\xd1\x82\x20\xd0\xbc\xd0\xbe\xd0\xb4\xd0\xb5\xd0\xbb\xd0\xb8"));
        ImGui::SameLine(0, 16.f);
        button(ICON_FA_ROTATE_LEFT "##undo", NetAnomaly::Label("Undo", "\xd0\x9e\xd1\x82\xd0\xbc\xd0\xb5\xd0\xbd\xd0\xb8\xd1\x82\xd1\x8c"), &UITopBarForm::ClickUndo);
        button(ICON_FA_ROTATE_RIGHT "##redo", NetAnomaly::Label("Redo", "\xd0\x9f\xd0\xbe\xd0\xb2\xd1\x82\xd0\xbe\xd1\x80\xd0\xb8\xd1\x82\xd1\x8c"), &UITopBarForm::ClickRedo);
        button(ICON_FA_FOLDER_OPEN "##gamedata", NetAnomaly::Label("Open gamedata folder", "\xd0\x9e\xd1\x82\xd0\xba\xd1\x80\xd1\x8b\xd1\x82\xd1\x8c\x20\xd0\xbf\xd0\xb0\xd0\xbf\xd0\xba\xd1\x83\x20\x67\x61\x6d\x65\x64\x61\x74\x61"), &UITopBarForm::ClickOpenGameData);
        button(ICON_FA_GEAR "##preferences", NetAnomaly::Label("Editor preferences", "\xd0\x9d\xd0\xb0\xd1\x81\xd1\x82\xd1\x80\xd0\xbe\xd0\xb9\xd0\xba\xd0\xb8\x20\xd1\x80\xd0\xb5\xd0\xb4\xd0\xb0\xd0\xba\xd1\x82\xd0\xbe\xd1\x80\xd0\xb0"), &UITopBarForm::ClickPreferences);
        if (XRay::ImGui::ToolbarButton("ActorPhysics", NetAnomaly::Label("Simulate", "\xd0\xa1\xd0\xb8\xd0\xbc\xd1\x83\xd0\xbb\xd1\x8f\xd1\x86\xd0\xb8\xd1\x8f"), &m_Simulate, {0.f, ButtonSize}, ImDrawFlags_RoundCornersAll))
        {
            if (ATools->IsPhysics())
                ATools->PhysicsSimulate();
            else
                ATools->PhysicsStopSimulate();
        }
    }
    ImGui::End();
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(7);
}

void UITopBarForm::ClickUndo()
{
    ExecCommand(COMMAND_UNDO);
}

void UITopBarForm::ClickRedo()
{
    ExecCommand(COMMAND_REDO);
}

void UITopBarForm::ClickNew()
{
    ExecCommand(COMMAND_CLEAR);
}

void UITopBarForm::ClickOpen()
{
    ExecCommand(COMMAND_LOAD);
}

void UITopBarForm::ClickSave()
{
    ExecCommand(COMMAND_SAVE, xr_string(ATools->m_LastFileName.c_str()));
}

void UITopBarForm::ClickOpenGameData()
{
    string_path GameDataPath;
    FS.update_path(GameDataPath, "$game_data$", "");
    ShellExecuteA(NULL, "open", GameDataPath, NULL, NULL, SW_SHOWDEFAULT);
}

void UITopBarForm::ClickPreferences()
{
    ExecCommand(COMMAND_EDITOR_PREF);
}
