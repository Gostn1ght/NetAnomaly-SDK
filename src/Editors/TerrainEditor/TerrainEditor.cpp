// TerrainEditor.cpp : terrain sculpting and painting tool of the NetAnomaly SDK
//
#include "stdafx.h"
#include "../xrECore/Editor/SdkAssetOverlay.h"
#include "../../xrEngine/xr_input.h"

#include "../xrPlay/Splash.h"

int APIENTRY WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, char* pCmdLine, int nCmdShow)
{
	if (!SDL_Init(SDL_INIT_AUDIO | SDL_INIT_EVENTS))
	{
		Msg("! SDL_Init Error: %s", SDL_GetError());
		return 0;
	}

	splash::SetBackground(IDB_LE);
	std::jthread s(splash::Show);

	splash::SetProgressStatus(5, "Initializing Debugger");

	Debug._initialize(false);

	const char* FSName = "fs.ltx";
	const char* fsgame_ltx_name = "-fsltx ";
	string_path fsgame = "";

	if (strstr(pCmdLine, fsgame_ltx_name))
	{
		int sz = xr_strlen(fsgame_ltx_name);
		sscanf(strstr(pCmdLine, fsgame_ltx_name) + sz, "%[^ ] ", fsgame);
	}

	splash::SetProgressStatus(10, "Initializing COM Library");

	CoInitialize(nullptr);

	splash::SetProgressStatus(20, "Core Initialization");

	Core._initialize("Terrain", ELogCallback, 1, fsgame[0] ? fsgame : FSName);
	SdkAssetOverlay::Mount();

	psDeviceFlags.set(rsFullscreen, false);

	splash::SetProgressStatus(35, "Initializing Terrain Tools");
	Tools = new CTerrainTool();

	splash::SetProgressStatus(55, "Registering UI Commands");

	UI = new CTerrainMain();
	UI->RegisterCommands();

	splash::SetProgressStatus(75, "Creating Main UI Form");

	UIMainForm* MainForm = new UIMainForm();
	::MainForm = MainForm;
	UI->Push(MainForm, false);

	splash::SetProgressStatus(100, "Finalizing");
	splash::Close();

	const bool testTerrain = strstr(pCmdLine, "-qa_terrain") != nullptr;
	const bool testMaterial = !testTerrain && strstr(pCmdLine, "-qa_material") != nullptr;
	const bool materialDemo = !testTerrain && !testMaterial && strstr(pCmdLine,"-material_demo") != nullptr;
	int testResult = testTerrain ? TTools->TestTerrainBrushes() : testMaterial ? TTools->TestMaterialBrush() : 0;
	if (materialDemo && !TTools->OpenMaterialExample(true)) Msg("! Brush lab example not available");
	if (testMaterial)
	{
		Msg("* Brush QA data result: %d", testResult);
		xrLogger::FlushLog();
	}
	int warmup = 0;
	if (testTerrain)
	{
		Msg("* QA terrain result: %d", testResult);
		xrLogger::FlushLog();
	}
	bool NeedExit = testTerrain || (testMaterial && testResult != 0);
	while (!NeedExit)
	{
		SDL_Event Event;
		while (SDL_PollEvent(&Event))
		{
			switch (Event.type)
			{
			case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
			{
				SDL_WindowID MainWndID = SDL_GetWindowID(g_AppInfo.Window);
				if (Event.window.windowID == MainWndID && Tools->IfModified())
				{
					EPrefs->SaveConfig();
					NeedExit = true;
				}
				break;
			}
			case SDL_EVENT_WINDOW_RESIZED:
			{
				SDL_WindowID MainWndID = SDL_GetWindowID(g_AppInfo.Window);
				if (UI && REDevice && Event.window.windowID == MainWndID)
				{
					UI->Resize(Event.window.data1, Event.window.data2, true);
					EPrefs->SaveConfig();
				}
				break;
			}
			case SDL_EVENT_WINDOW_SHOWN:
			case SDL_EVENT_WINDOW_MOUSE_ENTER:
				Device.b_is_Active = true;
				break;
			case SDL_EVENT_WINDOW_HIDDEN:
			case SDL_EVENT_WINDOW_MOUSE_LEAVE:
				Device.b_is_Active = false;
				break;

			case SDL_EVENT_KEY_DOWN:
				if (UI)
				{
					UI->KeyDown(Event.key.scancode, UI->GetShiftState());
					UI->ApplyShortCutInput(Event.key.scancode);
				}
				break;
			case SDL_EVENT_KEY_UP:
				if (UI)
					UI->KeyUp(Event.key.scancode, UI->GetShiftState());
				break;

			case SDL_EVENT_MOUSE_MOTION:
				pInput->MouseMotion(Event.motion.xrel, Event.motion.yrel);
				break;
			case SDL_EVENT_MOUSE_WHEEL:
				pInput->MouseScroll(Event.wheel.y);
				break;

			case SDL_EVENT_MOUSE_BUTTON_DOWN:
			case SDL_EVENT_MOUSE_BUTTON_UP:
			{
				int mouse_button = 0;
				if (Event.button.button == SDL_BUTTON_LEFT) { mouse_button = 0; }
				if (Event.button.button == SDL_BUTTON_RIGHT) { mouse_button = 1; }
				if (Event.button.button == SDL_BUTTON_MIDDLE) { mouse_button = 2; }
				if (Event.type == SDL_EVENT_MOUSE_BUTTON_DOWN)
					pInput->MousePressed(mouse_button);
				else
					pInput->MouseReleased(mouse_button);
			}
			break;
			}

			if (!UI->ProcessEvent(&Event))
				break;
		}
		if (testMaterial || (materialDemo && warmup < 10)) UI->RedrawScene();
		MainForm->Frame();
		if (testMaterial && ++warmup >= 15)
		{
			testResult = !TTools->MaterialDrawn() ? 87 : !TTools->MaterialCaptured() ? 88 : 0;
			Msg("* Brush QA viewport: drawn=%i captured=%i result=%i", TTools->MaterialDrawn(), TTools->MaterialCaptured(), testResult);
			xrLogger::FlushLog();
			NeedExit = true;
		}
		if (materialDemo && warmup < 10 && ++warmup == 10)
		{
			Msg("* Brush lab viewport: materials=%i", TTools->MaterialDrawn());
			xrLogger::FlushLog();
		}
	}
	s.join();
	xr_delete(MainForm);
	Core._destroy();
	return testResult;
}

// Studio owns the SDL window, renderer and event loop for all workspaces.
extern "C" __declspec(dllexport) void WINAPI StudioWorkspace(int Phase)
{
	switch (Phase)
	{
	case 0:
		Tools = new CTerrainTool();
		UI = new CTerrainMain();
		UI->RegisterCommands();
		break;
	case 1:
		MainForm = new UIMainForm();
		UI->PushBegin(MainForm, false);
		break;
	case 2:
		UI->Remove(MainForm);
		xr_delete(MainForm);
		xr_delete(Tools);
		xr_delete(UI);
		break;
	}
}
