#include "stdafx.h"
#include "../Studio/Language.h"
#include "CustomTools/UIPostProcess.h"
#include "../xrEUI/xrUITheme.h"
#include "../xrECore/Editor/imgui_EditorEx.h"

#include "IconsFontAwesome6.h"

UIMainMenuForm::UIMainMenuForm()
{
}

UIMainMenuForm::~UIMainMenuForm()
{
}

shared_str UIMainMenuForm::GetCommandShortcat(int CommandID) const
{
	ECommandVec& CommandVec = GetEditorCommands();

	if (CommandVec[CommandID] == nullptr)
		return {};

	ESubCommandVec& SubCommandVec = CommandVec[CommandID]->sub_commands;

	if (SubCommandVec.empty())
		return {};

	const xr_shortcut& Cat = SubCommandVec[0]->shortcut;

	xr_string txt;
	if (Cat.key == 0)
	{
		return {};
	}

	if (Cat.ext.test(xr_shortcut::flCtrl))
	{
		txt.append("Ctrl+");
	}
	if (Cat.ext.test(xr_shortcut::flShift))
	{
		txt.append("Shift+");
	}
	if (Cat.ext.test(xr_shortcut::flAlt))
	{
		txt.append("Alt+");
	}

	txt += SDL_GetScancodeName((SDL_Scancode)Cat.key);


	return txt.c_str();
}

void UIMainMenuForm::DrawMenuItem(const char* label, int command, int param, int flag)
{
	if (ImGui::MenuItem(label, *GetCommandShortcat(command)))
	{
		ExecCommand(command, param, flag);
	}
}

void UIMainMenuForm::DrawMenuItemI(const char* label, const char* icon, int command, const xr_string& param, int flag)
{
	if (ImGui::MenuItemI(label, icon, *GetCommandShortcat(command)))
	{
		ExecCommand(command, param, flag);
	}
}

void UIMainMenuForm::DrawMenuItemI(const char* label, const char* icon, int command, int param, int flag)
{
	if (ImGui::MenuItemI(label, icon, *GetCommandShortcat(command)))
	{
		ExecCommand(command, param, flag);
	}
}

