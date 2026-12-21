#include "stdafx.h"
#include "../../Studio/Language.h"
#include "Viewports/ViewportMesh.h"
#include "../Studio/Language.h"
#include "UITopBarForm.h"
#include "../Editor/Utils/StaticDent.h"
#include <shellapi.h>
#include "IconsFontAwesome6.h"
#include "../xrECore/Editor/imgui_EditorEx.h"

namespace StudioWalk
{
	bool IsActive();
	bool Begin();
	void End();
	static bool Quick = true;
}

#include "../Editor/Utils/Landscape.inl"

UITopBarForm::UITopBarForm()
{
    m_timeUndo               = 0;
    m_timeRedo               = 0;
    m_tAIMap                 = EDevice->Resources->_CreateTexture("ed\\bar\\AIMap");
    m_tPlayInEditor          = EDevice->Resources->_CreateTexture("ed\\bar\\play_in_editor");
    m_tPlayPC                = EDevice->Resources->_CreateTexture("ed\\bar\\play_pc");
    m_tPlayCleanGame         = EDevice->Resources->_CreateTexture("ed\\bar\\play_clean_game");
    m_tTerminated            = EDevice->Resources->_CreateTexture("ed\\bar\\terminated");

    m_tReloadConfigs         = EDevice->Resources->_CreateTexture("ed\\bar\\reload_configs");
    
	InitIcons();

	m_VerifySpaceRestrictors = false;
    m_Simulate               = false;
}

UITopBarForm::~UITopBarForm() 
{
	Icons.clear();
}


