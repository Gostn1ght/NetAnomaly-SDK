#include "stdafx.h"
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
        button(ICON_FA_FILE "##new", "New asset", &UITopBarForm::ClickNew);
        button(ICON_FA_FILE_IMPORT "  Open", "Open a native actor asset", &UITopBarForm::ClickOpen);
        button(ICON_FA_FLOPPY_DISK "  Save", "Save this asset", &UITopBarForm::ClickSave);
        if (ImGui::Button(ICON_FA_FILE_IMPORT "##import", ImVec2(0, ButtonSize)))
            ExecCommand(COMMAND_IMPORT);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Import a model");
        ImGui::SameLine(0, 16.f);
        button(ICON_FA_ROTATE_LEFT "##undo", "Undo", &UITopBarForm::ClickUndo);
        button(ICON_FA_ROTATE_RIGHT "##redo", "Redo", &UITopBarForm::ClickRedo);
        button(ICON_FA_FOLDER_OPEN "##gamedata", "Open gamedata folder", &UITopBarForm::ClickOpenGameData);
        button(ICON_FA_GEAR "##preferences", "Editor preferences", &UITopBarForm::ClickPreferences);
        if (XRay::ImGui::ToolbarButton("ActorPhysics", "Simulate", &m_Simulate, {0.f, ButtonSize}, ImDrawFlags_RoundCornersAll))
        {
            if (ATools->IsPhysics())
                ATools->PhysicsSimulate();
            else
                ATools->PhysicsStopSimulate();
        }
    }
    ImGui::End();
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(6);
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
