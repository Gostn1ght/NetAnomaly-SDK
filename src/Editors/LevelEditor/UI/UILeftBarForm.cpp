#include "stdafx.h"
#include "IconsFontAwesome6.h"
#include "../Editor/Utils/ContentView.h"
#include <imgui_internal.h>
#include "../xrECore/Editor/UILogForm.h"
#include <algorithm>
#pragma execution_character_set("utf-8")

namespace
{
    constexpr char SceneWindow[] = "Сцена###lzSceneTools";
    using Pane = UILeftBarForm::Pane;
    struct PaneLabel { Pane Value; const char* Title; const char* Tab; };
    constexpr PaneLabel Panes[] = {
        { Pane::Classes, "Классы", "Классы###classes" },
        { Pane::Actions, "Действия", "Действия###actions" },
        { Pane::Items, "Список ассетов класса", "Список###items" },
        { Pane::Snap, "Привязка", "Привязка###snap" },
        { Pane::Properties, "Свойства объекта", "Свойства###prop" },
        { Pane::World, "Свойства мира", "Мир###world" },
        { Pane::Placed, "Объекты на карте", "На карте###placed" },
        { Pane::Log, "Журнал", "Журнал###log" },
    };

    Pane FirstEnabled(int mask)
    {
        for (const PaneLabel& entry : Panes)
            if (mask & UILeftBarForm::PaneBit(entry.Value))
                return entry.Value;
        return Pane::None;
    }

    bool PrepareSceneDock(bool& initialized)
    {
        if (initialized)
            return true;
        // The Project workspace creates the bottom split first. Only split
        // the central view above it, including when migrating an old layout.
        // Leave deliberately moved/docked versions of the new pane alone.
        if (ImGui::FindWindowSettingsByID(ImHashStr(SceneWindow)))
        {
            initialized = true;
            return true;
        }

        ImGuiWindow* host = ImGui::FindWindowByName("MyDockspace");
        if (!host || !ImGui::FindWindowSettingsByID(ImHashStr("###lzBottomWorkspace")))
            return false;

        const ImGuiID root = host->GetID("MyDockspace");
        ImGuiDockNode* center = ImGui::DockBuilderGetCentralNode(root);
        if (!center || !center->IsLeafNode() || center->Size.x < 1.f)
            return false;

        ImGuiID tools = 0;
        const float width = GUIManager->ScaleByDpi(265.f);
        if (center->Size.x >= GUIManager->ScaleByDpi(525.f))
        {
            const float ratio = std::clamp(width / center->Size.x, .17f, .37f);
            ImGui::DockBuilderSplitNode(center->ID, ImGuiDir_Left, ratio, &tools, nullptr);
        }
        else
        {
            // On a very narrow display use a dock tab, not a floating window
            // over the scene. The bottom project panel is still separate.
            tools = center->ID;
        }
        if (!tools)
            return false;

        ImGui::DockBuilderDockWindow(SceneWindow, tools);
        ImGui::DockBuilderFinish(root);
        ImGui::SetNextWindowDockID(tools, ImGuiCond_Always);

        // A missing new pane also identifies pre-sidebar user profiles.
        // Console preferences can opt in again after this one-time migration.
        psDeviceFlags.set(rsStatistic, false);
        initialized = true;
        Msg("* [Workspace] scene tools grouped; left dock 0x%08X, statistics off on first use", tools);
        return true;
    }

    struct ToolRow
    {
        ObjClassID Class;
        const char* Label;
    };

    void DrawClass(const ToolRow& row)
    {
        auto* tool = Scene->GetTool(row.Class);
        if (!tool)
            return;

        ImGui::PushID(static_cast<int>(row.Class));
        ImGui::BeginDisabled(!tool->IsEnabled());

        const bool visible = tool->IsVisible();
        if (ImGui::SmallButton(visible ? ICON_FA_EYE : ICON_FA_EYE_SLASH))
        {
            tool->m_EditFlags.set(ESceneToolBase::flVisible, !visible);
            UI->RedrawScene();
        }
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("%s", visible ? "Скрыть объекты этого класса" : "Показать объекты этого класса");

        ImGui::SameLine();
        const bool active = LTools->GetTarget() == row.Class;
        if (ImGui::Selectable(row.Label, active))
            ExecCommand(COMMAND_CHANGE_TARGET, active ? OBJCLASS_DUMMY : row.Class);

        ImGui::EndDisabled();
        ImGui::PopID();
    }