void UITopBarForm::Draw()
{
	ImGuiViewport* viewport = ImGui::GetMainViewport();
	const float ButtonSize = XRay::ImGui::GetEditorSize(XRay::ImGui::EEditorSizes::ButtonSize);
	const float IconSize = XRay::ImGui::GetEditorSize(XRay::ImGui::EEditorSizes::IconSize);
	const float ButtonRadius = XRay::ImGui::GetEditorSize(XRay::ImGui::EEditorSizes::ButtonRadius);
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
		| ImGuiWindowFlags_NoScrollWithMouse
		;
	ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(ToolbarPadding, 0));
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
	ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(ToolbarPadding, ToolbarPadding));
	ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
	ImGui::PushStyleColor(ImGuiCol_Button, XRay::ImGui::GetEditorColor(XRay::ImGui::EEditorColors::ToolbarButtonTint).Value);
	ImGui::PushStyleColor(ImGuiCol_WindowBg, IM_COL32(69, 69, 69, 255));

	ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, { ButtonSize, ButtonSize + ToolbarPadding * 2 });
	if (ImGui::Begin("TOOLBAR", NULL, window_flags))
	{
		ImGui::PopStyleVar(); // WindowMinSize
		if (CViewportMesh::Active())
		{
			CViewportMesh::DrawControls();
		}
		else if (ImGui::BeginTable("##ToolbarTable", 10, ImGuiTableFlags_Resizable | ImGuiTableFlags_Reorderable | ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_ContextMenuInBody | ImGuiTableFlags_Hideable))
		{
			ImGui::TableSetupColumn("Actions", ImGuiTableColumnFlags_WidthFixed);
			ImGui::TableSetupColumn("File");
			ImGui::TableSetupColumn("PIE Pre-Build");
			ImGui::TableSetupColumn("PIE Actions");
			ImGui::TableSetupColumn("Compile Actions");
			ImGui::TableSetupColumn("Engine");
			ImGui::TableSetupColumn("Directory Actions");
			ImGui::TableSetupColumn("Sound Preferences");
			ImGui::TableSetupColumn("Physics");
			ImGui::TableSetupColumn("Preferences");

			const auto Command = [ButtonSize](const char* Glyph, const char* Hint, auto Execute)
			{
				ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_SliderGrab));
				if (ImGui::Button(Glyph, {ButtonSize, ButtonSize}))
				{
					Execute();
				}
				ImGui::PopStyleColor();
				if (ImGui::IsItemHovered())
				{
					ImGui::SetTooltip("%s", Hint);
				}
				ImGui::SameLine(0, 2);
			};
			if (ImGui::TableNextColumn())
			{
				ImGui::BeginDisabled(UI->IsPlayInEditor() || Scene->locked());
				if (ImGui::Button(NetAnomaly::Label(ICON_FA_CUBE "  Models", ICON_FA_CUBE "  \xd0\x9c\xd0\xbe\xd0\xb4\xd0\xb5\xd0\xbb\xd0\xb8"), ImVec2(0, ButtonSize)))
				{
					CViewportMesh::RequestPreview();
				}
				ImGui::EndDisabled();
				ImGui::SameLine();
				Command(ICON_FA_ROTATE_LEFT "##Undo", "Undo the last action", [&]() { ClickUndo(); });
				Command(ICON_FA_ROTATE_RIGHT "##Redo", "Repeat the last action", [&]() { ClickRedo(); });

			}

			if (ImGui::TableNextColumn())
			{
				Command(ICON_FA_FILE "##I_CNS", "Clear/New Scene", [&]() { ClickNew(); });
				Command(ICON_FA_FOLDER_OPEN "##I_OL", "Open level", [&]() { ClickOpen(); });
				Command(ICON_FA_FLOPPY_DISK "##I_SL", "Save level", [&]() { ClickSave(); });
                if (ImGui::Button(NetAnomaly::Label("Brush", StaticDent::Utf8(u8"Кисть")), ImVec2(0, ButtonSize)))
                    Landscape::Open();
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", NetAnomaly::Label("Sculpt or flatten selected mesh", StaticDent::Utf8(u8"Кисть рельефа и выравнивание выбранного меша")));
			}

			if (ImGui::TableNextColumn())
			{
				Command(ICON_FA_CUBES "##BuildCFORM", "Build CFORM", [&]() { ClickCForm(); });
				Command(ICON_FA_MAP "##BuildAIMap", "Build AI-Map", [&]() { ClickAIMap(); });
				Command(ICON_FA_SITEMAP "##BuildGameGraph", "Build Game Graph", [&]() { ClickGGraph(); });
			}

			if (ImGui::TableNextColumn())
			{
				if (LTools->IsCompilerRunning() || LTools->IsGameRunning())
				{
					Command(ICON_FA_STOP "##StopPIE", "Stop Play in Editor", [&]() { ClickTerminated(); });
				}
				else if (StudioWalk::IsActive())
				{
					Command(ICON_FA_STOP "##StopWalk", "Esc", []() { StudioWalk::End(); });
					ImGui::SameLine();
					ImGui::TextUnformatted("WASD  Shift  Space  Esc");
				}
				else if (Scene->IsPlayInEditor())
				{
					Command(ICON_FA_STOP "##StopPIE", "Stop Play in Editor", [&]() { Scene->Stop(); });
				}
				else
				{
					Command(ICON_FA_PLAY "##StartPIE", StudioWalk::Quick ? NetAnomaly::Label("First person walk / Esc to exit", StaticDent::Utf8(u8"От первого лица / Esc — выйти")) : "Start Play in Editor", [&]() { ClickPlayInEditor(); });
				}

				Icons["play_in_editor_settings"]->Load();
				if (XRay::ImGui::ToolbarIconButton("##PlaySettings", Icons["play_in_editor_settings"]->get_SRView()->GetRawSRV(), nullptr, ImDrawFlags_RoundCornersRight, ButtonRadius, { ButtonSize * 0.5f, ButtonSize }, { IconSize * 0.4f, IconSize * 0.4f }))
				{
					ImGui::OpenPopup("test");
				}
				if (ImGui::IsItemHovered())
				{
					ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
					ImGui::SetTooltip("Play in Editor settings");
				}

				ImGui::SameLine();
				if (ImGui::BeginPopup("test"))
				{
					ImGui::Checkbox(NetAnomaly::Label("Walk current scene (no AI or scripts)", StaticDent::Utf8(u8"Ходьба по сцене без ИИ и скриптов")), &StudioWalk::Quick);
					ImGui::Checkbox(NetAnomaly::Label("Verify space restrictors", "\xd0\x9f\xd1\x80\xd0\xbe\xd0\xb2\xd0\xb5\xd1\x80\xd0\xb8\xd1\x82\xd1\x8c \xd0\xbe\xd0\xb3\xd1\x80\xd0\xb0\xd0\xbd\xd0\xb8\xd1\x87\xd0\xb8\xd1\x82\xd0\xb5\xd0\xbb\xd0\xb8"), &m_VerifySpaceRestrictors);
					ImGui::Checkbox(NetAnomaly::Label("Apply camera pos to actor", "\xd0\x9f\xd0\xb5\xd1\x80\xd0\xb5\xd0\xbc\xd0\xb5\xd1\x81\xd1\x82\xd0\xb8\xd1\x82\xd1\x8c \xd0\xbf\xd0\xb5\xd1\x80\xd1\x81\xd0\xbe\xd0\xbd\xd0\xb0\xd0\xb6\xd0\xb0 \xd0\xba \xd0\xba\xd0\xb0\xd0\xbc\xd0\xb5\xd1\x80\xd0\xb5"), &UseCameraPosForActor);
					ImGui::Checkbox(NetAnomaly::Label("Build artefact spawn positions", "\xd0\xa0\xd0\xb0\xd1\x81\xd1\x81\xd1\x87\xd0\xb8\xd1\x82\xd0\xb0\xd1\x82\xd1\x8c \xd0\xbc\xd0\xb5\xd1\x81\xd1\x82\xd0\xb0 \xd0\xbf\xd0\xbe\xd1\x8f\xd0\xb2\xd0\xbb\xd0\xb5\xd0\xbd\xd0\xb8\xd1\x8f \xd0\xb0\xd1\x80\xd1\x82\xd0\xb5\xd1\x84\xd0\xb0\xd0\xba\xd1\x82\xd0\xbe\xd0\xb2"), &((CLevelPreferences*)EPrefs)->PIEArtSpawnPos);
					ImGui::EndPopup();
				}
			}

			if (ImGui::TableNextColumn())
			{
				ImGui::BeginDisabled(LTools->IsCompilerRunning() || LTools->IsGameRunning());
				Command(ICON_FA_ARROWS_ROTATE "##ReloadCfg", "Reload Configs", [&]() { ClickReloadConfigs(); });
				Command(ICON_FA_HAMMER "##BuildandMake", "Build and Make", [&]() { ClickBuildAndMake(); });
				ImGui::EndDisabled();
			}

			if (ImGui::TableNextColumn())
			{
				ImGui::BeginDisabled(LTools->IsCompilerRunning() || LTools->IsGameRunning());
				Command(ICON_FA_CIRCLE_PLAY "##PlayPC", "Play level", [&]() { ClickPlayPC(); });
				Command(ICON_FA_GAMEPAD "##PlayLIG", "Play level in game", [&]() { ClickPlayCleanGame(); });
				ImGui::EndDisabled();
			}

			if (ImGui::TableNextColumn())
			{
				Command(ICON_FA_BOX_ARCHIVE "##I_OGF", "Open 'gamedata' folder", [&]() { ClickOpenGameData(); });
			}

			if (ImGui::TableNextColumn())
			{
				ImGui::BeginDisabled(psDeviceFlags.is(rsMuteSounds));
				ImGui::SetNextItemWidth(GUIManager->ScaleByDpi(150));
				bool IsDisableSound = EPrefs->sound_volume < 0.01f || psDeviceFlags.is(rsMuteSounds);

				ImGui::SliderFloat(!IsDisableSound ? ICON_FA_VOLUME_HIGH : ICON_FA_VOLUME_XMARK, &EPrefs->sound_volume, 0, 1, "%.2f");
				ImGui::EndDisabled();
			}

			if (ImGui::TableNextColumn())
			{
				ImGui::PushStyleColor(ImGuiCol_ButtonActive, XRay::ImGui::GetEditorColor(XRay::ImGui::EEditorColors::Accent).Value);
				
				if (XRay::ImGui::ToolbarButton("PhysSimulation228","Phys Simulation", &m_Simulate, { 0.f, ButtonSize }, ImDrawFlags_RoundCornersLeft))
				{
					ExecCommand(COMMAND_SIMULATE, true);
				}
				if (ImGui::IsItemHovered())
				{
					ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
					ImGui::SetTooltip("Activates the physics simulation of the selected objects");
				}
				ImGui::SameLine(0, 0);

				if (XRay::ImGui::ToolbarButton("UsePos228", "Use Pos", nullptr, { 0.f, ButtonSize }, ImDrawFlags_RoundCornersRight))
				{
					ExecCommand(COMMAND_USE_SIMULATE_POSITIONS, true);
				}

				if (ImGui::IsItemHovered())
				{
					ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
					ImGui::SetTooltip("Use the position of the selected object when physics simulation is active\r\nThe position of the object will be applied when simulating physics");
				}
				ImGui::PopStyleColor();
			}

			if (ImGui::TableNextColumn())
			{
				Command(ICON_FA_SLIDERS "##I_Preferences", "Preferences", [&]() { ClickPreferences(); });
			}
			ImGui::EndTable();
		}
	}
	ImGui::End();
	ImGui::PopStyleColor(2);
	ImGui::PopStyleVar(6);
    StaticDent::Draw();
}

