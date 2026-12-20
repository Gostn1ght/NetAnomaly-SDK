#include "stdafx.h"
#include "UITopBarForm.h"
#include "../Studio/CommandBar.h"

UITopBarForm::UITopBarForm()
{
    m_timeUndo  = 0;
    m_timeRedo  = 0;

    m_tReload   = EDevice->Resources->_CreateTexture("ed\\bar\\reload_configs");
}

UITopBarForm::~UITopBarForm() {}

void UITopBarForm::Draw()
{
	using namespace NetAnomaly;
	CommandBar Bar;
	if (Bar.Action("Save", ICON_FA_FLOPPY_DISK, NetAnomaly::Label("Save", "\xd0\xa1\xd0\xbe\xd1\x85\xd1\x80\xd0\xb0\xd0\xbd\xd0\xb8\xd1\x82\xd1\x8c"), true))
	{
		ClickSave();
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
	if (Bar.Action("Reload", ICON_FA_ARROWS_ROTATE, NetAnomaly::Label("Reload .xr", "\xd0\x9f\xd0\xb5\xd1\x80\xd0\xb5\xd1\x87\xd0\xb8\xd1\x82\xd0\xb0\xd1\x82\xd1\x8c .xr"), true))
	{
		ClickReload();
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

void UITopBarForm::ClickSave()
{
    ExecCommand(COMMAND_SAVE);
}
void UITopBarForm::ClickReload()
{
    ExecCommand(COMMAND_LOAD);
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