    void DrawClasses()
    {
        const ToolRow main[] = {
            { OBJCLASS_SCENEOBJECT, "Объекты" },
            { OBJCLASS_TERRAIN, "Террейн" },
            { OBJCLASS_DO, "Трава и детали" },
            { OBJCLASS_LIGHT, "Свет" },
            { OBJCLASS_SPAWNPOINT, "Спавны" },
            { OBJCLASS_WAY, "Маршруты" },
            { OBJCLASS_GROUP, "Группы" },
        };
        for (const auto& row : main)
            DrawClass(row);

        if (ImGui::CollapsingHeader("Звук и эффекты"))
        {
            const ToolRow rows[] = {
                { OBJCLASS_SOUND_SRC, "Источники звука" },
                { OBJCLASS_SOUND_ENV, "Звуковое окружение" },
                { OBJCLASS_PS, "Частицы" },
                { OBJCLASS_GLOW, "Свечение" },
                { OBJCLASS_FOG_VOL, "Туман" },
                { OBJCLASS_PUDDLES, "Лужи" },
            };
            for (const auto& row : rows)
                DrawClass(row);
        }
        if (ImGui::CollapsingHeader("Сборка и навигация"))
        {
            const ToolRow rows[] = {
                { OBJCLASS_SHAPE, "Формы" },
                { OBJCLASS_AIMAP, "Навигация ИИ" },
                { OBJCLASS_SECTOR, "Секторы" },
                { OBJCLASS_PORTAL, "Порталы" },
                { OBJCLASS_WM, "Декали" },
            };
            for (const auto& row : rows)
                DrawClass(row);
        }
    }

    void DrawSnap(bool& useList, bool& snapEdit, int& selection)
    {
        if (ImGui::Checkbox("Привязываться к списку", &useList))
            static_cast<CLevelPreferences*>(EPrefs)->OpenSnapList = useList;
        ImGui::Checkbox("Менять список кликом (+/−)", &snapEdit);

        if (ImGui::BeginCombo("##snapCommands", "Действия со списком"))
        {
            if (ImGui::Selectable("Создать из выделенного"))
                ExecCommand(COMMAND_SET_SNAP_OBJECTS);
            if (ImGui::Selectable("Выделить объекты из списка"))
                ExecCommand(COMMAND_SELECT_SNAP_OBJECTS);
            ImGui::Separator();
            if (ImGui::Selectable("Добавить выделенное"))
                ExecCommand(COMMAND_ADD_SEL_SNAP_OBJECTS);
            if (ImGui::Selectable("Убрать выделенное"))
                ExecCommand(COMMAND_DEL_SEL_SNAP_OBJECTS);
            ImGui::EndCombo();
        }
        if (ImGui::Button("Очистить список"))
        {
            if (ELog.DlgMsg(mtConfirmation, mbYes | mbNo, "Are you sure to clear snap objects?") == mrYes)
                ExecCommand(COMMAND_CLEAR_SNAP_OBJECTS);
        }

        ImGui::Separator();
        ObjectList* list = Scene->GetSnapList(true);
        if (!list || list->empty())
        {
            ImGui::TextWrapped("Список пуст. Выдели объекты и добавь их через «Действия со списком».");
            selection = 0;
            return;
        }

        const int count = static_cast<int>(list->size());
        selection = std::clamp(selection, 0, count - 1);
        const int rows = std::max(2, static_cast<int>(ImGui::GetContentRegionAvail().y / ImGui::GetTextLineHeightWithSpacing()));
        ImGui::SetNextItemWidth(-1);
        ImGui::ListBox("##snapListContents", &selection,
            [](void* data, int index, const char** label) -> bool
            {
                auto i = static_cast<ObjectList*>(data)->begin();
                std::advance(i, index);
                *label = (*i)->GetName();
                return true;
            }, list, count, rows);
    }
}

