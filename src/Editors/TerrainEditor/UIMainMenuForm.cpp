#include "stdafx.h"
#include "../Studio/Language.h"
#include "../xrECore/Editor/imgui_EditorEx.h"

#include "IconsFontAwesome6.h"

void UIMainMenuForm::Draw()
{
	ImGui::PushStyleColor(ImGuiCol_Button, XRay::ImGui::GetEditorColor(XRay::ImGui::EEditorColors::BackgroundTint).Value);
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));

	if (IXBeginMainMenuBar())
	{
		if (ImGui::BeginMenu(NetAnomaly::Label("File", "\xd0\xa4\xd0\xb0\xd0\xb9\xd0\xbb")))
		{
			if (ImGui::MenuItemI(NetAnomaly::Label("New", "\xd0\xa1\xd0\xbe\xd0\xb7\xd0\xb4\xd0\xb0\xd1\x82\xd1\x8c"), ICON_FA_FILE, ""))
				ExecCommand(COMMAND_CLEAR);
			if (ImGui::MenuItemI(NetAnomaly::Label("Save", "\xd0\xa1\xd0\xbe\xd1\x85\xd1\x80\xd0\xb0\xd0\xbd\xd0\xb8\xd1\x82\xd1\x8c"), ICON_FA_FLOPPY_DISK, ""))
				ExecCommand(COMMAND_SAVE);
			ImGui::Separator();
			if (ImGui::MenuItemI(NetAnomaly::Label("Export", "\xd0\xad\xd0\xba\xd1\x81\xd0\xbf\xd0\xbe\xd1\x80\xd1\x82"), ICON_FA_FILE_EXPORT, ""))
				TTools->Export();
			if (ImGui::MenuItemI(NetAnomaly::Label("Save to Level Library", "\xd0\x92 \xd0\xb1\xd0\xb8\xd0\xb1\xd0\xbb\xd0\xb8\xd0\xbe\xd1\x82\xd0\xb5\xd0\xba\xd1\x83 \xd1\x83\xd1\x80\xd0\xbe\xd0\xb2\xd0\xbd\xd1\x8f"), ICON_FA_MOUNTAIN, ""))
				TTools->ExportToLevelLibrary();
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu(NetAnomaly::Label("Edit", "\xd0\x9f\xd1\x80\xd0\xb0\xd0\xb2\xd0\xba\xd0\xb0")))
		{
			if (ImGui::MenuItem(NetAnomaly::Label("Undo", "\xd0\x9e\xd1\x82\xd0\xbc\xd0\xb5\xd0\xbd\xd0\xb8\xd1\x82\xd1\x8c"), "", false, TTools->CanUndo()))
				ExecCommand(COMMAND_UNDO);
			if (ImGui::MenuItem(NetAnomaly::Label("Redo", "\xd0\x9f\xd0\xbe\xd0\xb2\xd1\x82\xd0\xbe\xd1\x80\xd0\xb8\xd1\x82\xd1\x8c"), "", false, TTools->CanRedo()))
				ExecCommand(COMMAND_REDO);
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu(NetAnomaly::Label("View", "\xd0\x92\xd0\xb8\xd0\xb4")))
		{
			bool wire = EDevice->dwFillMode == D3DFILL_WIREFRAME;
			if (ImGui::MenuItem(NetAnomaly::Label("Wireframe", "\xd0\x9a\xd0\xb0\xd1\x80\xd0\xba\xd0\xb0\xd1\x81"), "", &wire))
			{
				EDevice->dwFillMode = wire ? D3DFILL_WIREFRAME : D3DFILL_SOLID;
				UI->RedrawScene();
			}

			bool grid = psDeviceFlags.test(rsDrawGrid);
			if (ImGui::MenuItemI(NetAnomaly::Label("Draw Grid", "\xd0\xa1\xd0\xb5\xd1\x82\xd0\xba\xd0\xb0"), ICON_FA_TABLE_CELLS, "", &grid))
			{
				psDeviceFlags.set(rsDrawGrid, grid);
				UI->RedrawScene();
			}

			if (ImGui::MenuItem(NetAnomaly::Label("Zoom to Terrain", "\xd0\xa0\xd0\xb5\xd0\xbb\xd1\x8c\xd0\xb5\xd1\x84 \xd0\xb2 \xd0\xba\xd0\xb0\xd0\xb4\xd1\x80")))
				TTools->ZoomObject(false);

			bool log = AllowLogCommands();
			if (ImGui::MenuItem(NetAnomaly::Label("Log", "\xd0\x96\xd1\x83\xd1\x80\xd0\xbd\xd0\xb0\xd0\xbb"), "", &log))
				ExecCommand(COMMAND_LOG_COMMANDS);
			ImGui::EndMenu();
		}

		IXEndMainMenuBar();
	}

	ImGui::PopStyleColor();
	ImGui::PopStyleVar();
}