bool RunStaticDentSmoke()
{
    bool passed = StaticDent::Smoke();
    Msg("%s [DENT] native copy, undo, redo: %s", passed ? "*" : "!", passed ? "PASS" : "FAIL");
    return passed;
}

void UITopBarForm::InitIcons()
{
	Icons["undo"] = EDevice->Resources->_CreateTexture("ed\\icons\\Edit Undo");
	Icons["redo"] = EDevice->Resources->_CreateTexture("ed\\icons\\Edit Redo");
	Icons["new_scene"] = EDevice->Resources->_CreateTexture("ed\\icons\\File New");
	Icons["open_level"] = EDevice->Resources->_CreateTexture("ed\\icons\\File Open");
	Icons["save_level"] = EDevice->Resources->_CreateTexture("ed\\icons\\File Save");
	Icons["build_cform"] = EDevice->Resources->_CreateTexture("ed\\icons\\Build CForm");
	Icons["build_ai_map"] = EDevice->Resources->_CreateTexture("ed\\icons\\Build AI-Map");
	Icons["build_game_graph"] = EDevice->Resources->_CreateTexture("ed\\icons\\Build Graph");
	Icons["play_in_editor"] = EDevice->Resources->_CreateTexture("ed\\icons\\Run PiE");
	Icons["play_in_editor_settings"] = EDevice->Resources->_CreateTexture("ed\\bar\\arrow");

	Icons["reload_configs"] = EDevice->Resources->_CreateTexture("ed\\icons\\Settings Update Configs");
	Icons["build_and_make"] = EDevice->Resources->_CreateTexture("ed\\icons\\Build and Make");
	Icons["play_level"] = EDevice->Resources->_CreateTexture("ed\\icons\\Play Level");
	Icons["play_level_in_game"] = EDevice->Resources->_CreateTexture("ed\\icons\\Play Game");
	Icons["open_gamedata_folder"] = EDevice->Resources->_CreateTexture("ed\\icons\\File Open Game Data Folder");
	Icons["prefs"] = EDevice->Resources->_CreateTexture("ed\\icons\\Tab Outliner");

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
	ExecCommand(COMMAND_SAVE, xr_string(LTools->m_LastFileName.c_str()));
}
void UITopBarForm::ClickReloadConfigs()
{
	xr_delete(pSettings);
	string_path 			si_name;
	FS.update_path(si_name, "$game_config$", "system.ltx");
	pSettings = new CInifile(si_name, true);// false,true,true);
	xr_delete(pGameIni);
	string_path					fname;
	FS.update_path(fname, "$game_config$", "game.ltx");
	pGameIni = new CInifile(fname, true);
	g_SEFactoryManager->reload();
	g_pGamePersistent->OnAppEnd();
	g_pGamePersistent->OnAppStart();
	Tools->UpdateProperties();
}

