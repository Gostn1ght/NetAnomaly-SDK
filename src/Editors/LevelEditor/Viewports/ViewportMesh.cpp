#include "stdafx.h"
#include "ViewportMesh.h"
#include "../../Studio/Language.h"
#include <chrono>
#include <filesystem>

namespace
{
	CViewportMesh* Document = nullptr;
	enum class Target { None, Level, Preview };
	Target Pending = Target::None;
	xr_string PendingFile;
}

CViewportMesh::CViewportMesh()
{
	// Both documents occupy the same dock slot, with independent camera and render target.
	xr_strcpy(View.ViewportName, "Render##0");
	View.DragFunctor = [](const xr_string&, int) {};
}

CViewportMesh::~CViewportMesh()
{
	xr_delete(Mesh);
}

void CViewportMesh::Open(const xr_string& File)
{
	if (!File.empty())
	{
		PendingFile = File;
		Pending = Target::Preview;
	}
}

void CViewportMesh::RequestPreview()
{
	if (Document)
	{
		Pending = Target::Preview;
	}
	else
	{
		xr_string File;
		if (EFS.GetOpenName(_objects_, File))
		{
			Open(File);
		}
	}
}

void CViewportMesh::RequestLevel()
{
	PendingFile.clear();
	Pending = Target::Level;
}

bool CViewportMesh::Active()
{
	return Document && UI->ViewID == Document->View.ViewportID;
}

void CViewportMesh::Update()
{
	if (Pending == Target::None || UI->IsPlayInEditor() || Scene->locked())
	{
		return;
	}
	if (Pending == Target::Level)
	{
		Pending = Target::None;
		if (Active())
		{
			if (UI->GetEState() == esEditCustom)
			{
				UI->EndEState();
			}
			UI->ViewID = 0;
			UI->RedrawScene();
		}
		return;
	}
	Pending = Target::None;
	if (!Active() && (UI->ViewID != 0 || UI->GetEState() != esEditScene))
	{
		PendingFile.clear();
		return;
	}
	if (!PendingFile.empty())
	{
		xr_string File;
		File.swap(PendingFile);
		xr_strlwr(File);
		if (!File.ends_with(".object") || !FS.TryLoad(File))
		{
			ELog.DlgMsg(mtError, "Cannot read .object: %s", File.c_str());
			return;
		}
		auto* Candidate = new CEditableObject(File.c_str());
		if (!Candidate->Load(File.c_str()) || !Candidate->MeshCount())
		{
			xr_delete(Candidate);
			ELog.DlgMsg(mtError, "Invalid mesh: %s", File.c_str());
			return;
		}
		if (!Document)
		{
			Document = new CViewportMesh();
		}
		xr_delete(Document->Mesh);
		Document->Mesh = Candidate;
		Document->ViewName = File.c_str();
		Document->Focus = true;
		if (Candidate->IsSkeleton() && Candidate->SMotionCount())
		{
			Candidate->SetActiveSMotion(Candidate->SMotions().front());
			Candidate->SkeletonPlay();
		}
	}
	if (Document && !Active())
	{
		UI->BeginEState(esEditCustom);
		UI->ViewID = Document->View.ViewportID;
	}
	UI->RedrawScene();
}

void CViewportMesh::Shutdown()
{
	if (Active())
	{
		if (UI->GetEState() == esEditCustom)
		{
			UI->EndEState();
		}
		UI->ViewID = 0;
	}
	xr_delete(Document);
}

void CViewportMesh::DrawWorkspace()
{
	Document->Draw();
}

void CViewportMesh::DrawControls()
{
	using NetAnomaly::Label;
	auto& Object = *Document->Mesh;
	if (ImGui::Button(Label("< Level", "< \xd0\xa3\xd1\x80\xd0\xbe\xd0\xb2\xd0\xb5\xd0\xbd\xd1\x8c")))
	{
		RequestLevel();
	}
	ImGui::SameLine();
	if (ImGui::Button(Label("Open model", "\xd0\x9e\xd1\x82\xd0\xba\xd1\x80\xd1\x8b\xd1\x82\xd1\x8c \xd0\xbc\xd0\xbe\xd0\xb4\xd0\xb5\xd0\xbb\xd1\x8c")))
	{
		xr_string File;
		if (EFS.GetOpenName(_objects_, File))
		{
			Open(File);
		}
	}
	ImGui::SameLine();
	if (ImGui::Button(Label("Frame", "\xd0\x92 \xd0\xba\xd0\xb0\xd0\xb4\xd1\x80")))
	{
		Document->Focus = true;
	}
	ImGui::SameLine();
	ImGui::Text("%s %d   %s %d", Label("Meshes", "\xd0\x9c\xd0\xb5\xd1\x88\xd0\xb8"), Object.MeshCount(), Label("Bones", "\xd0\x9a\xd0\xbe\xd1\x81\xd1\x82\xd0\xb8"), Object.BoneCount());
	if (auto* Clip = Object.GetActiveSMotion())
	{
		ImGui::SameLine();
		ImGui::SetNextItemWidth(190);
		if (ImGui::BeginCombo("##LevelClip", Clip->Name()))
		{
			for (auto* Motion : Object.SMotions())
			{
				if (ImGui::Selectable(Motion->Name(), Motion == Clip))
				{
					Object.SetActiveSMotion(Motion);
					Object.SkeletonPlay();
					Clip = Motion;
				}
			}
			ImGui::EndCombo();
		}
		auto& Time = Object.m_SMParam;
		ImGui::SameLine();
		if (ImGui::Button(Time.bPlay ? Label("Pause", "\xd0\x9f\xd0\xb0\xd1\x83\xd0\xb7\xd0\xb0") : Label("Play", "\xd0\x9f\xd1\x83\xd1\x81\xd0\xba")))
		{
			if (!Time.bPlay && Time.t_current >= Time.max_t)
			{
				Object.SkeletonPlay();
			}
			else
			{
				Object.SkeletonPause(Time.bPlay);
			}
		}
		ImGui::SameLine();
		ImGui::SetNextItemWidth(250);
		if (ImGui::SliderFloat("##LevelScrub", &Time.t_current, Time.min_t, Time.max_t, "%.3f s", ImGuiSliderFlags_AlwaysClamp))
		{
			Time.tmp = Time.t_current;
			Object.SkeletonPause(true);
			UI->RedrawScene();
		}
	}
	else
	{
		ImGui::SameLine();
		ImGui::TextDisabled("%s", Label("No embedded clips", "\xd0\x9d\xd0\xb5\xd1\x82 \xd0\xb2\xd1\x81\xd1\x82\xd1\x80\xd0\xbe\xd0\xb5\xd0\xbd\xd0\xbd\xd1\x8b\xd1\x85 \xd0\xba\xd0\xbb\xd0\xb8\xd0\xbf\xd0\xbe\xd0\xb2"));
	}
}

