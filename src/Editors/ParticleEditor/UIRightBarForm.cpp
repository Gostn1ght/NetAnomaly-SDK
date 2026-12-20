#include "stdafx.h"
#include "../Studio/PanelControls.h"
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

	if (ImGui::CollapsingHeader(NetAnomaly::Label("Custom Object", "\xd0\x9e\xd0\xb1\xd1\x8a\xd0\xb5\xd0\xba\xd1\x82")))
	{
		ImGui::PushID("CustomObject");
		ImGui::BeginGroup();
		PTools->m_ObjectProps->Draw();
		ImGui::EndGroup();
		ImGui::PopID();
	}
	ImGui::SetNextItemOpen(true, ImGuiCond_Once);
	if (ImGui::CollapsingHeader(NetAnomaly::Label("Item Properties", "\xd0\x9f\xd0\xb0\xd1\x80\xd0\xb0\xd0\xbc\xd0\xb5\xd1\x82\xd1\x80\xd1\x8b")))
	{
		ImGui::BeginGroup();
		if (PTools->m_ItemProps->Empty())
		{
			NetAnomaly::Panel::EmptySelection(NetAnomaly::Label("Select an effect or group in the library.", "\xd0\x92\xd1\x8b\xd0\xb1\xd0\xb5\xd1\x80\xd0\xb8\xd1\x82\xd0\xb5 \xd1\x8d\xd1\x84\xd1\x84\xd0\xb5\xd0\xba\xd1\x82 \xd0\xb8\xd0\xbb\xd0\xb8 \xd0\xb3\xd1\x80\xd1\x83\xd0\xbf\xd0\xbf\xd1\x83 \xd0\xb2 \xd0\xb1\xd0\xb8\xd0\xb1\xd0\xbb\xd0\xb8\xd0\xbe\xd1\x82\xd0\xb5\xd0\xba\xd0\xb5."));
		}
		PTools->m_ItemProps->Draw();
		ImGui::EndGroup();
	}


	ImGui::End();
}
