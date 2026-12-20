#include "stdafx.h"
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
				if (ImGui::BeginTabItem(name))
				{
					if (STools->m_Current != tool.second)
					{
						STools->OnChangeEditor(tool.second);
					}

					if (ImGui::Button(NetAnomaly::Label("Create", "\xd0\xa1\xd0\xbe\xd0\xb7\xd0\xb4\xd0\xb0\xd1\x82\xd1\x8c")))
					{
						tool.second->OnCreateItem("new_item");
						tool.second->Modified();
					}
					ImGui::SameLine();

					if (ImGui::Button(NetAnomaly::Label("Clone", "\xd0\x9a\xd0\xbe\xd0\xbf\xd0\xb8\xd1\x8f")))
					{
						if (tool.second->m_CurrentItem != nullptr)
						{
							xr_string CloneName = tool.second->m_CurrentItem->Key();
							CloneName += "_clone";

							tool.second->OnCloneItem(tool.second->m_CurrentItem->Key(), CloneName.c_str());
						}
					}
					ImGui::SameLine();

					if (ImGui::Button(NetAnomaly::Label("Remove", "\xd0\xa3\xd0\xb4\xd0\xb0\xd0\xbb\xd0\xb8\xd1\x82\xd1\x8c")))
					{
						tool.second->RemoveCurrent();
					}

					if (!STools->m_PreviewProps->Empty())
					{
						ImGui::SetNextItemOpen(true, ImGuiCond_Once);
						if (XRay::ImGui::BeginExpand("Preview"))
						{
							if (ImGui::BeginChild("##ShPreview", { 0, 68 }))
							{
								STools->m_PreviewProps->Draw();
							}
							ImGui::EndChild();
							XRay::ImGui::EndExpand();
						}
					}

					ImGui::SetNextItemOpen(true, ImGuiCond_Once);
					if (XRay::ImGui::BeginExpand("Items"))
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
		STools->m_ItemProps->Draw();
	}
	ImGui::End();
}