void CViewportMesh::Draw()
{
	if (Focus)
	{
		Fbox Bounds = Mesh->GetBox();
		UI->CurrentView().m_Camera.ZoomExtents(Bounds);
		Focus = false;
	}
	View.Draw();
	if (Mesh->IsSMotionActive() && Mesh->m_SMParam.bPlay)
	{
		UI->RedrawScene();
	}
}

void CViewportMesh::Render()
{
	if (Active() && Mesh)
	{
		Mesh->OnFrame();
		Mesh->RenderSingle(Fidentity);
		++RenderCount;
	}
}

// Opt-in fixture only. Never save or replace the level.
void CViewportMesh::CheckTransition()
{
	using Clock = std::chrono::steady_clock;
	static bool Enabled = strstr(Core.Params, "-studio-switch-check") &&
		std::filesystem::is_regular_file("import/isolated.flag") &&
		std::filesystem::is_regular_file("import/switch.object");
	if (!Enabled)
	{
		return;
	}
	static auto Next = Clock::now() + std::chrono::seconds(2);
	static int Step = 0;
	static CCustomObject* Marker = nullptr;
	static Fvector Camera, Angles;
	static u32 LastRender = 0;
	static int History = 0;
	static auto* Window = g_AppInfo.Window;
	static auto* DeviceBefore = EDevice;
	if (Clock::now() < Next)
	{
		return;
	}
	Next = Clock::now() + std::chrono::milliseconds(750);
	if (!Step)
	{
		LUI->LoaderEvent.wait();
		if (Scene->ObjCount() || Scene->IsUnsaved() || UI->ViewID != 0 || !Tools->GetEditFileName().empty())
		{
			Enabled = false;
			Msg("! [Studio switch] refused non-empty fixture");
			return;
		}
		Marker = Scene->GetOTool(OBJCLASS_SHAPE)->CreateObject(nullptr, "studio_switch_fixture");
		Fmatrix Box;
		Box.identity();
		static_cast<CEditShape*>(Marker)->add_box(Box);
		Scene->AppendObject(Marker, false);
		Marker->Select(true);
		Scene->Modified();
		Camera.set(UI->CurrentView().m_Camera.GetPosition());
		Angles.set(UI->CurrentView().m_Camera.GetHPB());
		History = Scene->GetUndoCount();
		Open("import\\switch.object");
		Step = 1;
		Next = Clock::now() + std::chrono::seconds(4);
		return;
	}
	const bool InModel = (Step % 2) != 0;
	const bool SceneOK = Scene->FindObjectByName("studio_switch_fixture", OBJCLASS_SHAPE) == Marker &&
		Scene->SelectionCount(true, OBJCLASS_SHAPE) == 1 && Scene->IsUnsaved() && Scene->GetUndoCount() == History;
	const bool HostOK = Window == g_AppInfo.Window && DeviceBefore == EDevice &&
		UI->Views[0].m_Camera.GetPosition().similar(Camera) && UI->Views[0].m_Camera.GetHPB().similar(Angles);
	const bool ModeOK = InModel ? Active() && UI->GetEState() == esEditCustom &&
		Document->RenderCount > LastRender && Document->Mesh->IsSMotionActive() :
		UI->ViewID == 0 && UI->GetEState() == esEditScene;
	const bool Passed = SceneOK && HostOK && ModeOK;
	Msg("* [Studio switch] %d %s scene=%d host=%d mode=%d renders=%u %s", Step, InModel ? "Model" : "Level",
		SceneOK, HostOK, ModeOK, Document ? Document->RenderCount : 0, Passed ? "PASS" : "FAIL");
	xrLogger::FlushLog();
	if (!Passed || Step == 40)
	{
		Enabled = false;
		RequestLevel();
		if (Scene->FindObjectByName("studio_switch_fixture", OBJCLASS_SHAPE) == Marker)
		{
			Scene->RemoveObject(Marker, false, true);
			xr_delete(Marker);
		}
		return;
	}
	if (InModel)
	{
		LastRender = Document->RenderCount;
		RequestLevel();
	}
	else
	{
		RequestPreview();
	}
	++Step;
}
