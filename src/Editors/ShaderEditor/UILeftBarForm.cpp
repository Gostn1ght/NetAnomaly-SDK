#include "stdafx.h"
#include "../Studio/PanelControls.h"
#include "../Studio/VisualWorkspace.h"

UILeftBarForm::UILeftBarForm()
{
}

UILeftBarForm::~UILeftBarForm()
{
}

void UILeftBarForm::Draw()
{
	if (ImGui::Begin(NetAnomaly::VisualWorkspace::LibraryTitle(), 0))
	{
		if (ImGui::BeginTabBar("##tabs", ImGuiTabBarFlags_TabListPopupButton | ImGuiTabBarFlags_FittingPolicyScroll))
		{
			for (auto& tool : STools->m_Tools)
			{
				const char* name = tool.second->ToolsName();
				if (xr_strcmp(name, "Engine Shader") == 0)
				{
					name = NetAnomaly::Label("Engine Shader###Engine Shader", "\xd0\x94\xd0\xb2\xd0\xb8\xd0\xb6\xd0\xbe\xd0\xba###Engine Shader");
				}
				if (xr_strcmp(name, "Compiler Shader") == 0)
				{
					name = NetAnomaly::Label("Compiler Shader###Compiler Shader", "\xd0\x9a\xd0\xbe\xd0\xbc\xd0\xbf\xd0\xb8\xd0\xbb\xd1\x8f\xd1\x82\xd0\xbe\xd1\x80###Compiler Shader");
				}
				if (xr_strcmp(name, "Game Materials") == 0)
				{
					name = NetAnomaly::Label("Game Materials###Game Materials", "\xd0\x9c\xd0\xb0\xd1\x82\xd0\xb5\xd1\x80\xd0\xb8\xd0\xb0\xd0\xbb\xd1\x8b###Game Materials");
				}
				if (xr_strcmp(name, "Game Material Pairs") == 0)
				{
					name = NetAnomaly::Label("Game Material Pairs###Game Material Pairs", "\xd0\x9f\xd0\xb0\xd1\x80\xd1\x8b###Game Material Pairs");
				}
				if (xr_strcmp(name, "Sound Environment") == 0)
				{
					name = NetAnomaly::Label("Sound Environment###Sound Environment", "\xd0\x97\xd0\xb2\xd1\x83\xd0\xba###Sound Environment");
				}
				if (ImGui::BeginTabItem(name))
				{
					if (STools->m_Current != tool.second)
					{
						STools->OnChangeEditor(tool.second);
					}

					const float Width = NetAnomaly::Panel::ColumnWidth(3);
					if (ImGui::Button(NetAnomaly::Label("Create", "\xd0\xa1\xd0\xbe\xd0\xb7\xd0\xb4\xd0\xb0\xd1\x82\xd1\x8c"), {Width, 0}))
					{
						tool.second->OnCreateItem("new_item");
						tool.second->Modified();
					}
					ImGui::SameLine();

					if (ImGui::Button(NetAnomaly::Label("Clone", "\xd0\x9a\xd0\xbe\xd0\xbf\xd0\xb8\xd1\x8f"), {Width, 0}))
					{
						if (tool.second->m_CurrentItem != nullptr)
						{
							xr_string CloneName = tool.second->m_CurrentItem->Key();
							CloneName += "_clone";

							tool.second->OnCloneItem(tool.second->m_CurrentItem->Key(), CloneName.c_str());
						}
					}
					ImGui::SameLine();

					if (ImGui::Button(NetAnomaly::Label("Remove", "\xd0\xa3\xd0\xb4\xd0\xb0\xd0\xbb\xd0\xb8\xd1\x82\xd1\x8c"), {Width, 0}))
					{
						tool.second->RemoveCurrent();
					}

					if (!STools->m_PreviewProps->Empty())
					{
						ImGui::SetNextItemOpen(true, ImGuiCond_Once);
						if (XRay::ImGui::BeginExpand(NetAnomaly::Label("Preview", "\xd0\x9f\xd1\x80\xd0\xbe\xd1\x81\xd0\xbc\xd0\xbe\xd1\x82\xd1\x80")))
						{
							if (ImGui::BeginChild("##ShPreview", { 0, ImGui::GetFrameHeightWithSpacing() * 3.5f }))
							{
								STools->m_PreviewProps->Draw();
							}
							ImGui::EndChild();
							XRay::ImGui::EndExpand();
						}
					}

					ImGui::SetNextItemOpen(true, ImGuiCond_Once);
					if (XRay::ImGui::BeginExpand(NetAnomaly::Label("Items", "\xd0\xad\xd0\xbb\xd0\xb5\xd0\xbc\xd0\xb5\xd0\xbd\xd1\x82\xd1\x8b")))
					{
						ImGui::BeginGroup();
						STools->m_Items->Draw();
						ImGui::EndGroup();
						XRay::ImGui::EndExpand();
					}
					ImGui::EndTabItem();
				}

			}

			ImGui::EndTabBar();
		}
	}
	ImGui::End();

	if (ImGui::Begin(NetAnomaly::VisualWorkspace::InspectorTitle()))
	{
		if (STools->m_ItemProps->Empty())
		{
			NetAnomaly::Panel::EmptySelection(NetAnomaly::Label("Select a library item to see its properties.", "\xd0\x92\xd1\x8b\xd0\xb1\xd0\xb5\xd1\x80\xd0\xb8\xd1\x82\xd0\xb5 \xd1\x8d\xd0\xbb\xd0\xb5\xd0\xbc\xd0\xb5\xd0\xbd\xd1\x82 \xd0\xb2 \xd0\xb1\xd0\xb8\xd0\xb1\xd0\xbb\xd0\xb8\xd0\xbe\xd1\x82\xd0\xb5\xd0\xba\xd0\xb5, \xd1\x87\xd1\x82\xd0\xbe\xd0\xb1\xd1\x8b \xd1\x83\xd0\xb2\xd0\xb8\xd0\xb4\xd0\xb5\xd1\x82\xd1\x8c \xd0\xb5\xd0\xb3\xd0\xbe \xd1\x81\xd0\xb2\xd0\xbe\xd0\xb9\xd1\x81\xd1\x82\xd0\xb2\xd0\xb0."));
		}
		STools->m_ItemProps->Draw();
	}
	ImGui::End();
}
