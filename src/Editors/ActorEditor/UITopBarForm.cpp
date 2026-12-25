#include "stdafx.h"
#include "../Studio/Language.h"
#include "UITopBarForm.h"
#include "../Studio/CommandBar.h"

UITopBarForm::UITopBarForm()
{
    m_Simulate  = false;
}

UITopBarForm::~UITopBarForm() {}

void UITopBarForm::Draw()
{
	using namespace NetAnomaly;
	CommandBar Bar;
	if (Bar.Action("New", ICON_FA_FILE, NetAnomaly::Label("New", "\xd0\xa1\xd0\xbe\xd0\xb7\xd0\xb4\xd0\xb0\xd1\x82\xd1\x8c")))
	{
		ClickNew();
	}
	if (Bar.Action("Open", ICON_FA_FOLDER_OPEN, NetAnomaly::Label("Open", "\xd0\x9e\xd1\x82\xd0\xba\xd1\x80\xd1\x8b\xd1\x82\xd1\x8c"), true))
	{
		ClickOpen();
	}
	if (Bar.Action("Save", ICON_FA_FLOPPY_DISK, NetAnomaly::Label("Save", "\xd0\xa1\xd0\xbe\xd1\x85\xd1\x80\xd0\xb0\xd0\xbd\xd0\xb8\xd1\x82\xd1\x8c"), true))
	{
		ClickSave();
	}
	if (Bar.Action("Import", ICON_FA_FILE_IMPORT, NetAnomaly::Label("Import", "\xd0\x98\xd0\xbc\xd0\xbf\xd0\xbe\xd1\x80\xd1\x82"), true))
	{
		extern void ShowModelImport();
		ShowModelImport();
	}
	Bar.Separate();
	if (Bar.Action("Undo", ICON_FA_ROTATE_LEFT, NetAnomaly::Label("Undo", "\xd0\x9e\xd1\x82\xd0\xbc\xd0\xb5\xd0\xbd\xd0\xb0")))
	{
		ClickUndo();
	}
	if (Bar.Action("Redo", ICON_FA_ROTATE_RIGHT, NetAnomaly::Label("Redo", "\xd0\x9f\xd0\xbe\xd0\xb2\xd1\x82\xd0\xbe\xd1\x80")))
	{
		ClickRedo();
	}
	Bar.Separate();
	if (Bar.Action("Simulation", ICON_FA_PLAY, NetAnomaly::Label("Simulate", "\xd0\xa1\xd0\xb8\xd0\xbc\xd1\x83\xd0\xbb\xd1\x8f\xd1\x86\xd0\xb8\xd1\x8f"), true, m_Simulate))
	{
		m_Simulate = !m_Simulate;
		if (ATools->IsPhysics())
		{
			ATools->PhysicsSimulate();
		}
		else
		{
			ATools->PhysicsStopSimulate();
		}
	}
	Bar.Separate();
	if (Bar.Action("Data", ICON_FA_BOX_ARCHIVE, NetAnomaly::Label("Open gamedata", "\xd0\x9e\xd1\x82\xd0\xba\xd1\x80\xd1\x8b\xd1\x82\xd1\x8c gamedata")))
	{
		ClickOpenGameData();
	}
	if (Bar.Action("Preferences", ICON_FA_SLIDERS, NetAnomaly::Label("Preferences", "\xd0\x9d\xd0\xb0\xd1\x81\xd1\x82\xd1\x80\xd0\xbe\xd0\xb9\xd0\xba\xd0\xb8")))
	{
		ClickPreferences();
	}
}

void UITopBarForm::ClickUndo()
{
    ExecCommand(COMMAND_UNDO);
}

void UITopBarForm::ClickRedo()
{
    ExecCommand(COMMAND_REDO);
}

void UITopBarForm::ClickNew()
{
    ExecCommand(COMMAND_CLEAR);
}

void UITopBarForm::ClickOpen()
{
    ExecCommand(COMMAND_LOAD);
}

void UITopBarForm::ClickSave()
{
    ExecCommand(COMMAND_SAVE, xr_string(ATools->m_LastFileName.c_str()));
}

void UITopBarForm::ClickOpenGameData()
{
    string_path GameDataPath;
    FS.update_path(GameDataPath, "$game_data$", "");
    ShellExecuteA(NULL, "open", GameDataPath, NULL, NULL, SW_SHOWDEFAULT);
}

void UITopBarForm::ClickPreferences()
{
    ExecCommand(COMMAND_EDITOR_PREF);
}
