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
		{
			const float Width = NetAnomaly::Panel::ColumnWidth(3);
			if (ImGui::Button(NetAnomaly::Label("Add Group", "\x2b\x20\xd0\x93\xd1\x80\xd1\x83\xd0\xbf\xd0\xbf\xd0\xb0"), {Width, 0}))
			{
				PTools->AppendPG(0, "pg");
				PTools->Modified();
			}
			ImGui::SameLine();

			if (ImGui::Button(NetAnomaly::Label("Add Particle", "\x2b\x20\xd0\xa7\xd0\xb0\xd1\x81\xd1\x82\xd0\xb8\xd1\x86\xd0\xb0"), {Width, 0}))
			{
				PTools->AppendPE(0, "pe");
				PTools->Modified();
			}
			ImGui::SameLine();

			if (ImGui::Button(NetAnomaly::Label("Add PAC", "\x2b\x20\x50\x41\x43"), {Width, 0}))
			{
				PTools->AppendPAC(0, "pac");
				PTools->Modified();
			}
			if (ImGui::Button(NetAnomaly::Label("Clone", "\xd0\x9a\xd0\xbe\xd0\xbf\xd0\xb8\xd1\x8f"), {Width, 0}))
			{
				PTools->CloneCurrent();
			}
			ImGui::SameLine();

			if (ImGui::Button(NetAnomaly::Label("Remove", "\xd0\xa3\xd0\xb4\xd0\xb0\xd0\xbb\xd0\xb8\xd1\x82\xd1\x8c"), {Width, 0}))
			{
				PTools->RemoveCurrent();
			}
		}

		ImGui::SameLine();
		if (ImGui::Button(NetAnomaly::Label("Import Effect", "\xd0\x98\xd0\xbc\xd0\xbf\xd0\xbe\xd1\x80\xd1\x82\x20\xd1\x8d\xd1\x84\xd1\x84\xd0\xb5\xd0\xba\xd1\x82\xd0\xb0"), {-1.f, 0}))
		{
			PTools->ImportPE();
		}
		
		ImGui::Separator();

		{
			const float Width = NetAnomaly::Panel::ColumnWidth(4);
			if (NetAnomaly::Panel::Choice(NetAnomaly::Label("All Particles", "\xd0\x92\xd1\x81\xd0\xb5"), PTools->m_SelectedTypes == PEd::ListTypeBase(PEd::LisType::All), Width))
			{
				PTools->m_SelectedTypes = PEd::ListTypeBase(PEd::LisType::All);
			}
			ImGui::SameLine();
			if (NetAnomaly::Panel::Choice(NetAnomaly::Label("Groups", "\xd0\x93\xd1\x80\xd1\x83\xd0\xbf\xd0\xbf\xd1\x8b"), PTools->m_SelectedTypes == PEd::ListTypeBase(PEd::LisType::Groups), Width))
			{
				PTools->m_SelectedTypes = PEd::ListTypeBase(PEd::LisType::Groups);
			}
			ImGui::SameLine();
			if (NetAnomaly::Panel::Choice(NetAnomaly::Label("Effects", "\xd0\xad\xd1\x84\xd1\x84\xd0\xb5\xd0\xba\xd1\x82\xd1\x8b"), PTools->m_SelectedTypes == PEd::ListTypeBase(PEd::LisType::Effects), Width))
			{
				PTools->m_SelectedTypes = PEd::ListTypeBase(PEd::LisType::Effects);
			}
			ImGui::SameLine();
			if (NetAnomaly::Panel::Choice(NetAnomaly::Label("Anim Curves", "\xd0\x9a\xd1\x80\xd0\xb8\xd0\xb2\xd1\x8b\xd0\xb5"), PTools->m_SelectedTypes == PEd::ListTypeBase(PEd::LisType::AnimCurve), Width))
			{
				PTools->m_SelectedTypes = PEd::ListTypeBase(PEd::LisType::AnimCurve);
			}
		}
		
		ImGui::Separator();

		ImGui::SetNextItemOpen(true, ImGuiCond_Once);

		if (ImGui::CollapsingHeader(NetAnomaly::Label("Items", "\xd0\xad\xd0\xbb\xd0\xb5\xd0\xbc\xd0\xb5\xd0\xbd\xd1\x82\xd1\x8b")))
		{
			ImGui::BeginGroup();
			auto CurrentList = PTools->GetCurrentList();
			R_ASSERT(CurrentList);
			CurrentList->Draw();
			ImGui::EndGroup();
		}

		if (ImGui::CollapsingHeader(NetAnomaly::Label("Reference List", "\xd0\xa1\xd0\xbf\xd0\xb8\xd1\x81\xd0\xbe\xd0\xba \xd1\x81\xd1\x81\xd1\x8b\xd0\xbb\xd0\xbe\xd0\xba")))
		{
			PTools->DrawReferenceList();
		}
	}
	
	ImGui::End();
}
