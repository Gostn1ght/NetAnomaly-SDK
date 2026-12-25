#include "stdafx.h"
#include "../Studio/Language.h"
#include "ActorWorkspaceLayout.h"
#include "IconsFontAwesome6.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>

#include "../xrECore/Editor/EditMesh.h"
#include "../xrECore/Editor/EditObject.h"
#include "../../xrEngine/Envelope.h"

namespace
{
void MoveVertex(CEditableObject& Object, CEditableMesh& Mesh, int Index, const Fvector& Delta)
{
	Mesh.Vertices()[Index].add(Delta);
	Object.EvictObject();
	xr_free(Mesh.m_Normals);
	Mesh.UnloadRenderBuffers();
	Mesh.UnloadSVertices(true);
	Mesh.UnloadVNormals(true);
	Mesh.UnloadFNormals(true);
	Mesh.RecomputeBBox();
	Object.UpdateBox();
	ATools->OnGeometryModified();
}

void DrawMeshEdit()
{
	auto* Object = ATools->CurrentObject();
	if (!Object || !Object->MeshCount() || !ImGui::CollapsingHeader(NetAnomaly::Label("Vertex editing", "\xd0\xa0\xd0\xb5\xd0\xb4\xd0\xb0\xd0\xba\xd1\x82\xd0\xb8\xd1\x80\xd0\xbe\xd0\xb2\xd0\xb0\xd0\xbd\xd0\xb8\xd0\xb5 \xd0\xb2\xd0\xb5\xd1\x80\xd1\x88\xd0\xb8\xd0\xbd")))
	{
		return;
	}
	static int Part = 0;
	static int Vertex = 0;
	static float Shift[3] = {};
	ImGui::SetNextItemWidth(95);
	ImGui::InputInt(NetAnomaly::Label("Mesh", "\xd0\x9c\xd0\xb5\xd1\x88"), &Part);
	Part = std::clamp(Part, 0, Object->MeshCount() - 1);
	auto& Mesh = *Object->Meshes()[Part];
	if (Mesh.GetVertexCount() < 1)
	{
		return;
	}
	ImGui::SameLine();
	ImGui::SetNextItemWidth(110);
	ImGui::InputInt(NetAnomaly::Label("Vertex", "\xd0\x92\xd0\xb5\xd1\x80\xd1\x88\xd0\xb8\xd0\xbd\xd0\xb0"), &Vertex);
	Vertex = std::clamp(Vertex, 0, Mesh.GetVertexCount() - 1);
	const auto& Point = Mesh.Vertices()[Vertex];
	ImGui::SameLine();
	ImGui::Text("XYZ  %.4f  %.4f  %.4f", Point.x, Point.y, Point.z);
	ImGui::SetNextItemWidth(290);
	ImGui::DragFloat3(NetAnomaly::Label("Delta (m)", "\xd0\xa1\xd0\xbc\xd0\xb5\xd1\x89\xd0\xb5\xd0\xbd\xd0\xb8\xd0\xb5 (\xd0\xbc)"), Shift, 0.001f, -1.f, 1.f, "%.4f", ImGuiSliderFlags_AlwaysClamp);
	ImGui::SameLine();
	if (ImGui::Button(NetAnomaly::Label("Apply move", "\xd0\xa1\xd0\xb4\xd0\xb2\xd0\xb8\xd0\xbd\xd1\x83\xd1\x82\xd1\x8c")))
	{
		Fvector Delta;
		Delta.set(Shift[0], Shift[1], Shift[2]);
		if (_valid(Delta) && Delta.square_magnitude() > 0.f)
		{
			MoveVertex(*Object, Mesh, Vertex, Delta);
			Shift[0] = Shift[1] = Shift[2] = 0.f;
		}
	}
}

void DrawBoneTrack(CSMotion& Clip, float& Position, bool& Follow, float Start, float End)
{
	auto& Tracks = Clip.BoneMotions();
	if (Tracks.empty() || Clip.FPS() <= 0.f)
	{
		return;
	}
	static int Bone = 0;
	Bone = std::clamp(Bone, 0, int(Tracks.size()) - 1);
	ImGui::SetNextItemWidth(185);
	if (ImGui::BeginCombo(NetAnomaly::Label("Bone", "\xd0\x9a\xd0\xbe\xd1\x81\xd1\x82\xd1\x8c"), Tracks[Bone].name.c_str()))
	{
		for (int Index = 0; Index < int(Tracks.size()); ++Index)
		{
			if (ImGui::Selectable(Tracks[Index].name.c_str(), Index == Bone))
			{
				Bone = Index;
				Follow = false;
			}
		}
		ImGui::EndCombo();
	}
	ImGui::SameLine();
	int Frame = int(std::round((Position - Start) * Clip.FPS()));
	ImGui::SetNextItemWidth(110);
	if (ImGui::InputInt(NetAnomaly::Label("Frame", "\xd0\x9a\xd0\xb0\xd0\xb4\xd1\x80"), &Frame))
	{
		Position = std::clamp(Start + Frame / Clip.FPS(), Start, End);
		Follow = false;
	}
	ImGui::SameLine();
	bool Loop = !Clip.m_Flags.test(esmStopAtEnd);
	if (ImGui::Checkbox(NetAnomaly::Label("Loop", "\xd0\xa6\xd0\xb8\xd0\xba\xd0\xbb"), &Loop))
	{
		Clip.m_Flags.set(esmStopAtEnd, !Loop);
		ATools->OnMotionKeysModified();
	}
	auto& Track = Tracks[Bone];
	for (auto* Curve : Track.envs)
	{
		if (!Curve || Curve->keys.empty())
		{
			return;
		}
	}
	// Map the three rotation envelopes onto the same frame scale.
	const float Width = std::max(32.f, ImGui::GetContentRegionAvail().x);
	const float Row = ImGui::GetTextLineHeight() + 7.f;
	const float Height = Row * 4.f;
	const auto Origin = ImGui::GetCursorScreenPos();
	const float Left = Origin.x + std::min(Width * 0.23f, Row * 6.f);
	const float Span = std::max(1.f, Width - (Left - Origin.x) - 10.f);
	const float Frames = (End - Start) * Clip.FPS();
	if (!(Frames > 0.f) || !std::isfinite(Frames))
	{
		return;
	}
	ImGui::InvisibleButton("##rotationKeys", ImVec2(Width, Height));
	auto* Draw = ImGui::GetWindowDrawList();
	Draw->AddRectFilled(Origin, ImVec2(Origin.x + Width, Origin.y + Height), IM_COL32(31, 31, 32, 255));
	const auto Pixel = [&](float Time)
	{
		return Left + Span * (Time - Start) / (End - Start);
	};
	const ImU32 Channels[] = { IM_COL32(237, 126, 109, 255), IM_COL32(145, 200, 136, 255), IM_COL32(117, 174, 230, 255) };
	const char* Labels[] = { "H", "P", "B" };
	Draw->AddText(ImVec2(Origin.x + 8.f, Origin.y + 2.f), IM_COL32(228, 228, 228, 255), NetAnomaly::Label("Rotation", "\xd0\x9f\xd0\xbe\xd0\xb2\xd0\xbe\xd1\x80\xd0\xbe\xd1\x82"));
	for (int Axis = 0; Axis < 3; ++Axis)
	{
		const float Y = Origin.y + Row * (Axis + 1);
		Draw->AddRectFilled(ImVec2(Origin.x, Y), ImVec2(Origin.x + Width, Y + Row - 1.f), IM_COL32(45, 45, 46, 255));
		Draw->AddRectFilled({Origin.x, Y}, {Left - 10, Y + Row - 1}, IM_COL32(57, 57, 58, 255));
		Draw->AddRectFilled({Origin.x, Y}, {Origin.x + 3, Y + Row - 1}, Channels[Axis]);
		Draw->AddText(ImVec2(Origin.x + 12.f, Y + 3.f), Channels[Axis], Labels[Axis]);
	}
	const float Step = std::max(1.f, std::ceil(Frames * Row * 2.5f / Span));
	for (int Tick = 0; Tick <= int(Frames / Step); ++Tick)
	{
		const float X = Left + Span * (Tick * Step / Frames);
		Draw->AddLine(ImVec2(X, Origin.y + Row), ImVec2(X, Origin.y + Height), IM_COL32(70, 70, 72, 255));
		char Number[24];
		xr_sprintf(Number, "%.0f", Tick * Step);
		Draw->AddText(ImVec2(X - ImGui::CalcTextSize(Number).x * 0.5f, Origin.y + 2.f), IM_COL32(192, 192, 194, 255), Number);
	}
	const float Mouse = ImGui::GetIO().MousePos.x;
	float Snap = 6.f;
	float Target = Start + std::round((Mouse - Left) / Span * Frames) / Clip.FPS();
	for (int Axis = 0; Axis < 3; ++Axis)
	{
		for (const auto* Key : Track.envs[ctRotationH + Axis]->keys)
		{
			if (Key->time < Start || Key->time > End)
			{
				continue;
			}
			const float X = Pixel(Key->time);
			const float Y = Origin.y + Row * (Axis + 1.5f);
			if (std::abs(Mouse - X) < Snap)
			{
				Snap = std::abs(Mouse - X);
				Target = Key->time;
			}
			Draw->AddQuadFilled(ImVec2(X, Y - 5), ImVec2(X + 5, Y), ImVec2(X, Y + 5), ImVec2(X - 5, Y), Channels[Axis]);
		}
	}
	Target = std::clamp(Target, Start, End);
	if (ImGui::IsItemActive())
	{
		Follow = false;
		Position = Target;
	}
	if (ImGui::IsItemHovered())
	{
		ImGui::SetTooltip("%s  %d", Track.name.c_str(), int(std::round((Target - Start) * Clip.FPS())));
	}
	const float Cursor = Pixel(Position);
	const ImU32 Amber = IM_COL32(250, 193, 101, 255);
	Draw->AddTriangleFilled({Cursor - 6, Origin.y + Row - 5}, {Cursor + 6, Origin.y + Row - 5}, {Cursor, Origin.y + Row + 2}, Amber);
	Draw->AddLine(ImVec2(Cursor, Origin.y + Row), ImVec2(Cursor, Origin.y + Height), Amber, 2.f);
	static CSMotion* Previous = nullptr;
	static int LastBone = -1;
	static float LastTime = -1.f;
	static float Degrees[3] = {};
	if (Previous != &Clip || LastBone != Bone || LastTime != Position)
	{
		for (int Axis = 0; Axis < 3; ++Axis)
		{
			Degrees[Axis] = rad2deg(Track.envs[ctRotationH + Axis]->Evaluate(Position));
		}
		Previous = &Clip;
		LastBone = Bone;
		LastTime = Position;
	}
	ImGui::SetNextItemWidth(260);
	ImGui::DragFloat3("H / P / B", Degrees, 0.25f);
	if (ImGui::IsItemActivated())
	{
		Follow = false;
	}
	ImGui::SameLine();
	if (ImGui::Button(NetAnomaly::Label("Set rotation key", "\xd0\x9a\xd0\xbb\xd1\x8e\xd1\x87 \xd0\xbf\xd0\xbe\xd0\xb2\xd0\xbe\xd1\x80\xd0\xbe\xd1\x82\xd0\xb0")))
	{
		for (int Axis = 0; Axis < 3; ++Axis)
		{
			Track.envs[ctRotationH + Axis]->InsertKey(Position, deg2rad(Degrees[Axis]));
		}
		ATools->OnMotionKeysModified();
	}
	ImGui::SameLine();
	if (ImGui::Button(NetAnomaly::Label("Remove rotation key", "\xd0\xa3\xd0\xb4\xd0\xb0\xd0\xbb\xd0\xb8\xd1\x82\xd1\x8c \xd0\xba\xd0\xbb\xd1\x8e\xd1\x87")))
	{
		bool Changed = false;
		for (int Axis = 0; Axis < 3; ++Axis)
		{
			auto* Curve = Track.envs[ctRotationH + Axis];
			if (Curve->keys.size() > 1)
			{
				const auto Count = Curve->keys.size();
				Curve->DeleteKey(Position);
				Changed |= Curve->keys.size() != Count;
			}
		}
		if (Changed)
		{
			Previous = nullptr;
			ATools->OnMotionKeysModified();
		}
	}
}
}

