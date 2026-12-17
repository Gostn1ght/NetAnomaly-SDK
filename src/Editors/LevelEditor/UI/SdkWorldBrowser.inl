// Included by UIMainMenuForm.cpp: editor-native location and transition catalog.
#include <fstream>
#include <charconv>
#include <cmath>
#pragma execution_character_set("utf-8")
#include "../../../xrServerEntities/xrServer_Objects_ALife.h"
#include "../../../xrServerEntities/clsid_game.h"

namespace SdkWorldBrowser
{
struct Location
{
    std::string Id, Caption;
};
struct Route
{
    std::string Id, Source, Destination, Caption, Kind, Section, Spawn, Note;
    Fvector Point;
};
static std::vector<Location> locations;
static std::vector<Route> routes;
static ImGuiTextFilter qLocations, qRoutes;
static std::string selectedLocation, selectedRoute;
static bool panelOpen = false, loaded = false, onlyCurrent = true;
static int wantedTab = -1;
static bool requestedSidebar = false;
static std::string lastNote;

static bool Token(const std::string_view s)
{
    if (s.empty() || s.size() > 96) return false;
    return std::all_of(s.begin(),s.end(),[](char c)
        {return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c=='_' || c=='-';});
}

static std::vector<std::string> Tsv(const std::string& line)
{
    std::vector<std::string> v;
    size_t i = 0;
    for (;;)
    {
        const size_t j = line.find('\t', i);
        v.emplace_back(line.substr(i,j == std::string::npos ? j : j-i));
        if (j == std::string::npos) break;
        i=j+1;
    }
    return v;
}

static bool ParseFloat(const std::string& s, float& f)
{
    const auto r = std::from_chars(s.data(),s.data()+s.size(),f);
    return r.ec == std::errc{} && r.ptr == s.data()+s.size() && std::isfinite(f) && std::abs(f)<=1000000.f;
}

// ImGuiTextFilter's ordinal helpers fold ASCII, not UTF-8 Cyrillic.
static bool Contains(const char* item,const std::wstring& query)
{
    if (query.empty()) return true;
    wchar_t buffer[4097];
    const int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,item,-1,buffer,int(std::size(buffer)));
    return n>1 && FindStringOrdinal(FIND_FROMSTART,buffer,n-1,query.data(),int(query.size()),TRUE)>=0;
}

static std::wstring SearchNeedle(const ImGuiTextFilter& filter)
{
    wchar_t query[sizeof(filter.InputBuf)+1]{};
    const int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,filter.InputBuf,-1,query,int(std::size(query)));
    return n>1 ? std::wstring(query,size_t(n-1)) : std::wstring{};
}

static const Location* GetLocation(std::string_view key)
{
    for (const auto& loc : locations) if (loc.Id == key) return &loc;
    return nullptr;
}

static bool Load(bool reload = false)
{
    if (loaded && !reload) return !locations.empty();
    loaded = true;
    locations.clear();
    routes.clear();
    std::ifstream loc("sdk-data\\locations.tsv",std::ios::binary);
    std::ifstream tr("sdk-data\\transitions.tsv",std::ios::binary);
    if (!loc) return false;
    unsigned rows = 0;
    std::string s;
    while (rows++ < 4096 && std::getline(loc,s))
    {
        if (!s.empty() && s.back()=='\r') s.pop_back();
        if (s.size()>1024) continue;
        auto v=Tsv(s);
        if (v.size()!=2 || !Token(v[0]) || v[1].empty() || v[0]=="id" || GetLocation(v[0])) continue;
        locations.push_back({std::move(v[0]),std::move(v[1])});
    }
    std::sort(locations.begin(),locations.end(),[](const auto& a,const auto& b){return a.Caption<b.Caption;});
    if (tr) std::getline(tr,s); // schema header
    rows = 0;
    while (rows++ < 32768 && std::getline(tr,s))
    {
        if (!s.empty() && s.back()=='\r') s.pop_back();
        if (s.size()>4096) continue;
        auto v=Tsv(s);
        if (v.size()!=11 || !Token(v[0]) || !GetLocation(v[1]) || !GetLocation(v[2]) || v[3].empty() ||
            (v[4]!="native_existing" && v[4]!="script_existing")) continue;
        Fvector pos;
        if (!ParseFloat(v[7],pos.x) || !ParseFloat(v[8],pos.y) || !ParseFloat(v[9],pos.z)) continue;
        if (std::any_of(routes.begin(),routes.end(),[&](const Route& r){return r.Id==v[0];})) continue;
        routes.push_back({std::move(v[0]),std::move(v[1]),std::move(v[2]),std::move(v[3]),
            std::move(v[4]),std::move(v[5]),std::move(v[6]),std::move(v[10]),pos});
    }
    std::sort(routes.begin(),routes.end(),[](const auto& a,const auto& b)
        { return a.Caption==b.Caption ? a.Id<b.Id : a.Caption<b.Caption; });
    Msg("* [SDK locations] Registry: %zu levels / %zu transitions",locations.size(),routes.size());
    return !locations.empty();
}

