#pragma once
class UITopBarForm :
    public IEditorWnd
{
public:
    UITopBarForm();
    virtual ~UITopBarForm();
    virtual void Draw();

private:
    bool m_Simulate;

    void ClickUndo();
    void ClickRedo();

    void ClickNew();
    void ClickOpen();
    void ClickSave();

    void ClickOpenGameData();

    void ClickPreferences();
};
