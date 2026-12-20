#pragma once
#include "../Studio/Session.h"
#include <imgui_internal.h>

namespace NetAnomaly
{
class StudioSession
{
	using Factory = void(WINAPI*)(int);
	struct Workspace
	{
		TUI* Interface = nullptr;
		CToolCustom* Tool = nullptr;
		CCustomPreferences* Preferences = nullptr;
		ECommandVec Commands;
		Factory Create = nullptr;
		Flags32 Flags = {};
		xr_string Layout;
		xr_string Ini;
	};
	Workspace Workspaces[5];
	bool Enabled = false;
	const char* OriginalIni = nullptr;

	bool Resolve(int Index)
	{
		if (!Index || Workspaces[Index].Create)
		{
			return true;
		}
		const wchar_t* Files[] = {L"", L"Studio.ActorEditor.dll", L"Studio.TerrainEditor.dll", L"Studio.ShaderEditor.dll", L"Studio.ParticlesEditor.dll"};
		wchar_t Path[MAX_PATH] = {};
		if (GetModuleFileNameW(nullptr, Path, MAX_PATH) >= MAX_PATH)
		{
			return false;
		}
		const auto Dll = std::filesystem::path(Path).parent_path() / Files[Index];
		const auto Module = LoadLibraryExW(Dll.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
		if (!Module)
		{
			return false;
		}
		Workspaces[Index].Create = reinterpret_cast<Factory>(GetProcAddress(Module, "StudioWorkspace"));
		return Workspaces[Index].Create != nullptr;
	}

	void Switch(int Index)
	{
		if (Index == Active || Index < 0 || Index >= 5)
		{
			return;
		}
		if (!Resolve(Index))
		{
			ELog.DlgMsg(mtError, "Studio workspace is missing or incompatible.");
			return;
		}
		Workspace& Previous = Workspaces[Active];
		Workspace& Next = Workspaces[Index];
		if (Active == 1)
		{
			Previous.Create(3);
		}
		Previous.Interface = UI;
		Previous.Tool = Tools;
		Previous.Preferences = EPrefs;
		Previous.Flags = psDeviceFlags;
		Previous.Layout = ImGui::SaveIniSettingsToMemory();
		if (ImGui::GetIO().IniFilename)
		{
			ImGui::SaveIniSettingsToDisk(ImGui::GetIO().IniFilename);
		}
		ImGui::ClearIniSettings();
		if (Index && Next.Ini.empty() && OriginalIni)
		{
			Next.Ini = xr_string(OriginalIni) + ".workspace" + xr_string::ToString(Index) + ".ini";
		}
		ImGui::GetIO().IniFilename = Index ? Next.Ini.c_str() : OriginalIni;
		if (!Next.Layout.empty())
		{
			ImGui::LoadIniSettingsFromMemory(Next.Layout.c_str(), Next.Layout.size());
		}
		else if (Index && !Next.Ini.empty())
		{
			ImGui::LoadIniSettingsFromDisk(Next.Ini.c_str());
		}
		UI->IR_Release();
		Previous.Commands.swap(GetEditorCommands());
		Active = Index;
		Guest = Index != 0;
		bIsLevelEditor = !Guest;
		const bool Fresh = !Next.Interface;
		if (Fresh)
		{
			Msg("* Studio create workspace %d", Index);
			xrLogger::FlushLog();
			Next.Create(0);
			Next.Interface = UI;
			Next.Tool = Tools;
			Next.Preferences = EPrefs;
			UI->InitWindowIcons();
			UI->CurrentView().m_Camera.Reset();
		}
		else
		{
			UI = Next.Interface;
			GUIManager = UI;
			Tools = Next.Tool;
			EPrefs = Next.Preferences;
			psDeviceFlags = Next.Flags;
			Next.Commands.swap(GetEditorCommands());
		}
		// Transfer the only set of render targets. Cameras and tool state stay with each document.
		TUI& From = *Previous.Interface;
		UI->SearchIcon = From.SearchIcon;
		std::swap(UI->RT, From.RT);
		std::swap(UI->RTCopy, From.RTCopy);
		std::swap(UI->RTNormal, From.RTNormal);
		std::swap(UI->RTPostion, From.RTPostion);
		std::swap(UI->RTDiffuse, From.RTDiffuse);
		std::swap(UI->ZB, From.ZB);
		std::swap(UI->Views[0].RTFreez, From.Views[0].RTFreez);
		UI->Views[0].RTSize = From.Views[0].RTSize;
		UI->IR_Capture();
		if (Fresh)
		{
			Msg("* Studio mount workspace %d", Index);
			xrLogger::FlushLog();
			Next.Create(1);
		}
		const char* Titles[] = {"Level", "Models & Animation", "Terrain", "Materials", "Particles"};
		xr_string Title = xr_string("NetAnomaly Studio  |  ") + Titles[Index];
		SDL_SetWindowTitle(g_AppInfo.Window, Title.c_str());
		UI->RedrawScene();
		Msg("* Studio workspace %d window=%p device=%p tools=%p", Index, g_AppInfo.Window, EDevice, Tools);
		xrLogger::FlushLog();
	}

public:
	void Begin()
	{
		Enabled = true;
		Active = 0;
		OriginalIni = ImGui::GetIO().IniFilename;
		SDL_SetWindowTitle(g_AppInfo.Window, "NetAnomaly Studio  |  Level");
	}
	void Frame()
	{
		if (!Enabled || Requested < 0 || UI->IsPlayInEditor() || UI->IsLoading ||
			ImGui::IsMouseDown(0) || ImGui::IsMouseDown(1) || ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup))
		{
			return;
		}
		LUI->LoaderEvent.wait();
		const int Index = Requested;
		Requested = -1;
		Switch(Index);
	}
	bool Close()
	{
		if (!Enabled)
		{
			return true;
		}
		const int Start = Active;
		for (int Index = 4; Index >= 0; --Index)
		{
			if (Index != Active && !Workspaces[Index].Interface)
			{
				continue;
			}
			Switch(Index);
			if (Tools->IsModified() && !(Index ? Tools->IfModified() : Scene->IfModified()))
			{
				Switch(Start);
				return false;
			}
		}
		for (int Index = 4; Index > 0; --Index)
		{
			if (Workspaces[Index].Interface)
			{
				auto Destroy = Workspaces[Index].Create;
				TUI* Host = UI;
				auto* HostTools = Tools;
				auto* HostPreferences = EPrefs;
				ECommandVec Commands;
				Commands.swap(GetEditorCommands());
				auto& Slot = Workspaces[Index];
				Slot.Commands.swap(GetEditorCommands());
				GUIManager = UI = Slot.Interface;
				Tools = Slot.Tool;
				EPrefs = Slot.Preferences;
				Guest = true;
				bIsLevelEditor = false;
				Destroy(2);
				Guest = false;
				bIsLevelEditor = true;
				GUIManager = UI = Host;
				Tools = HostTools;
				EPrefs = HostPreferences;
				Commands.swap(GetEditorCommands());
				Slot.Interface = nullptr;
			}
		}
		Active = -1;
		Enabled = false;
		return true;
	}
};
}
