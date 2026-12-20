#include "stdafx.h"
#include "../Studio/VisualWorkspace.h"

UIRightBarForm::UIRightBarForm()
{
}

UIRightBarForm::~UIRightBarForm()
{
}

void UIRightBarForm::Draw()
{
	ImGui::Begin(NetAnomaly::VisualWorkspace::InspectorTitle(), 0);
	PTools->DrawPlayback();

	if (ImGui::TreeNode(NetAnomaly::Label("Custom Object", "\xd0\x9e\xd0\xb1\xd1\x8a\xd0\xb5\xd0\xba\xd1\x82")))
	{
		ImGui::BeginGroup();
		PTools->m_ObjectProps->Draw();
		ImGui::EndGroup();
		ImGui::TreePop();
	}
	ImGui::SetNextItemOpen(true, ImGuiCond_Once);
	if (ImGui::TreeNode(NetAnomaly::Label("Item Properties", "\xd0\x9f\xd0\xb0\xd1\x80\xd0\xb0\xd0\xbc\xd0\xb5\xd1\x82\xd1\x80\xd1\x8b")))
	{
		ImGui::BeginGroup();
		PTools->m_ItemProps->Draw();
		ImGui::EndGroup();
		ImGui::TreePop();
	}


	ImGui::End();
}
