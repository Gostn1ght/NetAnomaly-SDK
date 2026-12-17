#include "stdafx.h"
#include "SpawnPalette.h"
#pragma execution_character_set("utf-8")

#include "../../../../xrServerEntities/clsid_game.h"
#include "../../../../xrServerEntities/LevelGameDef.h"

namespace
{
enum SpawnGroup { PlayerStarts, Characters, Traders, Groups, Mutants, Anomalies, Artifacts, Pickups, Containers, Helpers };

constexpr const char* GroupNames[] =
{
    "Игроки и команды", "НПС", "Торговцы", "Отряды", "Мутанты", "Аномалии",
    "Артефакты", "Предметы", "Тайники и ящики", "Служебные объекты"
};
static_assert(Helpers + 1 == sizeof(GroupNames) / sizeof(GroupNames[0]));

int NativeGroup(CLASS_ID type)
{
    // A config must opt in via $spawn and use a known native server class.
    // Names come from the loaded config, not invented Lost Zone definitions.
    // The native registrations live in xrServerEntities/object_factory_register.cpp.
    switch (type)
    {
    case CLSID_OBJECT_ACTOR:
    case CLSID_Z_TEAM_BASE:
    case CLSID_Z_CAPTURE_BASE:
        return PlayerStarts;
#ifndef NO_SINGLE
    case CLSID_AI_STALKER:
        return Characters;
    case CLSID_AI_TRADER:
        return Traders;
    case CLSID_ONLINE_OFFLINE_GROUP:
    case CLSID_AI_FLESH_GROUP:
        return Groups;
    case CLSID_AI_FLESH:
    case CLSID_AI_CHIMERA:
    case CLSID_AI_DOG_RED:
    case CLSID_AI_DOG_BLACK:
    case CLSID_AI_DOG_PSY:
    case CLSID_AI_BLOODSUCKER:
    case CLSID_AI_BOAR:
    case CLSID_AI_BURER:
    case CLSID_AI_GIANT:
    case CLSID_AI_CONTROLLER:
    case CLSID_AI_POLTERGEIST:
    case CLSID_AI_ZOMBIE:
    case CLSID_AI_FRACTURE:
    case CLSID_AI_SNORK:
    case CLSID_AI_CAT:
    case CLSID_AI_TUSHKANO:
    case CLSID_AI_RAT:
        return Mutants;
    case CLSID_AI_GRAPH:
        return Helpers;
#endif
    case CLSID_ZONE:
    case CLSID_Z_MBALD:
    case CLSID_Z_MINCER:
    case CLSID_Z_ACIDF:
    case CLSID_Z_GALANT:
    case CLSID_Z_RADIO:
    case CLSID_Z_BFUZZ:
    case CLSID_Z_RUSTYH:
    case CLSID_Z_DEAD:
    case CLSID_Z_TORRID:
    case CLSID_Z_AMEBA:
    case CLSID_Z_NOGRAVITY:
        return Anomalies;
    case CLSID_ARTEFACT:
    case CLSID_AF_MERCURY_BALL:
    case CLSID_AF_BLACKDROPS:
    case CLSID_AF_ELECTRIC_BALL:
    case CLSID_AF_GRAVI:
    case CLSID_AF_DUMMY:
    case CLSID_AF_CTA:
        return Artifacts;
    case CLSID_IITEM_MEDKIT:
    case CLSID_IITEM_BANDAGE:
    case CLSID_IITEM_FOOD:
    case CLSID_IITEM_BOTTLE:
    case CLSID_IITEM_ANTIRAD:
    case CLSID_IITEM_DOCUMENT:
    case CLSID_IITEM_ATTACH:
    case CLSID_DEVICE_PDA:
    case CLSID_DEVICE_TORCH:
    case CLSID_DEVICE_COMPASS:
    case CLSID_DETECTOR_SIMPLE:
    case CLSID_DETECTOR_ADVANCED:
    case CLSID_DETECTOR_ELITE:
    case CLSID_DETECTOR_SCIENTIFIC:
    case CLSID_EQUIPMENT_BACKPACK:
        return Pickups;
    case CLSID_INVENTORY_BOX:
        return Containers;
    case CLSID_SMART_ZONE:
    case CLSID_OBJECT_HLAMP:
    case CLSID_OBJECT_PROJECTOR:
    case CLSID_OBJECT_PHYSIC:
    case CLSID_Z_CAMPFIRE:
    case CLSID_SPACE_RESTRICTOR:
        return Helpers;
    default:
        return -1;
    }
}

bool IsSpawnSectionToken(const char* section)
{
    if (!section || !*section || xr_strlen(section) > 160)
        return false;
    for (const char* c = section; *c; ++c)
    {
        const bool alphaNum = (*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9');
        if (!alphaNum && *c != '_' && *c != '-' && *c != '.')
            return false;
    }
    // Extension-based routing in the stock viewport must take the spawn path.
    const std::string_view value(section);
    return !value.ends_with(".object") && !value.ends_with(".group") && !value.ends_with(".r16");
}
}

size_t LevelEditorSpawnPalette::VerifiedCount()
{
    if (!pSettings)
        return 0;
    LevelEditorSpawnPalette palette;
    palette.Refresh();
    return palette.m_NativeCount;
}

void LevelEditorSpawnPalette::Refresh()
{
    for (auto& items : m_Groups)
        items.clear();

    m_Groups[PlayerStarts].push_back({ RPOINT_CHOOSE_NAME, "Точка возрождения (команда в свойствах)", "Встроенный" });
    m_Groups[Helpers].push_back({ ENVMOD_CHOOSE_NAME, "Модификатор окружения", "Встроенный" });

    m_NativeCount = 0;
    for (auto& section : pSettings->sections())
    {
        const char* classToken = nullptr;
        if (!IsSpawnSectionToken(section.Name.c_str()) ||
            !section.line_exist("$spawn") || !section.line_exist("class", &classToken) ||
            !classToken || !*classToken || xr_strlen(classToken) > 8)
            continue;

        const int group = NativeGroup(pSettings->r_clsid(section.Name, "class"));
        if (group < 0)
            continue;

        const shared_str caption = pSettings->r_string_wb(section.Name, "$spawn");
        if (!caption.size())
            continue;

        xr_string pretty = Platform::ANSI_TO_UTF8(caption.c_str());
        std::replace(pretty.begin(), pretty.end(), '\\', '/');
        m_Groups[group].push_back({ section.Name.c_str(), std::move(pretty), classToken });
        ++m_NativeCount;
    }
    for (auto& items : m_Groups)
        std::sort(items.begin(), items.end(), [](const Entry& a, const Entry& b)
        {
            return a.Caption != b.Caption ? a.Caption < b.Caption : a.Section < b.Section;
        });
    m_Loaded = true;
}

bool LevelEditorSpawnPalette::Matches(const Entry& item) const
{
    if (!m_Filter.IsActive())
        return true;
    const xr_string Text = item.Caption + " " + item.Section + " " + item.ClassName;
    return m_Filter.PassFilter(Text.c_str());
}

void LevelEditorSpawnPalette::DrawEntry(const Entry& entry, bool canPlace)
{
    if (!Matches(entry))
        return;

    const size_t prefixSize = Scene->LevelPrefix().size();
    canPlace &= prefixSize + (prefixSize ? 1 : 0) + entry.Section.size() + 10 < sizeof(string256);
    ImGui::PushID(entry.Section.c_str());
    ImGui::BeginDisabled(!canPlace);
    ImGui::Selectable(entry.Caption.c_str(), false);
    if (canPlace && ImGui::BeginDragDropSource())
    {
        if (m_Payload.FileName != entry.Section)
            m_Payload.FileName = entry.Section;
        GUIManager->DnDType = EDragDropType::Viewport;
        ImGui::SetDragDropPayload("TEST", &m_Payload, sizeof(m_Payload));
        ImGui::TextUnformatted(entry.Caption.c_str());
        ImGui::EndDragDropSource();
    }
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s\nКласс: %s", entry.Section.c_str(), entry.ClassName.c_str());
    ImGui::PopID();
}

void LevelEditorSpawnPalette::DrawEmbedded(EView View)
{
    if (!pSettings || !Scene || !Scene->valid())
    {
        ImGui::TextUnformatted("Откройте локацию, чтобы разместить объект.");
        return;
    }
    if (!m_Loaded)
        Refresh();

    ImGui::BeginDisabled(ImGui::GetDragDropPayload() != nullptr);
    if (ImGui::SmallButton("Обновить##spawn_palette"))
        Refresh();
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    if (ImGui::InputTextWithHint("##spawnSearch", "Поиск по имени, секции или классу", m_Filter.InputBuf, sizeof(m_Filter.InputBuf)))
        m_Filter.Build();

    ESceneToolBase* Tool = Scene->GetTool(OBJCLASS_SPAWNPOINT);
    const bool CanPlace = UI->GetEState() == esEditScene && !Scene->locked() && !Scene->IsPlayInEditor() &&
        Tool && Tool->IsEnabled() && Tool->IsEditable() && Tool->IsVisible();
    if (CanPlace)
        ImGui::TextDisabled("Перетащите шаблон на карту.");
    else
        ImGui::TextWrapped("Для размещения откройте редактируемую сцену и включите видимость инструмента спавна.");

    if (ImGui::BeginChild("##lzSpawnFolders", ImVec2(0, 0), ImGuiChildFlags_None))
    {
        bool Found = false;
        for (int Group = 0; Group < GroupCount; ++Group)
        {
            if ((View == EView::Npcs && Group != Characters) || (View == EView::Traders && Group != Traders))
                continue;
            const auto& Items = m_Groups[Group];
            const size_t Count = std::count_if(Items.begin(), Items.end(), [this](const Entry& Item) { return Matches(Item); });
            if (!Count)
                continue;
            Found = true;
            if (View != EView::All)
            {
                for (const auto& Entry : Items)
                    DrawEntry(Entry, CanPlace);
            }
            else
            {
                if (m_Filter.IsActive())
                    ImGui::SetNextItemOpen(true, ImGuiCond_Always);
                const auto Flags = Group == PlayerStarts ? ImGuiTreeNodeFlags_DefaultOpen : ImGuiTreeNodeFlags_None;
                if (ImGui::TreeNodeEx(GroupNames[Group], Flags, "%s (%zu)", GroupNames[Group], Count))
                {
                    for (const auto& Entry : Items)
                        DrawEntry(Entry, CanPlace);
                    ImGui::TreePop();
                }
            }
        }
        if (!Found)
            ImGui::TextWrapped(m_Filter.IsActive() ? "Совпадений нет." :
                "Для этой категории нет подтверждённых нативных шаблонов. Игровые классы Lua не создаются наугад.");
    }
    ImGui::EndChild();
}