#include "../../xrEngine/bone.h"

namespace
{
CSMotion* AddRestClip(CEditableObject& Object, const char* Name)
{
	if (!Object.BoneCount() || Object.FindSMotionByName(Name))
	{
		return nullptr;
	}
	auto* Clip = new CSMotion();
	Clip->SetName(Name);
	Clip->SetParam(0, 60, 30.f);
	for (int Index = 0; Index < Object.BoneCount(); ++Index)
	{
		auto* Bone = Object.Bones()[Index];
		Clip->add_empty_motion(Object.BoneNameByID(Index));
		auto& Track = Clip->BoneMotions().back();
		Track.m_Flags.zero();
		const auto& P = Bone->_RestOffset();
		const auto& R = Bone->_RestRotate();
		const float Values[] = { P.x, P.y, P.z, R.y, R.x, R.z };
		for (int Channel = 0; Channel < ctMaxChannel; ++Channel)
		{
			Track.envs[Channel]->InsertKey(0.f, Values[Channel]);
			Track.envs[Channel]->InsertKey(2.f, Values[Channel]);
		}
	}
	Object.SMotions().push_back(Clip);
	ATools->OnMotionKeysModified();
	ATools->UpdateProperties();
	ATools->SetCurrentMotion(Clip->Name(), 0);
	return Clip;
}
}