UILeftBarForm::UILeftBarForm()
{
    auto* prefs = static_cast<CLevelPreferences*>(EPrefs);
    bDrawSnapListObjects = prefs->OpenSnapList;
    m_SnapListMode = false;
    m_SnapItem_Current = 0;
    if (prefs->SceneSidebarActive >= 0 && prefs->SceneSidebarActive < static_cast<int>(Pane::None))
        m_Request = static_cast<Pane>(prefs->SceneSidebarActive);
    if (!HasPane(m_Request))
        m_Request = FirstEnabled(prefs->SceneSidebarMask);
}

UILeftBarForm::~UILeftBarForm()
{
}

bool UILeftBarForm::HasPane(Pane pane) const
{
    const auto* prefs = static_cast<CLevelPreferences*>(EPrefs);
    return prefs && (prefs->SceneSidebarMask & PaneBit(pane)) != 0;
}

void UILeftBarForm::SetPane(Pane pane, bool shown)
{
    const int bit = PaneBit(pane);
    if (!bit)
        return;

    auto* prefs = static_cast<CLevelPreferences*>(EPrefs);
    if (shown)
    {
        prefs->SceneSidebarMask |= bit;
        prefs->SceneSidebarActive = static_cast<int>(pane);
        m_Request = pane;
        m_FocusRequest = true;
    }
    else
    {
        prefs->SceneSidebarMask &= ~bit;
        if (prefs->SceneSidebarActive == static_cast<int>(pane) || m_Request == pane)
        {
            m_Request = FirstEnabled(prefs->SceneSidebarMask);
            prefs->SceneSidebarActive = m_Request == Pane::None ? -1 : static_cast<int>(m_Request);
        }
    }

    // Only the sidebar UI state changes; snap rules and scene data are untouched.
    Msg("* [Workspace] sidebar panels=0x%02X changed=%d shown=%d", prefs->SceneSidebarMask, static_cast<int>(pane), int(shown));
}