static std::string CurrentId()
{
    const auto& fn = LTools->m_LastFileName;
    return std::filesystem::path(fn.c_str()).stem().string();
}

static bool ScenePath(const Location& loc, string_path& path)
{
    const std::string file = loc.Id+".level";
    FS.update_path(path,_maps_,file.c_str());
    const DWORD flags=GetFileAttributesA(path);
    return flags != INVALID_FILE_ATTRIBUTES && !(flags & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT));
}

static bool OpenLevel(const Location& loc)
{
    if (CurrentId()==loc.Id) return true;
    string_path path{};
    if (!ScenePath(loc,path)) return false;
    // Keep stock Save / Discard / Cancel, preserve old map on cancellation.
    const bool ok=ExecCommand(COMMAND_LOAD,xr_string(path));
    if (ok) { selectedLocation=loc.Id; lastNote.clear(); }
    return ok;
}

static bool Focus(const Route& route)
{
    if (CurrentId()!=route.Source) return false;
    LUI->LoaderEvent.wait();
    if (Scene->locked() || CurrentId()!=route.Source) return false;
    Fvector focus=route.Point;
    bool found=false;
    if (route.Kind=="native_existing" && !route.Spawn.empty())
    {
        for (auto* object : Scene->ListObj(OBJCLASS_SPAWNPOINT))
        {
            if (_stricmp(object->GetName(),route.Spawn.c_str()) != 0) continue;
            const char* ref = object->RefName();
            if (!ref || _stricmp(ref,route.Section.c_str()) != 0) continue;
            focus=object->GetPosition();
            Scene->SelectObjects(false,OBJCLASS_SPAWNPOINT);
            object->Select(true);
            ExecCommand(COMMAND_CHANGE_TARGET,OBJCLASS_SPAWNPOINT);
            ExecCommand(COMMAND_UPDATE_PROPERTIES);
            found=true;
            break;
        }
    }
    Fvector hpb, eye;
    hpb.set(0.f,-0.62f,0.f);
    eye.set(focus.x,focus.y+3.f,focus.z-4.2f);
    UI->CurrentView().m_Camera.Set(hpb,eye);
    UI->RedrawScene();
    lastNote = found ? "Выбран существующий объект перехода." :
        "Камера у исходной отметки. Объекта нет в редактируемом слое; ничего не добавлено.";
    return true;
}