void UITopBarForm::ClickOpenGameData()
{
	string_path GameDataPath;
	FS.update_path(GameDataPath, "$game_data$", "");
	ShellExecuteA(NULL, "open", GameDataPath, NULL, NULL, SW_SHOWDEFAULT);
}
void UITopBarForm::ClickCForm()
{
	Scene->BuildCForm();

}
void UITopBarForm::ClickAIMap()
{
	Scene->BuildAIMap();

}
void UITopBarForm::ClickGGraph()
{
	Scene->BuildGameGraph();

}
void UITopBarForm::ClickPlayInEditor()
{
	if (!StudioWalk::Quick)
	{
		Scene->Play();
	}
	else if (!StudioWalk::Begin())
	{
		ELog.DlgMsg(mtError, mbOK, "%s", NetAnomaly::Label("Place the camera above clear ground in the main view.", StaticDent::Utf8(u8"Поставьте камеру над свободным участком земли в основном 3D-виде.")));
	}
}
void UITopBarForm::ClickBuildAndMake()
{
	if (Builder.Compile(false,false))
	{
		LTools->RunXrLC();
	}
}
void UITopBarForm::ClickTerminated()
{
	LTools->Terminated();
}
void UITopBarForm::ClickPlayPC()
{
	if (!Scene->BuildForPCPlay())
		return;

	string_path params;
	xr_sprintf(params, "-r4 -start server(%s/single/alife/new) client(localhost) -noprefetch -nointro -fsltx fsgame_editor.ltx", Scene->m_LevelOp.m_FNLevelPath.c_str());

	LTools->RunGame(params);

}
void UITopBarForm::ClickPlayCleanGame()
{
	LTools->RunGame("-noprefetch -r4  -fsltx fsgame_editor.ltx");
}

void UITopBarForm::ClickPreferences()
{
	ExecCommand(COMMAND_EDITOR_PREF);
}