void UIMainMenuForm::Draw()
{
	ImGui::PushStyleColor(ImGuiCol_Button, XRay::ImGui::GetEditorColor(XRay::ImGui::EEditorColors::BackgroundTint).Value);
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));

	if (IXBeginMainMenuBar())
	{
		ImVec2 cp;
		if (ImGui::BeginMenu(NetAnomaly::Label("File", "\xd0\xa4\xd0\xb0\xd0\xb9\xd0\xbb"))) {
			DrawMenuItemI("Clear", ICON_FA_FILE, COMMAND_CLEAR);
			DrawMenuItemI(NetAnomaly::Label("Load", "\xd0\x97\xd0\xb0\xd0\xb3\xd1\x80\xd1\x83\xd0\xb7\xd0\xb8\xd1\x82\xd1\x8c"), ICON_FA_FILE_IMPORT, COMMAND_LOAD);
			DrawMenuItemI(NetAnomaly::Label("Save", "\xd0\xa1\xd0\xbe\xd1\x85\xd1\x80\xd0\xb0\xd0\xbd\xd0\xb8\xd1\x82\xd1\x8c"), ICON_FA_FLOPPY_DISK, COMMAND_SAVE, ATools->m_LastFileName, 0);
			DrawMenuItemI("Save as...", ICON_FA_FLOPPY_DISK, COMMAND_SAVE, 0, 1);
			ImGui::Separator();

			if (ImGui::BeginMenu(NetAnomaly::Label("Open Recent", "\xd0\x9d\xd0\xb5\xd0\xb4\xd0\xb0\xd0\xb2\xd0\xbd\xd0\xb8\xd0\xb5"), *GetCommandShortcat(COMMAND_LOAD)))
			{
				for (auto& str : EPrefs->scene_recent_list)
				{
					if (ImGui::MenuItem(str.c_str(), ""))
					{
						ExecCommand(COMMAND_LOAD, str);
					}
				}
				ImGui::EndMenu();
			}
			ImGui::Separator();

			if (ImGui::MenuItem(NetAnomaly::Label("Import 3D...", "\xd0\x98\xd0\xbc\xd0\xbf\xd0\xbe\xd1\x80\xd1\x82 3D...")))
			{
				extern void ShowModelImport();
				ShowModelImport();
			}
			DrawMenuItemI("SDK Import...", ICON_FA_FILE_IMPORT, COMMAND_IMPORT);
			ImGui::Separator();

			DrawMenuItem(NetAnomaly::Label("Optimize Motions", "\xd0\x9e\xd0\xbf\xd1\x82\xd0\xb8\xd0\xbc\xd0\xb8\xd0\xb7\xd0\xb8\xd1\x80\xd0\xbe\xd0\xb2\xd0\xb0\xd1\x82\xd1\x8c\x20\xd0\xb0\xd0\xbd\xd0\xb8\xd0\xbc\xd0\xb0\xd1\x86\xd0\xb8\xd0\xb8"), COMMAND_OPTIMIZE_MOTIONS);
			ImGui::Separator();

			DrawMenuItem(NetAnomaly::Label("Batch Convert...", "\xd0\x9f\xd0\xb0\xd0\xba\xd0\xb5\xd1\x82\xd0\xbd\xd0\xb0\xd1\x8f\x20\xd0\xba\xd0\xbe\xd0\xbd\xd0\xb2\xd0\xb5\xd1\x80\xd1\x82\xd0\xb0\xd1\x86\xd0\xb8\xd1\x8f\xe2\x80\xa6"), COMMAND_BATCH_CONVERT);
			ImGui::Separator();

			if (ImGui::BeginMenuI(NetAnomaly::Label("Export", "\xd0\xad\xd0\xba\xd1\x81\xd0\xbf\xd0\xbe\xd1\x80\xd1\x82"), ICON_FA_FILE_EXPORT))
			{
				DrawMenuItemI("Export OGF...", ICON_FA_FILE_EXPORT, COMMAND_EXPORT_OGF);
				DrawMenuItemI("Export OMF...", ICON_FA_FILE_EXPORT, COMMAND_EXPORT_OMF);
				DrawMenuItemI("Export OBJ...", ICON_FA_FILE_EXPORT, COMMAND_EXPORT_OBJ);
				DrawMenuItemI("Export DM...", ICON_FA_FILE_EXPORT, COMMAND_EXPORT_DM);
				DrawMenuItemI("Export C++...", ICON_FA_FILE_EXPORT, COMMAND_EXPORT_CPP);
				ImGui::EndMenu();
			}
			ImGui::Separator();

			DrawMenuItemI(NetAnomaly::Label("Quit", "\xd0\x92\xd1\x8b\xd1\x85\xd0\xbe\xd0\xb4"), ICON_FA_POWER_OFF, COMMAND_QUIT);
			ImGui::EndMenu();
		};

		if (ImGui::BeginMenu(NetAnomaly::Label("Preview Object", "\xd0\x9f\xd1\x80\xd0\xb5\xd0\xb4\xd0\xbf\xd1\x80\xd0\xbe\xd1\x81\xd0\xbc\xd0\xbe\xd1\x82\xd1\x80"))) {
			DrawMenuItem(NetAnomaly::Label("Custom...", "\xd0\x92\xd1\x8b\xd0\xb1\xd1\x80\xd0\xb0\xd1\x82\xd1\x8c\xe2\x80\xa6"), COMMAND_SELECT_PREVIEW_OBJ, false);
			DrawMenuItem(NetAnomaly::Label("Clear", "\xd0\x9e\xd1\x87\xd0\xb8\xd1\x81\xd1\x82\xd0\xb8\xd1\x82\xd1\x8c"), COMMAND_SELECT_PREVIEW_OBJ, true);
			ImGui::Separator();

			DrawMenuItem(NetAnomaly::Label("Preferences", "\xd0\x9d\xd0\xb0\xd1\x81\xd1\x82\xd1\x80\xd0\xbe\xd0\xb9\xd0\xba\xd0\xb8"), COMMAND_PREVIEW_OBJ_PREF);
			ImGui::EndMenu();
		};

		if (ImGui::BeginMenu(NetAnomaly::Label("Editors", "\xd0\xa0\xd0\xb5\xd0\xb4\xd0\xb0\xd0\xba\xd1\x82\xd0\xbe\xd1\x80\xd1\x8b"))) {
			if (ImGui::BeginMenu(NetAnomaly::Label("Images", "\xd0\xa2\xd0\xb5\xd0\xba\xd1\x81\xd1\x82\xd1\x83\xd1\x80\xd1\x8b")))
			{
				DrawMenuItemI("Image Editor", ICON_FA_IMAGE, COMMAND_IMAGE_EDITOR);
				ImGui::Separator();

				DrawMenuItemI("Synchronize Textures", ICON_FA_REPEAT, COMMAND_REFRESH_TEXTURES);
				DrawMenuItemI("Check New Textures", ICON_FA_CHECK, COMMAND_CHECK_TEXTURES);
				ImGui::Separator();

				DrawMenuItemI("Minimap Editor", ICON_FA_MAP, COMMAND_MINIMAP_EDITOR);
				ImGui::EndMenu();
			}
			if (ImGui::BeginMenu(NetAnomaly::Label("Sounds", "\xd0\x97\xd0\xb2\xd1\x83\xd0\xba\xd0\xb8")))
			{
				DrawMenuItemI("Sound Editor", ICON_FA_MUSIC, COMMAND_SOUND_EDITOR);
				ImGui::Separator();

				DrawMenuItemI("Synchronize Sounds (Soft)", ICON_FA_REPEAT, COMMAND_SYNC_SOUNDS);
				DrawMenuItemI("Synchronize Sounds (Hard)", ICON_FA_REPEAT, COMMAND_SYNC_SOUNDS_HARD);
				ImGui::EndMenu();
			}

			DrawMenuItemI("Light Anim Editor", ICON_FA_LIGHTBULB, COMMAND_LIGHTANIM_EDITOR);

			auto& PPE = CMainPPE::Instance();
			if (ImGui::MenuItem(NetAnomaly::Label("Post Process Editor", "\xd0\x9f\xd0\xbe\xd1\x81\xd1\x82\xd0\xbe\xd0\xb1\xd1\x80\xd0\xb0\xd0\xb1\xd0\xbe\xd1\x82\xd0\xba\xd0\xb0"), nullptr))
			{
				PPE.OpenState() = true;
			}
			ImGui::EndMenu();
		};

		if (ImGui::BeginMenu(NetAnomaly::Label("Options", "\xd0\x9d\xd0\xb0\xd1\x81\xd1\x82\xd1\x80\xd0\xbe\xd0\xb9\xd0\xba\xd0\xb8"))) {
			if (ImGui::BeginMenu(NetAnomaly::Label("Render", "\xd0\xa0\xd0\xb5\xd0\xbd\xd0\xb4\xd0\xb5\xd1\x80")))
			{
				if (ImGui::BeginMenu(NetAnomaly::Label("Quality", "\xd0\x9a\xd0\xb0\xd1\x87\xd0\xb5\xd1\x81\xd1\x82\xd0\xb2\xd0\xbe")))
				{
					static bool selected[4] = { false,false,true,false };
					if (ImGui::MenuItem("25%", "", &selected[0]))
					{
						selected[1] = selected[2] = selected[3] = false;
						UI->SetRenderQuality(1 / 4.f);
						UI->RedrawScene();
					}
					if (ImGui::MenuItem("50%", "", &selected[1]))
					{
						selected[0] = selected[2] = selected[3] = false;
						UI->SetRenderQuality(1 / 2.f);
						UI->RedrawScene();
					}
					if (ImGui::MenuItem("100%", "", &selected[2]))
					{
						selected[1] = selected[0] = selected[3] = false;
						UI->SetRenderQuality(1.f);
						UI->RedrawScene();
					}
					if (ImGui::MenuItem("200%", "", &selected[3]))
					{
						selected[1] = selected[2] = selected[0] = false;
						UI->SetRenderQuality(2.f);
						UI->RedrawScene();
					}
					ImGui::EndMenu();
				}
				if (ImGui::BeginMenu(NetAnomaly::Label("Fill Mode", "\xd0\x97\xd0\xb0\xd0\xbb\xd0\xb8\xd0\xb2\xd0\xba\xd0\xb0")))
				{
					bool selected[3] = { EDevice->dwFillMode == D3DFILL_POINT,EDevice->dwFillMode == D3DFILL_WIREFRAME,EDevice->dwFillMode == D3DFILL_SOLID };
					if (ImGui::MenuItem(NetAnomaly::Label("Point", "\xd0\xa2\xd0\xbe\xd1\x87\xd0\xba\xd0\xb8"), "", &selected[0]))
					{
						EDevice->dwFillMode = D3DFILL_POINT;
						UI->RedrawScene();
					}
					if (ImGui::MenuItem(NetAnomaly::Label("Wireframe", "\xd0\x9a\xd0\xb0\xd1\x80\xd0\xba\xd0\xb0\xd1\x81"), "", &selected[1]))
					{
						EDevice->dwFillMode = D3DFILL_WIREFRAME;
						UI->RedrawScene();
					}
					if (ImGui::MenuItem(NetAnomaly::Label("Solid", "\xd0\xa1\xd0\xbf\xd0\xbb\xd0\xbe\xd1\x88\xd0\xbd\xd0\xbe\xd0\xb9"), "", &selected[2]))
					{
						EDevice->dwFillMode = D3DFILL_SOLID;
						UI->RedrawScene();
					}
					ImGui::EndMenu();
				}
				{
					bool selected = psDeviceFlags.test(rsEdgedFaces);
					if (ImGui::MenuItem(NetAnomaly::Label("Edged Faces", "\xd0\x9f\xd0\xbe\xd0\xba\xd0\xb0\xd0\xb7\xd0\xb0\xd1\x82\xd1\x8c\x20\xd1\x80\xd1\x91\xd0\xb1\xd1\x80\xd0\xb0"), "", &selected))
					{
						psDeviceFlags.set(rsEdgedFaces, selected);
						UI->RedrawScene();
					}
				}
				ImGui::Separator();
				{
					bool selected = !Caps.bForceGPU_SW;
					if (ImGui::MenuItem(NetAnomaly::Label("RenderHW", "\xd0\x90\xd0\xbf\xd0\xbf\xd0\xb0\xd1\x80\xd0\xb0\xd1\x82\xd0\xbd\xd1\x8b\xd0\xb9 \xd1\x80\xd0\xb5\xd0\xbd\xd0\xb4\xd0\xb5\xd1\x80"), "", &selected))
					{
						Caps.bForceGPU_SW = !selected;
						UI->Resize();
					}
				}
				ImGui::EndMenu();
			}
			ImGui::Separator();
			{
				bool selected = psDeviceFlags.test(rsDrawSafeRect);
				if (ImGui::MenuItem(NetAnomaly::Label("Draw Safe Rect", "\xd0\x91\xd0\xb5\xd0\xb7\xd0\xbe\xd0\xbf\xd0\xb0\xd1\x81\xd0\xbd\xd0\xb0\xd1\x8f \xd0\xbe\xd0\xb1\xd0\xbb\xd0\xb0\xd1\x81\xd1\x82\xd1\x8c"), "", &selected))
				{
					psDeviceFlags.set(rsDrawSafeRect, selected);
					UI->RedrawScene();
				}
			}
			{
				bool selected = psDeviceFlags.test(rsDrawGrid);
				if (ImGui::MenuItemI(NetAnomaly::Label("Draw Grid", "\xd0\xa1\xd0\xb5\xd1\x82\xd0\xba\xd0\xb0"), ICON_FA_TABLE_CELLS, "", &selected))
				{
					psDeviceFlags.set(rsDrawGrid, selected);
					UI->RedrawScene();
				}
			}
			{
				if (ImGui::BeginMenu(NetAnomaly::Label("Coordinate Axes", "\xd0\x9e\xd1\x81\xd0\xb8 \xd0\xba\xd0\xbe\xd0\xbe\xd1\x80\xd0\xb4\xd0\xb8\xd0\xbd\xd0\xb0\xd1\x82")))
				{
					bool disabled = psDeviceFlags.test(rsDisableAxisCube);

					if (ImGui::MenuItem(NetAnomaly::Label("None", "\xd0\x9d\xd0\xb5\xd1\x82"), "", &disabled))
					{
						psDeviceFlags.set(rsDisableAxisCube, disabled);
					}

					ImGui::BeginDisabled(disabled);

					bool selected_a = false;
					bool selected_c = false;

					(!psDeviceFlags.test(rsDrawAxis) ? selected_c : selected_a) = true;

					if (ImGui::MenuItem(NetAnomaly::Label("Axis", "\xd0\x9e\xd1\x81\xd0\xb8"), "", &selected_a))
					{
						psDeviceFlags.set(rsDrawAxis, true);
					}
					if (ImGui::MenuItem(NetAnomaly::Label("Cube", "\xd0\x9a\xd1\x83\xd0\xb1"), "", &selected_c))
					{
						psDeviceFlags.set(rsDrawAxis, false);
					}

					ImGui::EndDisabled();
					ImGui::EndMenu();
				}
			}
			ImGui::Separator();
			{
				bool selected = psDeviceFlags.test(rsFog);
				if (ImGui::MenuItemI(NetAnomaly::Label("Fog", "\xd0\xa2\xd1\x83\xd0\xbc\xd0\xb0\xd0\xbd"), ICON_FA_CLOUD, "", &selected))
				{
					psDeviceFlags.set(rsFog, selected);
					UI->RedrawScene();
				}
			}
			{
				bool selected = psDeviceFlags.test(rsMuteSounds);
				if (ImGui::MenuItemI(NetAnomaly::Label("Mute Sounds", "\xd0\x9e\xd1\x82\xd0\xba\xd0\xbb\xd1\x8e\xd1\x87\xd0\xb8\xd1\x82\xd1\x8c \xd0\xb7\xd0\xb2\xd1\x83\xd0\xba"), ICON_FA_VOLUME_XMARK, "", &selected))
				{
					psDeviceFlags.set(rsMuteSounds, selected);
				}
			}
			{
				bool selected = psDeviceFlags.test(rsRenderRealTime);
				if (ImGui::MenuItemI(NetAnomaly::Label("Real Time", "\xd0\x92 \xd1\x80\xd0\xb5\xd0\xb0\xd0\xbb\xd1\x8c\xd0\xbd\xd0\xbe\xd0\xbc \xd0\xb2\xd1\x80\xd0\xb5\xd0\xbc\xd0\xb5\xd0\xbd\xd0\xb8"), ICON_FA_HOURGLASS_HALF, "", &selected))
				{
					psDeviceFlags.set(rsRenderRealTime, selected);
				}
			}
			ImGui::Separator();
			{
				bool selected = psDeviceFlags.test(rsStatistic);
				if (ImGui::MenuItem(NetAnomaly::Label("Stats", "\xd0\xa1\xd1\x82\xd0\xb0\xd1\x82\xd0\xb8\xd1\x81\xd1\x82\xd0\xb8\xd0\xba\xd0\xb0"), "", &selected))
				{
					psDeviceFlags.set(rsStatistic, selected);
					UI->RedrawScene();
				}

			}
			ImGui::EndMenu();
		};

		if (ImGui::BeginMenu(NetAnomaly::Label("Window", "\xd0\x9e\xd0\xba\xd0\xbd\xd0\xbe"))) {
		{
			if (ImGui::MenuItem(NetAnomaly::Label("Reset Actor Workspace", "\xd0\xa1\xd0\xb1\xd1\x80\xd0\xbe\xd1\x81\xd0\xb8\xd1\x82\xd1\x8c\x20\xd1\x80\xd0\xb0\xd1\x81\xd0\xbf\xd0\xbe\xd0\xbb\xd0\xbe\xd0\xb6\xd0\xb5\xd0\xbd\xd0\xb8\xd0\xb5\x20\xd0\xbf\xd0\xb0\xd0\xbd\xd0\xb5\xd0\xbb\xd0\xb5\xd0\xb9")))
				MainForm->RequestWorkspaceReset();
			ImGui::Separator();
			bool selected = AllowLogCommands();

			if (ImGui::MenuItem(NetAnomaly::Label("Log", "\xd0\x96\xd1\x83\xd1\x80\xd0\xbd\xd0\xb0\xd0\xbb"), "", &selected))
			{
				ExecCommand(COMMAND_LOG_COMMANDS);
			}

			CUIThemeManager& ThemeInstance = CUIThemeManager::Get();
			bool selected2 = !ThemeInstance.IsClosed();
			if (ImGui::MenuItemI(NetAnomaly::Label("Theme", "\xd0\xa2\xd0\xb5\xd0\xbc\xd0\xb0"), ICON_FA_PAINT_ROLLER, "", &selected2))
			{
				if (selected2)
				{
					if (!UI->HasWindow<CUIThemeManager>())
					{
						UI->Push(&ThemeInstance);
					}
					ThemeInstance.Show(true);
				}
				else
					ThemeInstance.Show(false);
			}
		}
		ImGui::EndMenu();
		}

		IXEndMainMenuBar();
	}

	ImGui::PopStyleColor();
	ImGui::PopStyleVar();
}