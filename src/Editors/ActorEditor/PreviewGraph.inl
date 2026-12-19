#pragma once
#include "../xrEUI/ImNodeEditor/imnodes.h"
#include <fstream>
#include <filesystem>
#include <iomanip>

// Project-local preview only. No script execution or game-side bindings.
class PreviewGraph
{
	ImNodesContext* Context = nullptr;
	ImVec2 EventPos{36, 24};
	ImVec2 PlayerPos{306, 24};
	bool Place = true;
	bool Linked = false;
	bool Dirty = false;
	xr_string Clip;
	const char* Status = "";

public:
	bool Visible = false;

	~PreviewGraph()
	{
		if (Context)
		{
			ImNodes::DestroyContext(Context);
		}
	}

	bool Save(const char* Path) const
	{
		namespace File = std::filesystem;
		const File::path Temp = File::path(Path).concat(".tmp");
		std::error_code Error;
		if (File::exists(Temp, Error) || Error)
		{
			return false;
		}
		std::ofstream Out(Temp, std::ios::binary);
		Out << "NA_PREVIEW_1 " << Linked << ' ' << std::quoted(Clip.c_str()) << ' '
			<< EventPos.x << ' ' << EventPos.y << ' ' << PlayerPos.x << ' ' << PlayerPos.y << '\n';
		Out.close();
		if (Out)
		{
			File::rename(Temp, Path, Error);
			if (!Error)
			{
				return true;
			}
		}
		File::remove(Temp, Error);
		return false;
	}

	bool Load(const char* Path)
	{
		std::error_code Error;
		if (std::filesystem::file_size(Path, Error) > 4096 || Error)
		{
			return false;
		}
		std::ifstream In(Path, std::ios::binary);
		std::string Version, Name;
		bool Connected = false;
		ImVec2 A, B;
		if (!(In >> Version >> Connected >> std::quoted(Name) >> A.x >> A.y >> B.x >> B.y) ||
			Version != "NA_PREVIEW_1" || Name.size() > 255 || Name.find('\0') != std::string::npos ||
			!std::isfinite(A.x) || !std::isfinite(A.y) || !std::isfinite(B.x) || !std::isfinite(B.y))
		{
			return false;
		}
		In >> std::ws;
		if (!In.eof())
		{
			return false;
		}
		Clip = Name.c_str();
		Linked = Connected;
		EventPos = A;
		PlayerPos = B;
		Place = true;
		Dirty = false;
		return true;
	}

	bool Trigger(CEditableObject& Object)
	{
		if (!Linked || Clip.empty())
		{
			return false;
		}
		auto* Motion = Object.FindSMotionByName(Clip.c_str());
		if (!Motion)
		{
			return false;
		}
		ATools->StopMotion();
		Object.SetActiveSMotion(Motion);
		if (ATools->GetCurrentMotion() == Motion)
		{
			ATools->PlayMotion();
		}
		else
		{
			ATools->SetCurrentMotion(Motion->Name(), 0);
		}
		UI->RedrawScene();
		return ATools->GetCurrentMotion() == Motion;
	}

	bool Check(CEditableObject& Object)
	{
		const char* Path = "import/edited.nagraph";
		std::error_code Error;
		if (std::filesystem::exists(Path, Error) || Error)
		{
			return false;
		}
		Clip = "studio_pose";
		Linked = false;
		if (Trigger(Object))
		{
			return false;
		}
		Linked = true;
		if (!Save(Path))
		{
			return false;
		}
		Clip.clear();
		Linked = false;
		return Load(Path) && Trigger(Object);
	}