static bool RestoreNative(const Route& route)
{
    if (route.Kind!="native_existing" || route.Section!="level_changer" ||
        !Token(route.Id) || !route.Id.starts_with("native_") ||
        CurrentId()!=route.Source) return false;
    LUI->LoaderEvent.wait();
    if (Scene->locked() || CurrentId()!=route.Source) return false;
    if (Scene->FindObjectByName(route.Spawn.c_str(),OBJCLASS_SPAWNPOINT))
    {
        lastNote="Исходный переход уже на карте. Копия не создана.";
        return false;
    }

    const std::string rel="sdk-data\\route-templates\\"+route.Id+".ltx";
    string_path filename{};
    FS.update_path(filename,"$fs_root$",rel.c_str());
    const DWORD flags=GetFileAttributesA(filename);
    if (flags==INVALID_FILE_ATTRIBUTES || (flags&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY)) ||
        !FS.TryLoad(filename) || FS.file_length(filename)>100000)
    {
        lastNote="Нет совместимого шаблона перехода.";
        return false;
    }
    const auto cfg = pSettings->section_exist(route.Section.c_str()) ?
        pSettings->r_clsid(route.Section.c_str(),"class") : CLASS_ID(0);
    if (cfg!=CLSID_LEVEL_CHANGER && cfg!=CLSID_LEVEL_CHANGER_LEGACY) return false;
    CInifile data(filename);
    if (!data.section_exist("entry") || !data.section_exist("entry_spawndata") ||
        !data.section_exist("lz_route") ||
        route.Id != data.r_string("lz_route","id") ||
        route.Source != data.r_string("lz_route","source") ||
        route.Destination != data.r_string("lz_route","destination") ||
        route.Section != data.r_string("entry_spawndata","name") ||
        data.r_u32("entry","clsid")!=OBJCLASS_SPAWNPOINT || data.r_u32("entry","type")!=2) return false;

    CCustomObject* obj=nullptr;
    if (!Scene->ReadObjectLTX(data,"entry",obj) || !obj) return false;
    auto* spawn=static_cast<CSpawnPoint*>(obj);
    auto* entity = smart_cast<CSE_ALifeLevelChanger*>(spawn->m_SpawnData.GetEntity());
    if (!spawn->m_AttachedObject || !entity || !spawn->Valid() ||
        route.Spawn != spawn->GetName() ||
        route.Destination != entity->m_caLevelToChange.c_str() ||
        data.r_u32("lz_route","graph_vertex")!=entity->m_tNextGraphID ||
        data.r_u32("lz_route","level_vertex")!=entity->m_dwNextNodeID ||
        spawn->GetPosition().distance_to(route.Point) > .001f)
    {
        xr_delete(obj);
        lastNote="Редактор не смог прочитать точку без изменений. Сцена не затронута.";
        return false;
    }
    const bool silent=entity->m_bSilentMode;
    const auto graph=entity->m_tNextGraphID;
    const auto node=entity->m_dwNextNodeID;
    Scene->AppendObject(obj,true);
    Focus(route);
    Msg("* [SDK routes] restored %s -> %s graph=%u node=%u silent=%d with original shape",route.Spawn.c_str(),
        route.Destination.c_str(),u32(graph),u32(node),int(silent));
    lastNote="Восстановлен исходный триггер. Сохраните сцену после проверки. Сетевая сборка отдельно.";
    return true;
}



static size_t CountReady()
{
    return std::count_if(locations.begin(),locations.end(),[](const Location& loc)
        { string_path p{}; return ScenePath(loc,p); });
}

