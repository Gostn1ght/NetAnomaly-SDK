#pragma once

class UILeftBarForm :
    public IEditorWnd
{
public:
    enum class Pane : u8 { Classes, Actions, Items, Snap, Properties, World, Placed, Log, None };
    static constexpr int PaneBit(Pane pane)
    {
        return pane == Pane::None ? 0 : (1 << static_cast<int>(pane));
    }

    UILeftBarForm();
    virtual ~UILeftBarForm();
    virtual void Draw();
    void DrawObjectTool(ImVec2& windowPadding, float panelPadding, ImVec2& itemSpacing);
    bool HasPane(Pane pane) const;
    void SetPane(Pane pane, bool shown);
    IC bool IsSnapListMode() const { return m_SnapListMode; }
    IC bool IsUseSnapList() const { return bDrawSnapListObjects; }
    IC bool IsShowSnapList() const { return HasPane(Pane::Snap); }
    IC void ShowSnapList(bool shown) { SetPane(Pane::Snap, shown); }

private:
    bool bDrawSnapListObjects;
    bool m_SnapListMode;
    int m_SnapItem_Current;
    bool m_DockInitialized = false;
    bool m_SeparateInspector = false;
    bool m_FocusRequest = false;
    Pane m_Request = Pane::None;
};