	void Draw(CEditableObject& Object, bool& Follow)
	{
		using NetAnomaly::Label;
		const char* Path = "preview.nagraph";
		if (ImGui::Button(Label("Fire event", "\xd0\x92\xd1\x8b\xd0\xb7\xd0\xb2\xd0\xb0\xd1\x82\xd1\x8c \xd1\x81\xd0\xbe\xd0\xb1\xd1\x8b\xd1\x82\xd0\xb8\xd0\xb5")))
		{
			if (Trigger(Object))
			{
				Status = Label("Playing", "\xd0\x92\xd0\xbe\xd1\x81\xd0\xbf\xd1\x80\xd0\xbe\xd0\xb8\xd0\xb7\xd0\xb2\xd0\xb5\xd0\xb4\xd0\xb5\xd0\xbd\xd0\xb8\xd0\xb5");
				Follow = true;
			}
			else
			{
				Status = Label("Connect nodes and select an existing clip", "\xd0\xa1\xd0\xbe\xd0\xb5\xd0\xb4\xd0\xb8\xd0\xbd\xd0\xb8\xd1\x82\xd0\xb5 \xd1\x83\xd0\xb7\xd0\xbb\xd1\x8b \xd0\xb8 \xd0\xb2\xd1\x8b\xd0\xb1\xd0\xb5\xd1\x80\xd0\xb8\xd1\x82\xd0\xb5 \xd0\xb4\xd0\xbe\xd1\x81\xd1\x82\xd1\x83\xd0\xbf\xd0\xbd\xd1\x8b\xd0\xb9 \xd0\xba\xd0\xbb\xd0\xb8\xd0\xbf");
			}
		}
		ImGui::SameLine();
		if (ImGui::Button(Linked ? Label("Disconnect", "\xd0\xa0\xd0\xb0\xd0\xb7\xd0\xbe\xd1\x80\xd0\xb2\xd0\xb0\xd1\x82\xd1\x8c \xd1\x81\xd0\xb2\xd1\x8f\xd0\xb7\xd1\x8c") : Label("Connect", "\xd0\xa1\xd0\xbe\xd0\xb5\xd0\xb4\xd0\xb8\xd0\xbd\xd0\xb8\xd1\x82\xd1\x8c")))
		{
			Linked = !Linked;
			Dirty = true;
			Status = "";
		}
		ImGui::SameLine();
		if (ImGui::Button(Label("Save graph", "\xd0\xa1\xd0\xbe\xd1\x85\xd1\x80\xd0\xb0\xd0\xbd\xd0\xb8\xd1\x82\xd1\x8c \xd0\xb3\xd1\x80\xd0\xb0\xd1\x84")))
		{
			if (Save(Path))
			{
				Status = Label("Saved preview.nagraph", "\xd0\xa1\xd0\xbe\xd1\x85\xd1\x80\xd0\xb0\xd0\xbd\xd1\x91\xd0\xbd preview.nagraph");
				Dirty = false;
			}
			else
			{
				Status = Label("Cannot write preview.nagraph", "\xd0\x9e\xd1\x88\xd0\xb8\xd0\xb1\xd0\xba\xd0\xb0 \xd0\xb7\xd0\xb0\xd0\xbf\xd0\xb8\xd1\x81\xd0\xb8 preview.nagraph");
			}
		}
		ImGui::SameLine();
		if (ImGui::Button(Label("Load graph", "\xd0\x97\xd0\xb0\xd0\xb3\xd1\x80\xd1\x83\xd0\xb7\xd0\xb8\xd1\x82\xd1\x8c \xd0\xb3\xd1\x80\xd0\xb0\xd1\x84")))
		{
			if (!Dirty || ELog.DlgMsg(mtConfirmation, TMsgDlgButtons() | mbYes | mbNo, Label("Discard graph edits?", "\xd0\x9e\xd1\x82\xd0\xbc\xd0\xb5\xd0\xbd\xd0\xb8\xd1\x82\xd1\x8c \xd0\xb8\xd0\xb7\xd0\xbc\xd0\xb5\xd0\xbd\xd0\xb5\xd0\xbd\xd0\xb8\xd1\x8f \xd0\xb3\xd1\x80\xd0\xb0\xd1\x84\xd0\xb0?")) == mrYes)
			{
				Status = Load(Path) ? Label("Loaded", "\xd0\x97\xd0\xb0\xd0\xb3\xd1\x80\xd1\x83\xd0\xb6\xd0\xb5\xd0\xbd\xd0\xbe") : Label("Missing or invalid preview.nagraph", "\xd0\xa4\xd0\xb0\xd0\xb9\xd0\xbb preview.nagraph \xd0\xbe\xd1\x82\xd1\x81\xd1\x83\xd1\x82\xd1\x81\xd1\x82\xd0\xb2\xd1\x83\xd0\xb5\xd1\x82 \xd0\xb8\xd0\xbb\xd0\xb8 \xd0\xbf\xd0\xbe\xd0\xb2\xd1\x80\xd0\xb5\xd0\xb6\xd0\xb4\xd1\x91\xd0\xbd");
			}
		}
		ImGui::SameLine();
		if (ImGui::Button(Label("Frame nodes", "\xd0\x92 \xd0\xba\xd0\xb0\xd0\xb4\xd1\x80")))
		{
			EventPos = ImVec2(36, 24);
			PlayerPos = ImVec2(306, 24);
			Place = Dirty = true;
		}
		ImGui::SameLine();
		ImGui::TextDisabled("%s%s", Dirty ? "* " : "", Status);

		auto* Previous = ImNodes::GetCurrentContext();
		if (!Context)
		{
			Context = ImNodes::CreateContext();
		}
		ImNodes::SetCurrentContext(Context);
		if (Place)
		{
			ImNodes::EditorContextResetPanning(ImVec2(0, 0));
			ImNodes::SetNodeGridSpacePos(1, EventPos);
			ImNodes::SetNodeGridSpacePos(2, PlayerPos);
			Place = false;
		}
		ImNodes::PushColorStyle(ImNodesCol_Link, IM_COL32(239, 184, 98, 255));
		ImNodes::PushColorStyle(ImNodesCol_TitleBar, IM_COL32(89, 68, 42, 255));
		ImNodes::BeginNodeEditor();
		ImNodes::BeginNode(1);
		ImNodes::BeginNodeTitleBar();
		ImGui::TextUnformatted(Label("Preview event", "\xd0\xa1\xd0\xbe\xd0\xb1\xd1\x8b\xd1\x82\xd0\xb8\xd0\xb5 \xd0\xbf\xd1\x80\xd0\xb5\xd0\xb2\xd1\x8c\xd1\x8e"));
		ImNodes::EndNodeTitleBar();
		ImNodes::BeginOutputAttribute(11);
		ImGui::TextUnformatted(Label("On trigger", "\xd0\x9f\xd1\x80\xd0\xb8 \xd0\xb2\xd1\x8b\xd0\xb7\xd0\xbe\xd0\xb2\xd0\xb5"));
		ImNodes::EndOutputAttribute();
		ImNodes::EndNode();
		ImNodes::BeginNode(2);
		ImNodes::BeginNodeTitleBar();
		ImGui::TextUnformatted(Label("Play clip", "\xd0\x9f\xd1\x80\xd0\xbe\xd0\xb8\xd0\xb3\xd1\x80\xd0\xb0\xd1\x82\xd1\x8c \xd0\xba\xd0\xbb\xd0\xb8\xd0\xbf"));
		ImNodes::EndNodeTitleBar();
		ImNodes::BeginInputAttribute(21);
		ImGui::SetNextItemWidth(220);
		if (ImGui::BeginCombo("##clip", Clip.empty() ? Label("Choose clip", "\xd0\x92\xd1\x8b\xd0\xb1\xd0\xb5\xd1\x80\xd0\xb8\xd1\x82\xd0\xb5 \xd0\xba\xd0\xbb\xd0\xb8\xd0\xbf") : Clip.c_str()))
		{
			for (auto* Motion : Object.SMotions())
			{
				if (ImGui::Selectable(Motion->Name(), Clip == Motion->Name()))
				{
					Clip = Motion->Name();
					Dirty = true;
					Status = "";
				}
			}
			ImGui::EndCombo();
		}
		ImNodes::EndInputAttribute();
		ImNodes::EndNode();
		if (Linked)
		{
			ImNodes::Link(100, 11, 21);
		}
		ImNodes::EndNodeEditor();
		ImNodes::PopColorStyle();
		ImNodes::PopColorStyle();
		int Start = 0, End = 0;
		if (ImNodes::IsLinkCreated(&Start, &End) && ((Start == 11 && End == 21) || (Start == 21 && End == 11)))
		{
			Linked = Dirty = true;
			Status = "";
		}
		const auto A = ImNodes::GetNodeGridSpacePos(1);
		const auto B = ImNodes::GetNodeGridSpacePos(2);
		Dirty |= A.x != EventPos.x || A.y != EventPos.y || B.x != PlayerPos.x || B.y != PlayerPos.y;
		EventPos = A;
		PlayerPos = B;
		ImNodes::SetCurrentContext(Previous);
	}
};