#include "PreviewGraph.inl"
#include "OmfClips.inl"

int RunAssetCheck()
{
	auto* Object = ATools->CurrentObject();
	if (!Object || !Object->MeshCount() || Object->BoneCount() < 2 || !Object->Meshes()[0]->GetVertexCount())
	{
		return 41;
	}
	Msg("* Asset check meshes=%d bones=%d clips=%d", Object->MeshCount(), Object->BoneCount(), Object->SMotionCount());
	ATools->UndoSave();
	const float X = Object->Meshes()[0]->Vertices()[0].x;
	Fvector Delta;
	Delta.set(0.005f, 0.f, 0.f);
	MoveVertex(*Object, *Object->Meshes()[0], 0, Delta);
	if (!ATools->Undo() || !ATools->CurrentObject() || !fsimilar(ATools->CurrentObject()->Meshes()[0]->Vertices()[0].x, X))
	{
		return 42;
	}
	if (!ATools->Redo() || !ATools->CurrentObject())
	{
		return 43;
	}
	Object = ATools->CurrentObject();
	auto* Clip = AddRestClip(*Object, "studio_pose");
	if (!Clip)
	{
		return 44;
	}
	auto* Curve = Clip->BoneMotions()[1].envs[ctRotationP];
	const float Angle = Curve->Evaluate(0.f) + 0.12f;
	Curve->InsertKey(1.f, Angle);
	ATools->OnMotionKeysModified();
	if (!ATools->Save("import\\edited.object") || !ATools->Load("import\\edited.object"))
	{
		return 45;
	}
	Object = ATools->CurrentObject();
	Clip = Object->FindSMotionByName("studio_pose");
	if (!Clip || !fsimilar(Clip->BoneMotions()[1].envs[ctRotationP]->Evaluate(1.f), Angle) ||
		!fsimilar(Object->Meshes()[0]->Vertices()[0].x, X + Delta.x))
	{
		return 46;
	}
	PreviewGraph Test;
	if (!Test.Check(*Object))
	{
		return 48;
	}
	Msg("* Studio graph check disconnected, save, reload, trigger: %s", ATools->GetCurrentMotion()->Name());
	return ATools->ExportOGF("import\\edited.ogf") ? 0 : 47;
}

constexpr u8 NotifyWidth = 2;

namespace detail
{
	float RoundToTwoDecimals(float value)
	{
		return std::round(value * 100.0f) / 100.0f;
	}

