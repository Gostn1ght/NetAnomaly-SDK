#pragma once
#include "SdkNpcLogicCore.h"
#include "Editor/Entry/Spawn/SpawnPoint.h"
#include "Editor/Entry/WayPoint/WayPoint.h"
#include "Editor/Scene/scene.h"
#include "../../../../xrServerEntities/xrServer_Object_Base.h"
#include <filesystem>
#include <fstream>
#include <iterator>
#include <ranges>
#include <vector>

namespace SdkNpcLogic
{
using SdkNpcCore::Text;
using SdkNpcCore::View;
inline const char* U(const char8_t* v) { return reinterpret_cast<const char*>(v); }
struct Route { Text name; size_t count; };
struct Paths { Text walk, look; int moving=0, standing=0; };
inline Paths gPaths;
inline Text gStatus;
inline char gFilter[128]{};
inline constexpr const char* Moving[]={"walk","walk_noweap","patrol","rush"};
inline constexpr const char* Standing[]={"guard","wait","sit"};
inline CSpawnPoint* Selected()
{
    ObjectList list;
    if (Scene->GetQueryObjects(list,OBJCLASS_SPAWNPOINT,1,1,0)!=1) return nullptr;
    auto* p=static_cast<CSpawnPoint*>(list.front());
    return p->m_SpawnData.Valid()?p:nullptr;
}
inline void SetData(CSE_Abstract& entity,const Text& value)
{
    if (!Scene->GetUndoCount()) Scene->UndoSave();
    entity.m_ini_string=value.c_str();
    xr_delete(entity.m_ini_file);
    Scene->Modified();
    Scene->UndoSave();
    UI->RedrawScene();
}
inline void SelectRoute(const char* title,const std::vector<Route>& all,Text& value,bool allowNone,const Text& exclude)
{
    if (ImGui::BeginCombo(title,value.empty()?U(u8"Не выбран"):value.c_str())) {
        if (allowNone && ImGui::Selectable(U(u8"Не задавать"),value.empty())) value.clear();
        for (auto& route:all) {
            if (route.name==exclude || (!allowNone && route.count<2) ||
                (*gFilter && route.name.find(gFilter)==Text::npos)) continue;
            const Text key=route.name+"  ("+std::to_string(route.count)+")";
            if (ImGui::Selectable(key.c_str(),route.name==value)) value=route.name;
        }
        ImGui::EndCombo();
    }
}
inline void Walker(CSpawnPoint* spawn)
{
    const char* ref=spawn?spawn->RefName():nullptr;
    CSE_Abstract* entity=spawn?spawn->m_SpawnData.GetEntity():nullptr;
    const bool npc=entity && ref && pSettings->section_exist(ref) &&
        pSettings->line_exist(ref,"script_binding") &&
        View(pSettings->r_string(ref,"script_binding"))=="bind_stalker.init" &&
        View(ref).find("trader")==View::npos && View(ref).find("ragdoll")==View::npos;
    const View existing=entity && entity->m_ini_string.size() ? View(entity->m_ini_string.c_str()) : View{};
    ImGui::TextWrapped("%s",U(u8"Выбери маршрут на текущей локации. В скобках указано число точек. Для движения нужны хотя бы две точки."));
    ImGui::InputText(U(u8"Фильтр по названию пути"),gFilter,sizeof(gFilter));
    std::vector<Route> routes;
    // Query live scene ways, not a stale file: unsaved and newly drawn routes are visible.
    for (auto* object:Scene->ListObj(OBJCLASS_WAY)) {
        auto* way=static_cast<CWayObject*>(object);
        const char* name=way->GetName();
        if (name && SdkNpcCore::Token(name) && way->SdkPointCount())
            routes.push_back({name,way->SdkPointCount()});
    }
    std::ranges::sort(routes,{},&Route::name);
    auto valid=[&](const Text& name,size_t n){
        return std::ranges::any_of(routes,[&](const Route& v){return v.name==name && v.count>=n;});
    };
    if (!valid(gPaths.walk,2)) gPaths.walk.clear();
    if (!valid(gPaths.look,1) || gPaths.look==gPaths.walk) gPaths.look.clear();
    SelectRoute(U(u8"Идти по маршруту"),routes,gPaths.walk,false,gPaths.look);
    SelectRoute(U(u8"Смотреть на точки"),routes,gPaths.look,true,gPaths.walk);
    const char* moving[]={U(u8"Шаг"),U(u8"Шаг без оружия"),U(u8"Патруль"),U(u8"Бег")};
    const char* standing[]={U(u8"Охрана"),U(u8"Ожидание"),U(u8"Сидя")};
    ImGui::Combo(U(u8"Анимация движения"),&gPaths.moving,moving,IM_ARRAYSIZE(moving));
    ImGui::Combo(U(u8"Анимация остановки"),&gPaths.standing,standing,IM_ARRAYSIZE(standing));
    const auto text=SdkNpcCore::Walker(gPaths.walk,gPaths.look,Moving[gPaths.moving],Standing[gPaths.standing]);
    const bool safe=npc && (SdkNpcCore::Trim(existing).empty() || SdkNpcCore::OwnWalker(existing));
    ImGui::BeginDisabled(text.empty() || !safe);
    if (ImGui::Button(U(u8"Назначить выбранному NPC"))) {
        SetData(*entity,text);
        gStatus=U(u8"Маршрут записан в настройки NPC. Сохрани сцену; в игре требуется проверка.");
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(text.empty());
    if (ImGui::Button(U(u8"Копировать настройки"))) {
        ImGui::SetClipboardText(text.c_str());
        gStatus=U(u8"Настройки маршрута скопированы; сцена не менялась.");
    }
    ImGui::EndDisabled();
    if (!safe) ImGui::TextWrapped("%s",U(u8"Назначение доступно для одного выбранного обычного NPC без чужой логики. Настройки квестов и торговли не заменяются."));
}
namespace fs=std::filesystem;
inline Text Read(const fs::path& path)
{
    std::error_code e;
    if (!fs::is_regular_file(path,e) || fs::file_size(path,e)>512*1024 || e) return {};
    std::ifstream f(path,std::ios::binary);
    return f?Text(std::istreambuf_iterator<char>(f),{}):Text{};
}
inline fs::path Roots(View relative,bool writing)
{
    if (!SdkNpcCore::ConfigPath(relative)) return {};
    const auto base=fs::current_path();
    const auto games=base.parent_path();
    const fs::path tail{Text(relative)};
    const fs::path roots[]={
        base/"gamedata"/"configs",
        games/"LostZone-000112-Delta"/"export"/"gamedata"/"gamedata"/"configs",
        games/"LostZone-000111-Delta"/"export"/"gamedata"/"configs",
        games/"LostZone-000109-Client"/"gamedata"/"configs"
    };
    if (writing) return roots[0]/tail;
    for (auto& root:roots) {
        std::error_code e;
        if (fs::is_regular_file(root/tail,e)) return root/tail;
    }
    return {};
}
inline Text SmartCopy(const Text& cfg)
{
    // Content-addressed copies are immutable: undo points back to an old file,
    // never to the same filename with overwritten contents.
    unsigned long long hash=14695981039346656037ull;
    for (unsigned char c:cfg) {hash^=c;hash*=1099511628211ull;}
    char id[32]{};
    std::to_chars(id,id+sizeof(id)-1,hash,16);
    const Text key=Text("sdk_generated\\smart_")+id+".ltx";
    auto out=Roots(key,true);
    if (out.empty()) return {};
    std::error_code e;
    fs::create_directories(out.parent_path(),e);
    if (e) return {};
    if (fs::exists(out,e)) return Read(out)==cfg?key:Text{};
    std::ofstream f(out,std::ios::binary|std::ios::out);
    if (!f) return {};
    f.write(cfg.data(),static_cast<std::streamsize>(cfg.size())); f.close();
    return f && Read(out)==cfg?key:Text{};
}
inline void Smart(CSpawnPoint* spawn)
{
    if (!spawn || !spawn->RefName() || View(spawn->RefName())!="smart_terrain") {
        ImGui::TextWrapped("%s",U(u8"Выдели на карте смарт-террейн. Здесь отдельно задаются дистанция прибытия и радиус блокировки возрождения."));
        return;
    }
    auto* entity=spawn->m_SpawnData.GetEntity();
    const View existing=entity && entity->m_ini_string.size()?View(entity->m_ini_string.c_str()):View{};
    const auto cfg=SdkNpcCore::Unquote(SdkNpcCore::Value(existing,"smart_terrain","cfg"));
    if (!SdkNpcCore::ConfigPath(cfg)) {
        ImGui::TextWrapped("%s",U(u8"У выбранного смарта нет действующей настройки cfg. Не подставляю чужие маршруты и схему отряда автоматически."));
        return;
    }
    static Text lastKey;
    static float arrive=50.f, respawn=150.f;
    static Text original;
    const Text name=Text(spawn->GetName())+"|"+Text(cfg);
    if (lastKey!=name) {
        lastKey=name;
        original=Read(Roots(cfg,false));
        arrive=SdkNpcCore::Number(SdkNpcCore::Value(original,"smart_terrain","arrive_dist"),50.f);
        respawn=SdkNpcCore::Number(SdkNpcCore::Value(original,"smart_terrain","respawn_radius"),150.f);
    }
    if (original.empty()) {
        ImGui::TextWrapped("%s",U(u8"Файл настройки не найден в ресурсах активного проекта."));
        return;
    }
    ImGui::InputFloat(U(u8"Дистанция прибытия отряда, м"),&arrive,5.f,20.f,"%.1f");
    ImGui::InputFloat(U(u8"Не возрождать рядом с игроком, м"),&respawn,10.f,50.f,"%.1f");
    ImGui::TextWrapped("%s",U(u8"Граница зоны и привязка маршрутов не меняются. Для этого смарта будет создана отдельная копия настроек."));
    const bool numbers=std::isfinite(arrive)&&arrive>=1.f&&arrive<=3000.f&&
        std::isfinite(respawn)&&respawn>=0.f&&respawn<=3000.f;
    ImGui::BeginDisabled(!numbers);
    if (ImGui::Button(U(u8"Сохранить радиусы этого смарта"))) {
        auto first=SdkNpcCore::Patch(original,"smart_terrain","arrive_dist",SdkNpcCore::NumberText(arrive),true,true);
        auto patched=first?SdkNpcCore::Patch(*first,"smart_terrain","respawn_radius",SdkNpcCore::NumberText(respawn),true,true):std::nullopt;
        const Text generated=patched?SmartCopy(*patched):Text{};
        auto newData=generated.empty()?std::optional<Text>{}:
            SdkNpcCore::Patch(existing,"smart_terrain","cfg",generated,false,true);
        if (newData) {
            SetData(*entity,*newData);
            gStatus=U(u8"Отдельная настройка смарта сохранена. Сохрани сцену.");
        } else gStatus=U(u8"Настройка сложная или недоступна: исходный смарт не изменён.");
    }
    ImGui::EndDisabled();
}
inline void Draw()
{
    if (!Scene || !Scene->valid()) return;
    auto* spawn=Selected();
    if (ImGui::BeginTabBar("sdk_npc_logic")) {
        if (ImGui::BeginTabItem(U(u8"Маршрут NPC"))) {Walker(spawn);ImGui::EndTabItem();}
        if (ImGui::BeginTabItem(U(u8"Смарт-террейн"))) {Smart(spawn);ImGui::EndTabItem();}
        ImGui::EndTabBar();
    }
    if (!gStatus.empty()) ImGui::TextWrapped("%s",gStatus.c_str());
}
}