void UILeftBarForm::Draw()
{
    if (!PrepareSceneDock(m_DockInitialized))
        return;

    if (m_FocusRequest)
    {
        ImGui::SetNextWindowFocus();
        m_FocusRequest = false;
    }

    auto* prefs = static_cast<CLevelPreferences*>(EPrefs);
    Pane dismiss = Pane::None;
    ImGui::SetNextWindowSize(ImVec2(GUIManager->ScaleByDpi(265.f), GUIManager->ScaleByDpi(400.f)), ImGuiCond_FirstUseEver);
    if (ImGui::Begin(SceneWindow, nullptr, ImGuiWindowFlags_NoCollapse))
    {
        if (ImGui::Button("+  Панель###addScenePane"))
            ImGui::OpenPopup("##addScenePanePicker");
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("%s", "Добавить панель в «Сцену»");

        if (ImGui::BeginPopup("##addScenePanePicker"))
        {
            bool available = false;
            for (const PaneLabel& entry : Panes)
            {
                if (HasPane(entry.Value))
                    continue;
                available = true;
                if (ImGui::MenuItem(entry.Title))
                    SetPane(entry.Value, true);
            }
            if (!available)
                ImGui::TextDisabled("Все панели уже добавлены");
            ImGui::EndPopup();
        }

        if (prefs->SceneSidebarMask == 0)
            ImGui::TextWrapped("Здесь пока пусто. Нажми «+», чтобы добавить нужную панель.");
        else if (ImGui::BeginTabBar("##sceneToolsTabs", ImGuiTabBarFlags_FittingPolicyScroll | ImGuiTabBarFlags_TabListPopupButton))
        {
            for (const PaneLabel& entry : Panes)
            {
                if (!HasPane(entry.Value))
                    continue;

                const auto flags = m_Request == entry.Value ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None;
                if (!ImGui::BeginTabItem(entry.Tab, nullptr, flags))
                    continue;
                prefs->SceneSidebarActive = static_cast<int>(entry.Value);
                if (m_Request == entry.Value)
                    m_Request = Pane::None;

                ImGui::PushID(static_cast<int>(entry.Value));
                if (ImGui::SmallButton("-##removeScenePane"))
                    dismiss = entry.Value;
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("%s", "Скрыть панель. Вернуть можно через «+».");
                ImGui::SameLine();
                ImGui::TextUnformatted(entry.Title);
                ImGui::Separator();

                // Do not run pane widgets on the frame where it was hidden.
                // Apply the removal after closing the active tab and its bar.
                if (dismiss != entry.Value)
                {
                    switch (entry.Value)
                    {
                    case Pane::Classes:
                        if (ImGui::BeginChild("##sceneClasses"))
                            DrawClasses();
                        ImGui::EndChild();
                        break;
                    case Pane::Actions:
                    {
                        ImVec2 padding = ImGui::GetStyle().WindowPadding;
                        ImVec2 spacing = ImGui::GetStyle().ItemSpacing;
                        DrawObjectTool(padding, XRay::ImGui::GetEditorSize(XRay::ImGui::EEditorSizes::PanelPadding), spacing);
                        break;
                    }
                    case Pane::Items:
                    {
                        auto* tool = LTools->GetToolForm();
                        if (auto* object = smart_cast<UIObjectTool*>(tool))
                            object->DrawObjectsList();
                        else if (auto* spawn = smart_cast<UISpawnTool*>(tool))
                            spawn->DrawObjectsList();
                        else if (auto* particles = smart_cast<UIParticlesTool*>(tool))
                            particles->DrawObjectsList();
                        else
                            ImGui::TextWrapped("У этого класса нет списка ассетов. Выбери «Объекты», «Спавны» или «Частицы».");
                        break;
                    }
                    case Pane::Snap:
                        if (ImGui::BeginChild("##sceneSnap"))
                            DrawSnap(bDrawSnapListObjects, m_SnapListMode, m_SnapItem_Current);
                        ImGui::EndChild();
                        break;
                    case Pane::Properties:
                        if (ImGui::BeginChild("##sceneObjectProperties"))
                        {
                            if (MainForm->GetPropertiesForm()->PropUpdateIsCompleted && LTools->GetProperties())
                                LTools->GetProperties()->Draw();
                            else
                                ImGui::TextDisabled("Обновляю свойства…");
                        }
                        ImGui::EndChild();
                        break;
                    case Pane::World:
                        if (ImGui::BeginChild("##sceneWorldProperties") && LTools->GetWorldProperties())
                            LTools->GetWorldProperties()->Draw();
                        ImGui::EndChild();
                        break;
                    case Pane::Placed:
                        if (Scene && Scene->valid() && !Scene->locked())
                            UIObjectList::DrawEmbedded();
                        else
                            ImGui::TextDisabled("Открой локацию, чтобы увидеть объекты.");
                        break;
                    case Pane::Log:
                        UILogForm::DrawEmbedded();
                        break;
                    case Pane::None:
                        break;
                    }
                }
                ImGui::PopID();
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
    }
    ImGui::End();
    if (dismiss != Pane::None)
        SetPane(dismiss, false);
}

void UILeftBarForm::DrawObjectTool(ImVec2& windowPadding, float panelPadding, ImVec2& itemSpacing)
{
    if (GContentView && ImGui::Button("Спавны в панели «Логика»", ImVec2(-1, 0)))
        GContentView->OpenLogicWorkspace();

    auto* tool = LTools->GetToolForm();
    if (!tool)
    {
        ImGui::TextWrapped("Выбери класс, чтобы открыть его инструменты.");
        return;
    }

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, windowPadding + ImVec2(panelPadding, panelPadding));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(itemSpacing.y, itemSpacing.y));
    if (ImGui::BeginChild("##sceneToolActions", ImVec2(0, 0), ImGuiChildFlags_AlwaysUseWindowPadding))
        tool->Draw();
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
}