	bool compareFloat(float a, float b, int precision = 2)
	{
		float scale = std::pow(10, precision);
		return std::round(a * scale) == std::round(b * scale);
	}
}

UIKeyForm::UIKeyForm():m_AutoChange(true), m_TimeFactor(1), m_Position(0), m_currentEditMotion(nullptr), m_currentNotify(nullptr)
{
}

UIKeyForm::~UIKeyForm()
{
	extern void CloseModelWorkshop();
	CloseModelWorkshop();
	xr_delete(Graph);
	xr_delete(Archive);
}

void UIKeyForm::Draw()
{
	auto PrevCurrentMotion = m_currentEditMotion;
	m_currentEditMotion = ATools->GetCurrentMotion();
	if (!m_currentEditMotion || PrevCurrentMotion != m_currentEditMotion)
	{
		m_currentNotify = nullptr;
	}

	bool bMarksPresent12 = (m_currentEditMotion && m_currentEditMotion->marks.size() >= 2);
	bool bMarksPresent34 = (m_currentEditMotion && m_currentEditMotion->marks.size() == 4);

	bool Mark1 = bMarksPresent12 || ((CAEPreferences*)EPrefs)->bAlwaysShowKeyBar12 || ((CAEPreferences*)EPrefs)->bAlwaysShowKeyBar34;
	bool Mark2 = bMarksPresent12 || ((CAEPreferences*)EPrefs)->bAlwaysShowKeyBar12 || ((CAEPreferences*)EPrefs)->bAlwaysShowKeyBar34;
	bool Mark3 = bMarksPresent34 || ((CAEPreferences*)EPrefs)->bAlwaysShowKeyBar34;
	bool Mark4 = bMarksPresent34 || ((CAEPreferences*)EPrefs)->bAlwaysShowKeyBar34;

	if (!ImGui::Begin(NetAnomaly::ActorWorkspace::Timeline()))
	{
		ImGui::End();
		return;
	}
	extern bool DrawModelWorkshop();
	if (DrawModelWorkshop())
	{
		ImGui::End();
		return;
	}
	{
		if (!Graph)
		{
			Graph = new PreviewGraph();
			Graph->Visible = strstr(GetCommandLineA(), "-studio-graph-view") != nullptr;
			Graph->Load(Graph->Visible ? "import/edited.nagraph" : "preview.nagraph");
		}
		if (auto* Asset = ATools->CurrentObject(); Asset && Asset->BoneCount())
		{
			ImGui::Checkbox(NetAnomaly::Label("Preview graph", "\xd0\x93\xd1\x80\xd0\xb0\xd1\x84\x20\xd0\xbf\xd1\x80\xd0\xb5\xd0\xb2\xd1\x8c\xd1\x8e"), &Graph->Visible);
			if (Graph->Visible)
			{
				Graph->Draw(*Asset, m_AutoChange);
				ImGui::End();
				return;
			}
			ImGui::SameLine();
		}
		DrawMeshEdit();
		if (auto* Asset = ATools->CurrentObject(); Asset && Asset->BoneCount())
		{
			static char Name[64] = "pose_01";
			ImGui::SetNextItemWidth(160);
			ImGui::InputText("##clip_name", Name, sizeof(Name));
			ImGui::SameLine();
			if (ImGui::Button(NetAnomaly::Label("New pose clip", "\xd0\xa1\xd0\xbe\xd0\xb7\xd0\xb4\xd0\xb0\xd1\x82\xd1\x8c \xd0\xba\xd0\xbb\xd0\xb8\xd0\xbf")) && Name[0])
			{
				if (!AddRestClip(*Asset, Name))
				{
					ELog.DlgMsg(mtError, "Choose a unique clip name.");
				}
			}
			if (!Archive)
			{
				Archive = new OmfClips();
			}
			Archive->Draw(*Asset);
			if (Asset->SMotionCount())
			{
				ImGui::SameLine();
				ImGui::SetNextItemWidth(200);
				if (ImGui::BeginCombo("##activeClip", m_currentEditMotion ? m_currentEditMotion->Name() : NetAnomaly::Label("Select clip", "\xd0\x92\xd1\x8b\xd0\xb1\xd1\x80\xd0\xb0\xd1\x82\xd1\x8c\x20\xd0\xba\xd0\xbb\xd0\xb8\xd0\xbf")))
				{
					for (auto* Motion : Asset->SMotions())
					{
						if (ImGui::Selectable(Motion->Name(), Motion == m_currentEditMotion))
						{
							ATools->SetCurrentMotion(Motion->Name(), 0);
							m_AutoChange = true;
						}
					}
					ImGui::EndCombo();
				}
			}
			if (m_currentEditMotion != ATools->GetCurrentMotion())
			{
				ImGui::End();
				return;
			}
		}
		float a, b, c;
		ATools->GetStatTime(a, b, c);


        const bool validClip = std::isfinite(a) && std::isfinite(b) && b > a;
        if (PrevCurrentMotion != m_currentEditMotion)
        {
            m_AutoChange = true;
            m_Position = a;
        }

        ImGui::BeginDisabled(!validClip);
        if (ImGui::Button(ICON_FA_PLAY "##preview_play", {ImGui::GetFrameHeight() * 1.5f, 0}))
        {
            m_AutoChange = true;
            ATools->PlayMotion();
        }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip(NetAnomaly::Label("Play motion", "\xd0\x92\xd0\xbe\xd1\x81\xd0\xbf\xd1\x80\xd0\xbe\xd0\xb8\xd0\xb7\xd0\xb2\xd0\xb5\xd1\x81\xd1\x82\xd0\xb8"));
        ImGui::SameLine();
        if (ImGui::Button(ICON_FA_PAUSE "##preview_pause"))
            ATools->PauseMotion();
        ImGui::SameLine();
        if (ImGui::Button(ICON_FA_STOP "##preview_stop"))
        {
            ATools->StopMotion();
            m_AutoChange = true;
        }
        ImGui::SameLine(0, 16.f);
        ImGui::Checkbox(NetAnomaly::Label("Follow playback", "\xd0\xa1\xd0\xbb\xd0\xb5\xd0\xb4\xd0\xb8\xd1\x82\xd1\x8c \xd0\xb7\xd0\xb0 \xd0\xb2\xd1\x80\xd0\xb5\xd0\xbc\xd0\xb5\xd0\xbd\xd0\xb5\xd0\xbc"), &m_AutoChange);
        ImGui::EndDisabled();
        if (validClip)
        {
            ImGui::SameLine(0, 16.f);
            ImGui::TextDisabled("%.2f / %.2f s", m_AutoChange ? c - a : m_Position - a, b - a);
        }

        if (!validClip)
        {
            ImGui::Separator();
            ImGui::TextDisabled(NetAnomaly::Label("Select a motion in Asset Outliner to preview it here.", "\xd0\x92\xd1\x8b\xd0\xb1\xd0\xb5\xd1\x80\xd0\xb8\xd1\x82\xd0\xb5 \xd0\xba\xd0\xbb\xd0\xb8\xd0\xbf \xd0\xb2 \xd0\xb4\xd0\xb5\xd1\x80\xd0\xb5\xd0\xb2\xd0\xb5 \xd0\xbc\xd0\xbe\xd0\xb4\xd0\xb5\xd0\xbb\xd0\xb8."));
            ImGui::End();
            return;
        }

        if (m_AutoChange && std::isfinite(c))
            m_Position = c;
        m_Position = std::clamp(m_Position, a, b);

        if (m_currentEditMotion)
        {
            DrawBoneTrack(*m_currentEditMotion, m_Position, m_AutoChange, a, b);
        }
        ImVec2 size(1.f, ImGui::GetTextLineHeight());
        if (ImGui::BeginTable("ActorMotionLanes", 3, ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_RowBg))
        {
            ImGui::TableSetupColumn(NetAnomaly::Label("Track", "\xd0\x94\xd0\xbe\xd1\x80\xd0\xbe\xd0\xb6\xd0\xba\xd0\xb0"), ImGuiTableColumnFlags_WidthFixed, ImGui::GetFontSize() * 6.f);
            ImGui::TableSetupColumn(NetAnomaly::Label("Range", "\xd0\x94\xd0\xb8\xd0\xb0\xd0\xbf\xd0\xb0\xd0\xb7\xd0\xbe\xd0\xbd"), ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn(NetAnomaly::Label("Edit", "\xd0\x9f\xd1\x80\xd0\xb0\xd0\xb2\xd0\xba\xd0\xb0"), ImGuiTableColumnFlags_WidthFixed, ImGui::GetFontSize() * 7.5f);

            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(NetAnomaly::Label("Time (s)", "\xd0\x92\xd1\x80\xd0\xb5\xd0\xbc\xd1\x8f (\xd1\x81)"));
            ImGui::TableNextColumn();
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ImGui::SliderFloat("##actor_seek", &m_Position, a, b, "%.2f s", ImGuiSliderFlags_AlwaysClamp))
                m_AutoChange = false;
            const auto rulerStart = ImGui::GetItemRectMin();
            const auto rulerEnd = ImGui::GetItemRectMax();
            const float rulerWidth = rulerEnd.x - rulerStart.x;
            const int tickCount = std::clamp(int(rulerWidth / 10.f), 2, 60);
            auto* painter = ImGui::GetWindowDrawList();
            for (int tick = 1; tick < tickCount; ++tick)
            {
                const float x = rulerStart.x + rulerWidth * float(tick) / float(tickCount);
                painter->AddLine(ImVec2(x, rulerEnd.y - (tick % 5 == 0 ? 6.f : 3.f)),
                    ImVec2(x, rulerEnd.y - 1.f), ImGui::GetColorU32(ImGuiCol_TextDisabled));
            }

            const bool enabled[] = { Mark1, Mark2, Mark3, Mark4 };
            const char* labels[] = { "Left 1", "Right 1", "Left 2", "Right 2" };
            for (int id = 0; id < 4; ++id)
            {
                if (!enabled[id])
                    continue;
                ImGui::PushID(id);
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(labels[id]);
                ImGui::TableNextColumn();
                const auto p = ImGui::GetCursorScreenPos();
                const float width = std::max(1.f, ImGui::GetContentRegionAvail().x);
                const float height = ImGui::GetTextLineHeight();
                painter->AddRectFilled(p, ImVec2(p.x + width, p.y + height), ImGui::GetColorU32(ImGuiCol_FrameBg), 2.f);

                if (m_currentEditMotion && size_t(id) < m_currentEditMotion->marks.size())
                    for (const auto& range : m_currentEditMotion->marks[id].intervals)
                    {
                        if (!std::isfinite(range.first) || !std::isfinite(range.second))
                            continue;
                        const float lo = std::clamp(range.first / (b - a), 0.f, 1.f);
                        const float hi = std::clamp(range.second / (b - a), lo, 1.f);
                        if (hi > lo)
                            painter->AddRectFilled(ImVec2(p.x + lo * width, p.y + 2.f),
                                ImVec2(p.x + hi * width, p.y + height - 2.f),
                                ImGui::GetColorU32(ImGuiCol_HeaderActive), 2.f);
                    }
                const float cursor = p.x + (m_Position - a) * width / (b - a);
                painter->AddLine(ImVec2(cursor, p.y), ImVec2(cursor, p.y + height),
                    ImGui::GetColorU32(ImGuiCol_SliderGrabActive), 1.5f);
                ImGui::Dummy(ImVec2(width, height));
                ImGui::TableNextColumn();
                ImGui::BeginDisabled(!m_currentEditMotion || size_t(id) >= m_currentEditMotion->marks.size());
                if (ImGui::SmallButton(NetAnomaly::Label("In", "\xd0\x92\xd1\x85\xd0\xbe\xd0\xb4"))) SetMark(id, 1);
                ImGui::SameLine();
                if (ImGui::SmallButton(NetAnomaly::Label("Out", "\xd0\x92\xd1\x8b\xd1\x85\xd0\xbe\xd0\xb4"))) SetMark(id, 2);
                ImGui::SameLine();
                if (ImGui::SmallButton(NetAnomaly::Label("Del", "\xd0\xa3\xd0\xb4\xd0\xb0\xd0\xbb."))) SetMark(id, 3);
                ImGui::EndDisabled();
                ImGui::PopID();
            }
            ImGui::EndTable();
        }

        if (ImGui::CollapsingHeader(NetAnomaly::Label("Playback options", "\xd0\x92\xd0\xbe\xd1\x81\xd0\xbf\xd1\x80\xd0\xbe\xd0\xb8\xd0\xb7\xd0\xb2\xd0\xb5\xd0\xb4\xd0\xb5\xd0\xbd\xd0\xb8\xd0\xb5")))
        {
            ImGui::SetNextItemWidth(ImGui::GetFontSize() * 11.f);
            ImGui::SliderFloat(NetAnomaly::Label("Preview LOD", "\xd0\x94\xd0\xb5\xd1\x82\xd0\xb0\xd0\xbb\xd0\xb8\xd0\xb7\xd0\xb0\xd1\x86\xd0\xb8\xd1\x8f"), &ATools->m_RenderObject.m_fLOD, 0.f, 1.f);
            ImGui::SetNextItemWidth(ImGui::GetFontSize() * 11.f);
            if (ImGui::SliderFloat(NetAnomaly::Label("Time scale", "\xd0\xa1\xd0\xba\xd0\xbe\xd1\x80\xd0\xbe\xd1\x81\xd1\x82\xd1\x8c"), &m_TimeFactor, 0.05f, 1.f))
                EDevice->time_factor(m_TimeFactor);
        }

        // Existing notify tools share a pixel-width lookup. Keep rows bounded in a narrow dock.
        size.x = std::max(1.f, ImGui::GetContentRegionAvail().x - ImGui::GetFontSize() * 18.f);
        m_TempForPlotHistogram.resize(std::clamp(int(size.x), 1, 8192));
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(2, 0));

		if (m_currentEditMotion){
		
			bool NotifiesOpened = ImGui::TreeNode(NetAnomaly::Label("Notifies", "\xd0\xa1\xd0\xbe\xd0\xb1\xd1\x8b\xd1\x82\xd0\xb8\xd1\x8f"));
			ImGui::SameLine(146);
			DrawNotify();
			ImGui::PlotHistogram("##animnotify", m_TempForPlotHistogram.data(), m_TempForPlotHistogram.size(), 0, NULL, 0.0f, 1.0f, size);

			auto& NotifyData = m_currentEditMotion->notify;
		
			if (NotifyData.NotifyToRemove) {
				NotifyData.NotifyTracks[std::get<0>(*NotifyData.NotifyToRemove)][std::get<2>(*NotifyData.NotifyToRemove)].Notifies.erase(std::get<1>(*NotifyData.NotifyToRemove));
				NotifyData.NotifyToRemove = nullptr;
			}

			if (NotifiesOpened) {

				if (ImGui::Button(NetAnomaly::Label("Add", "\xd0\x94\xd0\xbe\xd0\xb1\xd0\xb0\xd0\xb2\xd0\xb8\xd1\x82\xd1\x8c"))) {
					ImGui::OpenPopup("add_notify_bone");
				}

				if (ImGui::BeginPopup("add_notify_bone")) {
					int id = 0;
					auto bones = ATools->CurrentObject()->Bones();
					for (auto& bone : bones) {
						ImGui::PushID(id);
						if (ImGui::Button(bone->name.c_str()) && !NotifyData.NotifyTracks.contains(bone->name)) {
							NotifyData.NotifyTracks[bone->name] = {};
							m_currentNotify = nullptr;
						}
						ImGui::PopID();
					}
					ImGui::EndPopup();
				}

				int id = 0;

				shared_str ToRemove = "";
				int ToRemove2 = -1;
				for (auto& Track : NotifyData.NotifyTracks) {
					ImGui::PushID(id++);
					bool NotifyBoneOpened = ImGui::TreeNode(Track.first.c_str());
					ImGui::SameLine(146);
					DrawNotify(Track);
					ImGui::PlotHistogram("##animnotifytrack", m_TempForPlotHistogram.data(), m_TempForPlotHistogram.size(), 0, NULL, 0.0f, 1.0f, size);
					if (NotifyBoneOpened) {
						if (ImGui::Button(NetAnomaly::Label("Add", "\xd0\x94\xd0\xbe\xd0\xb1\xd0\xb0\xd0\xb2\xd0\xb8\xd1\x82\xd1\x8c"))) {
							Track.second.push_back({});
							m_currentNotify = nullptr;
						}
						ImGui::SameLine(146);
						if (ImGui::Button(NetAnomaly::Label("Remove Bone", "\xd0\xa3\xd0\xb1\xd1\x80\xd0\xb0\xd1\x82\xd1\x8c \xd0\xba\xd0\xbe\xd1\x81\xd1\x82\xd1\x8c"))) {
							ToRemove = Track.first;
							m_currentNotify = nullptr;
						}
						for (int i = 0; i < Track.second.size(); ++i) {
							ImGui::PushID(id++);
							ImGui::Text(std::to_string(i).c_str());
							ImGui::SameLine(116);
							if (ImGui::Button(NetAnomaly::Label("Del", "\xd0\xa3\xd0\xb4\xd0\xb0\xd0\xbb."))) {
								ToRemove = Track.first;
								ToRemove2 = i;
								m_currentNotify = nullptr;
							}
							ImGui::SameLine(146);
							DrawNotify(Track.second[i]);
							ImGui::PlotHistogram("##animnotifytrackkeys", m_TempForPlotHistogram.data(), m_TempForPlotHistogram.size(), 0, NULL, 0.0f, 1.0f, size);
							ImVec2 ItemSize = ImGui::GetItemRectSize();
							if (ImGui::IsItemClicked(ImGuiMouseButton_Left))
							{
								float a, b, c; // motion start and end time 
								ATools->GetStatTime(a, b, c);
								float motion_length = b - a;

								ImVec2 MousePos = ImGui::GetMousePos();
								ImVec2 ItemPos = ImGui::GetItemRectMin();
								float LocalPos = (MousePos.x - ItemPos.x) / ItemSize.x;
								float LocalPosA = (MousePos.x - ItemPos.x - NotifyWidth) / ItemSize.x;
								float LocalPosB = (MousePos.x - ItemPos.x + NotifyWidth) / ItemSize.x;

								float TimeOffset = detail::RoundToTwoDecimals(LocalPos * motion_length);
								float TimeOffsetA = detail::RoundToTwoDecimals(LocalPosA * motion_length);
								float TimeOffsetB = detail::RoundToTwoDecimals(LocalPosB * motion_length);

								auto& data = Track.second[i].Notifies;

								m_currentNotify = nullptr;
								for (auto& elem : data) {
									if (elem.first >= TimeOffsetA && elem.first <= TimeOffsetB) {
										m_currentNotify = &data[elem.first];
									}
								}
								if (!m_currentNotify) {
									data[TimeOffset] = {};
									m_currentNotify = &data[TimeOffset];
								}
							}
							else if (ImGui::IsItemClicked(ImGuiMouseButton_Right))
							{
								float a, b, c;
								ATools->GetStatTime(a, b, c);
								float motion_length = b - a;

								ImVec2 MousePos = ImGui::GetMousePos();
								ImVec2 ItemPos = ImGui::GetItemRectMin();
								float LocalPos = (MousePos.x - ItemPos.x) / ItemSize.x;

								float TimeOffset = detail::RoundToTwoDecimals(LocalPos * motion_length);
								float Step = detail::RoundToTwoDecimals(motion_length / 100);

								auto& data = Track.second[i].Notifies;

								float ToErase = -1.f;

								for (auto [Time, _] : data)
								{
									if (Time > TimeOffset - Step && Time < TimeOffset + Step)
									{
										ToErase = Time;
										break;
									}
								}
								if (ToErase >= 0.f)
									data.erase(ToErase);
								m_currentNotify = nullptr;
							}
							ImGui::SameLine();
							if (ImGui::Button(NetAnomaly::Label("Current keyframe", "\xd0\xa2\xd0\xb5\xd0\xba\xd1\x83\xd1\x89\xd0\xb8\xd0\xb9 \xd0\xba\xd0\xbb\xd1\x8e\xd1\x87"))) {
								const float clipTime = detail::RoundToTwoDecimals(std::clamp(m_Position - a, 0.f, b - a));
                                const float tolerance = (b - a) * NotifyWidth / std::max(ItemSize.x, 1.f);
                                auto& data = Track.second[i].Notifies;
                                auto related = data.end();
                                for (auto it = data.begin(); it != data.end(); ++it)
                                {
                                    if (std::abs(it->first - clipTime) <= tolerance &&
                                        (related == data.end() || std::abs(it->first - clipTime) < std::abs(related->first - clipTime)))
                                        related = it;
                                }
                                if (related != data.end() && related->first != clipTime)
                                {
                                    data[clipTime] = related->second;
                                    data.erase(related);
                                }
                                m_currentNotify = &data[clipTime];
							}
							ImGui::PopID();
						}
						ImGui::Separator();
						ImGui::TreePop();
					}
					ImGui::PopID();
				}
				if (NotifyData.NotifyTracks.contains(ToRemove)) {
					if (ToRemove2 < 0) {
						NotifyData.NotifyTracks.erase(ToRemove);
					}
					else {
						NotifyData.NotifyTracks[ToRemove].erase(NotifyData.NotifyTracks[ToRemove].begin() + ToRemove2);
					}
				}
				ImGui::TreePop();
			}
		}
		ImGui::PopStyleVar();
	
		if (m_currentNotify) {
			ImGui::Text(NetAnomaly::Label("External ref", "\xd0\x92\xd0\xbd\xd0\xb5\xd1\x88\xd0\xbd\xd1\x8f\xd1\x8f \xd1\x81\xd1\x81\xd1\x8b\xd0\xbb\xd0\xba\xd0\xb0"));
			ImGui::SameLine(150);
			auto InputTextLambda = [&](const char* label, shared_str& str)
			{
				char buff[64] = {};
				if (str.size()) {
					std::snprintf(buff, sizeof(buff), "%s", str.c_str());
				}
				ImGui::InputText(label, buff, 64);
				str = buff;
			};
			InputTextLambda("ExternalRef", m_currentNotify->ExternalRef);
		}
	}
	ImGui::End();
}

