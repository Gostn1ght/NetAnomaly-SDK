#include "stdafx.h"
#include "TerrainPanels.h"
#include "../Studio/Session.h"
#include "imgui_internal.h"

UIMainForm* MainForm = nullptr;

namespace
{
	// First run without a saved layout: terrain panel on the left, viewport in the middle, log below
	void SetupDefaultLayout()
	{
		if (ImGui::FindWindowSettingsByID(ImHashStr(NetAnomaly::BrushPanelTitle())))
			return;

		const ImGuiID dockspace = ImHashStr("MyDockspace", 0, ImHashStr("MyDockspace"));
		ImGuiDockNode* root = ImGui::DockBuilderGetNode(dockspace);
		if (!root)
			return;

		if (root->IsSplitNode())
		{
			auto* View = ImGui::FindWindowSettingsByID(ImHashStr("Render##0"));
			if (View && View->DockId)
			{
				const auto Right = ImGui::DockBuilderSplitNode(View->DockId, ImGuiDir_Right, .23f, nullptr, nullptr);
				ImGui::DockBuilderDockWindow(NetAnomaly::BrushPanelTitle(), Right);
				ImGui::DockBuilderFinish(dockspace);
			}
			return;
		}
		ImGuiID left = 0, rest = 0, bottom = 0, center = 0;
		ImGui::DockBuilderSplitNode(dockspace, ImGuiDir_Left, 0.21f, &left, &rest);
		ImGui::DockBuilderSplitNode(rest, ImGuiDir_Down, 0.2f, &bottom, &center);
		ImGui::DockBuilderDockWindow(NetAnomaly::TerrainPanelTitle(), left);
		ImGuiID Viewport = 0;
		const auto Right = ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, .25f, nullptr, &Viewport);
		ImGui::DockBuilderDockWindow(NetAnomaly::BrushPanelTitle(), Right);
		ImGui::DockBuilderDockWindow("Render##0", Viewport);
		ImGui::DockBuilderDockWindow("Log", bottom);
		ImGui::DockBuilderDockWindow("Error Collector", bottom);
		ImGui::DockBuilderFinish(dockspace);
	}
}

UIMainForm::UIMainForm()
{
	EnableReceiveCommands();
	if (!ExecCommand(COMMAND_INITIALIZE, (u32)0, (u32)0))
	{
		xrLogger::FlushLog();
		exit(-1);
	}
	ExecCommand(COMMAND_UPDATE_GRID);
	ExecCommand(COMMAND_RENDER_FOCUS);

	m_Render = new UIRenderForm();
	m_MainMenu = new UIMainMenuForm();
	m_LeftBar = new UILeftBarForm();
}

UIMainForm::~UIMainForm()
{
	xr_delete(m_LeftBar);
	xr_delete(m_MainMenu);
	xr_delete(m_Render);
	ExecCommand(COMMAND_DESTROY, (u32)0, (u32)0);
}

void UIMainForm::Draw()
{
	static bool layout_checked = false;
	if (!layout_checked)
	{
		layout_checked = true;
		SetupDefaultLayout();
	}

	m_MainMenu->Draw();
	m_LeftBar->Draw();
	m_Render->Draw();
}

bool UIMainForm::Frame()
{
	if (UI)
		return UI->Idle();
	return false;
}