static void DrawLocations()
{
    ImGui::Text("%zu / %zu", CountReady(), locations.size()); ImGui::SameLine();
    ImGui::TextUnformatted("сцен готовы к открытию");
    ImGui::SameLine();
    if (ImGui::Button("Обновить##location")) Load(true);
    qLocations.Draw("Поиск по названию или ID", -100.f);
    const auto query=SearchNeedle(qLocations);
    const auto current=CurrentId();
    if (ImGui::BeginChild("##sdkLocs", ImVec2(0,-54.f), ImGuiChildFlags_Borders))
    {
        if (ImGui::BeginTable("##locstable",3,ImGuiTableFlags_BordersInnerH|ImGuiTableFlags_RowBg|ImGuiTableFlags_Resizable))
        {
            ImGui::TableSetupColumn("Локация",ImGuiTableColumnFlags_WidthStretch,1.3f);
            ImGui::TableSetupColumn("ID",ImGuiTableColumnFlags_WidthStretch,1.f);
            ImGui::TableSetupColumn("Сцена",ImGuiTableColumnFlags_WidthStretch,.7f);
            ImGui::TableHeadersRow();
            for (const auto& loc : locations)
            {
                if (!Contains(loc.Caption.c_str(),query) && !Contains(loc.Id.c_str(),query)) continue;
                string_path p{};
                const bool ready=ScenePath(loc,p);
                ImGui::PushID(loc.Id.c_str());
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                if (ImGui::Selectable(loc.Caption.c_str(),loc.Id==selectedLocation,ImGuiSelectableFlags_SpanAllColumns|ImGuiSelectableFlags_AllowDoubleClick))
                {
                    selectedLocation=loc.Id;
                    if (ready && ImGui::IsMouseDoubleClicked(0)) OpenLevel(loc);
                }
                ImGui::TableNextColumn(); ImGui::TextUnformatted(loc.Id.c_str());
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(current==loc.Id ? "Открыта" : ready ? "Готова" : "Нет сцены");
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
    }
    ImGui::EndChild();
    const auto* loc=GetLocation(selectedLocation);
    string_path p{};
    ImGui::BeginDisabled(!loc || !ScenePath(*loc,p) || loc->Id==current);
    if (ImGui::Button("Открыть сцену") && loc) OpenLevel(*loc);
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Переходы этой локации") && loc)
    {
        qRoutes.Clear(); xr_strcpy(qRoutes.InputBuf,loc->Id.c_str()); qRoutes.Build();
        onlyCurrent=false; wantedTab=1;
    }
    ImGui::TextDisabled("При смене карты редактор предложит сохранить изменения или отменить открытие.");
}

static void DrawRoutes(bool Compact = false)
{
    const std::string current=CurrentId();
    ImGui::Text("%zu",routes.size()); ImGui::SameLine();
    ImGui::TextUnformatted("направлений/точек в исходной сборке"); ImGui::SameLine();
    ImGui::Checkbox("Только из открытой локации", &onlyCurrent);
    qRoutes.Draw("Поиск по названию, месту или объекту", -160.f);
    const auto query=SearchNeedle(qRoutes);
    if (ImGui::BeginChild("##sdkTransitions",ImVec2(0, Compact ? -110.f : -144.f),ImGuiChildFlags_Borders))
    {
        if (ImGui::BeginTable("##routeTable",3,ImGuiTableFlags_BordersInnerH|ImGuiTableFlags_RowBg|ImGuiTableFlags_Resizable))
        {
            ImGui::TableSetupColumn("Маршрут",ImGuiTableColumnFlags_WidthStretch,2.4f);
            ImGui::TableSetupColumn("Тип",ImGuiTableColumnFlags_WidthStretch,0.7f);
            ImGui::TableSetupColumn("Точка",ImGuiTableColumnFlags_WidthStretch,1.f);
            ImGui::TableHeadersRow();
            for (const auto& route : routes)
            {
                if (onlyCurrent && !current.empty() && current!=route.Source) continue;
                if (!Contains(route.Caption.c_str(),query) && !Contains(route.Source.c_str(),query) &&
                    !Contains(route.Destination.c_str(),query) && !Contains(route.Spawn.c_str(),query) &&
                    !Contains(route.Note.c_str(),query)) continue;
                ImGui::PushID(route.Id.c_str());
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                if (ImGui::Selectable(route.Caption.c_str(),route.Id==selectedRoute,ImGuiSelectableFlags_SpanAllColumns))
                {
                    selectedRoute=route.Id; lastNote.clear();
                }
                ImGui::TableNextColumn(); ImGui::TextUnformatted(route.Kind=="native_existing" ? "Игровой" : "Скрипт");
                ImGui::TableNextColumn(); ImGui::TextUnformatted(route.Spawn.c_str());
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
    }
    ImGui::EndChild();
    for (const auto& route : routes)
        if (selectedRoute==route.Id)
        {
            ImGui::TextUnformatted(route.Caption.c_str());
            ImGui::TextDisabled("%s > %s | %.2f, %.2f, %.2f", route.Source.c_str(),route.Destination.c_str(),
                route.Point.x,route.Point.y,route.Point.z);
            ImGui::TextWrapped("%s",route.Note.c_str());
            const auto* src=GetLocation(route.Source);
            const auto* dst=GetLocation(route.Destination);
            string_path a{},b{};
            ImGui::BeginDisabled(!src || !ScenePath(*src,a) || src->Id==current);
            if (ImGui::Button("Открыть откуда") && src) OpenLevel(*src);
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::BeginDisabled(current!=route.Source);
            if (ImGui::Button("Показать точку")) Focus(route);
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::BeginDisabled(!dst || !ScenePath(*dst,b) || dst->Id==current);
            if (ImGui::Button("Открыть куда") && dst) OpenLevel(*dst);
            ImGui::EndDisabled();
            ImGui::BeginDisabled(current!=route.Source || route.Kind!="native_existing");
            if (ImGui::Button("Восстановить исходную точку")) RestoreNative(route);
            ImGui::EndDisabled();
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip("Тот же уровень, исходная форма и координаты. Не создаёт копию уже существующей точки.");

            break;
        }
    if (!lastNote.empty()) ImGui::TextWrapped("%s",lastNote.c_str());
    else ImGui::TextDisabled("Показывает точки Lost Zone. Скриптовые связи не создаются повторно.");
}

void DrawRoutesInWorkspace()
{
    if (!Load())
    {
        ImGui::TextWrapped("Для текущего профиля не найден проверенный реестр переходов.");
        return;
    }
    DrawRoutes(true);
}

static void Menu()
{
    if (!Load()) return;
    if (ImGui::MenuItem("Локации##world")) { panelOpen=true; wantedTab=0; requestedSidebar=true; }
    if (ImGui::MenuItem("Переходы##world")) { panelOpen=true; wantedTab=1; requestedSidebar=true; }
}

static void Draw()
{
    if (!panelOpen || !Load()) return;
    ImGui::SetNextWindowSize(ImVec2(805,540),ImGuiCond_FirstUseEver);
    if (requestedSidebar) { ImGui::SetNextWindowFocus(); requestedSidebar=false; }
    if (ImGui::Begin("Карты Lost Zone###sdkWorld", &panelOpen))
    {
        if (ImGui::BeginTabBar("##sdkWorldTabs"))
        {
            const int activate=wantedTab; wantedTab=-1;
            if (ImGui::BeginTabItem("Локации",nullptr,activate==0 ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None))
            {
                DrawLocations(); ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Переходы",nullptr,activate==1 ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None))
            {
                DrawRoutes(); ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
    }
    ImGui::End();
}
} // namespace SdkWorldBrowser

bool RunSdkWorldCatalogSmoke()
{
    using namespace SdkWorldBrowser;
    const bool writeProbe=std::filesystem::is_regular_file("checks/lz-route-write-test.flag");
    if (!Load() || locations.size()!=34 || CountReady()<(writeProbe?1:2) || routes.size()!=130 ||
        !std::any_of(routes.begin(),routes.end(),[](auto& r){return r.Source=="l02_garbage" && r.Destination=="l05_bar";}) ||
        std::any_of(routes.begin(),routes.end(),[](auto& r){return r.Source=="l01_escape" && r.Destination=="l03_agroprom";}))
        return false;
    const auto* cordon=GetLocation("l01_escape");
    const auto* dummy=GetLocation("fake_start");
    if (!cordon || !dummy || cordon->Caption!="Кордон" || !OpenLevel(*dummy)) return false;
    LUI->LoaderEvent.wait();
    const bool dummyGeometry=CurrentId()==dummy->Id && Scene->ObjCount()>0;

    if (!dummyGeometry) { Msg("! [SDK world QA] fake_start geometry missing"); return false; }
    const auto sample=std::find_if(routes.begin(),routes.end(),[](const auto& r){return r.Id=="native_14579";});
    const auto totalBefore=Scene->ListObj(OBJCLASS_SPAWNPOINT).size();
    const bool restored=sample!=routes.end() && RestoreNative(*sample) &&
        Scene->ListObj(OBJCLASS_SPAWNPOINT).size()==totalBefore+1;
    const bool duplicateBlocked=restored && !RestoreNative(*sample);
    const bool undone=restored && Scene->Undo() && Scene->ListObj(OBJCLASS_SPAWNPOINT).size()==totalBefore;
    if (undone) Scene->m_RTFlags.set(EScene::flRT_Unsaved|EScene::flRT_Modified,false); // smoke edits were undone
    Msg("* [SDK world QA] native trigger restored=%d duplicate-blocked=%d undo=%d",
        int(restored),int(duplicateBlocked),int(undone));
    Msg("* [SDK world QA] original Cordon mask mounted=%d",
        FS.exist("$game_textures$","terrain\\terrain_escape_mask.dds")!=nullptr);
    if (writeProbe)
    {
        if (!undone || !duplicateBlocked || sample==routes.end() || !RestoreNative(*sample)) return false;
        string_path saved{};
        FS.update_path(saved,_maps_,"qa_lz_route_probe.level");
        if (GetFileAttributesA(saved)!=INVALID_FILE_ATTRIBUTES || FS.exist(saved)) return false;
        if (!ExecCommand(COMMAND_SAVE,xr_string(saved),0) || !FS.TryLoad(saved) ||
            !ExecCommand(COMMAND_LOAD,xr_string(saved))) return false;
        LUI->LoaderEvent.wait();
        auto* raw=Scene->FindObjectByName(sample->Spawn.c_str(),OBJCLASS_SPAWNPOINT);
        if (!raw || CurrentId()!="qa_lz_route_probe") return false;
        auto* obj=static_cast<CSpawnPoint*>(raw);
        auto* e=smart_cast<CSE_ALifeLevelChanger*>(obj->m_SpawnData.GetEntity());
        const bool ok=e && obj->m_AttachedObject && e->m_tNextGraphID==357 && e->m_dwNextNodeID==4015 &&
            e->m_caLevelToChange=="k00_marsh" && e->m_caLevelPointToChange=="mar_graph_point_0349" &&
            e->m_tNextPosition.distance_to(Fvector{}.set(-291.6809f,.935527f,150.11377f))<.001f &&
            e->m_bSilentMode && Scene->ListObj(OBJCLASS_SPAWNPOINT).size()==1;
        Msg("* [SDK world QA] save + reopen separate qa_lz_route_probe: route=%s graph=%u node=%u shape=%d result=%d",
            sample->Spawn.c_str(),e?u32(e->m_tNextGraphID):0,e?u32(e->m_dwNextNodeID):0,
            int(obj->m_AttachedObject!=nullptr),int(ok));
        return ok;
    }
    if (!OpenLevel(*cordon)) return false;
    LUI->LoaderEvent.wait();
    const size_t sceneObjects=Scene->ListObj(OBJCLASS_SCENEOBJECT).size();
    const size_t spawnObjects=Scene->ListObj(OBJCLASS_SPAWNPOINT).size();
    const auto route=std::find_if(routes.begin(),routes.end(),[](const auto& r){return r.Source=="l01_escape";});
    const bool point=route!=routes.end() && Focus(*route);
    Msg("* [SDK world QA] maps=%zu ready=%zu routes=%zu fake_start=%d Cordon=%zu native spawns=%zu route focus=%d",
        locations.size(),CountReady(),routes.size(),int(dummyGeometry),sceneObjects,spawnObjects,int(point));
    panelOpen=true; wantedTab=1;
    ImGui::SetWindowFocus("Карты Lost Zone###sdkWorld");
    return CurrentId()==cordon->Id && sceneObjects>30 && point;
}