inline bool interval_comparer(const motion_marks::interval& i1, const motion_marks::interval& i2)
{
	return (i1.first < i2.first);
}
void UIKeyForm::SetMark(int id, int action)
{
	if (!m_currentEditMotion)
		return;

	if (id < 0 || size_t(id) >= m_currentEditMotion->marks.size())
		return;

	motion_marks& M = m_currentEditMotion->marks[id];
	float a, b, c;
	ATools->GetStatTime(a, b, c);
	float cur_time = (m_AutoChange ? c : m_Position) - a;
	if (!std::isfinite(cur_time) || b <= a)
		return;
	cur_time = std::clamp(cur_time, 0.f, b - a);

	motion_marks::ITERATOR it = M.intervals.begin();
	motion_marks::ITERATOR it_e = M.intervals.end();

	if (action == 3)
	{ //del current

		for (; it != it_e; ++it)
		{
			motion_marks::interval& iv = *it;
			if (iv.first<cur_time && iv.second>cur_time)
			{
				M.intervals.erase(it);
				break;
			}
		}
	}
	else if (action == 2)
	{//up
		for (; it != it_e; ++it)
		{
			motion_marks::interval& iv = *it;
			if (iv.first<cur_time && iv.second>cur_time)
			{
				iv.second = cur_time;
				break;
			}
		}
	}
	else if (action == 1)
	{//down
		for (; it != it_e; ++it)
		{
			motion_marks::interval& iv = *it;
			if (iv.first<cur_time && iv.second>cur_time)
			{
				iv.first = cur_time;
				break;
			}
		}
		if (it == it_e)
		{//insert new
			M.intervals.push_back(motion_marks::interval(cur_time, b - a));
		}
	}

	std::sort(M.intervals.begin(), M.intervals.end(), interval_comparer);
}

void UIKeyForm::DrawNotify()
{
	std::memset(m_TempForPlotHistogram.data(), 0, sizeof(float) * m_TempForPlotHistogram.size());

	if (!m_currentEditMotion)
		return;

	float a, b, c;
	ATools->GetStatTime(a, b, c);
	float motion_length = b - a;

	if (motion_length == 0)
		return;

	float k_len = m_TempForPlotHistogram.size() / motion_length;
	for (auto& bone : m_currentEditMotion->notify.NotifyTracks)
	{
        for (auto& pair : bone.second)
        {
            for (auto [Time, Notify] : pair.Notifies)
            {
	            float Key = Time * k_len;

            	for (int KeyStart = std::max(int(Key) - NotifyWidth, 0);
            		KeyStart < std::min(int(Key) + NotifyWidth + 1, (int)m_TempForPlotHistogram.size());
            		KeyStart++)
            	{
            		if (KeyStart < 0)
            			continue;

            		m_TempForPlotHistogram[KeyStart] = 1;
            	}
            }
        }
	}
}

void UIKeyForm::DrawNotify(const NotifyTracksType::value_type& elem) {

	std::memset(m_TempForPlotHistogram.data(), 0, sizeof(float) * m_TempForPlotHistogram.size());

	float a, b, c;
	ATools->GetStatTime(a, b, c);
	float motion_length = b - a;

	if (motion_length == 0)
		return;

	float k_len = m_TempForPlotHistogram.size() / motion_length;
	for (auto& pair : elem.second) {
		for (auto [Time, Notify] : pair.Notifies)
		{
			float Key = Time * k_len;

			for (int i = std::max(int(Key) - NotifyWidth, 0);
				i < std::min(int(Key) + NotifyWidth + 1, (int)m_TempForPlotHistogram.size());
				++i) {
				m_TempForPlotHistogram[i] = 1;
			}

		}
	}
}

void UIKeyForm::DrawNotify(const NotifyTrack& elem) {
	std::memset(m_TempForPlotHistogram.data(), 0, sizeof(float) * m_TempForPlotHistogram.size());

	float a, b, c;
	ATools->GetStatTime(a, b, c);
	float motion_length = b - a;

	if (motion_length == 0)
		return;

	float k_len = m_TempForPlotHistogram.size() / motion_length;
	for (auto [Time, Notify] : elem.Notifies)
	{
		float Key = Time * k_len;

		for (int i = std::max(int(Key) - NotifyWidth, 0);
			i < std::min(int(Key) + NotifyWidth + 1, (int)m_TempForPlotHistogram.size());
			++i) {
			m_TempForPlotHistogram[i] = 1;
		}
	}
}

