#include "stdafx.h"
#include "../../../Studio/Language.h"
#pragma execution_character_set("utf-8")
#include "SdkGrass.h"
#include "../xrECore/Editor/SdkViewportQuality.h"
#include "Editor/Tools/Details/ESceneDOTools.h"
#include "../xrECore/Editor/EditMesh.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <unordered_set>

namespace SdkGrass
{
namespace
{
struct Edit
{
    DetailSlot Before = {};
    float MaxCoverage = 0.f;
    float Ground = 0.f;
    bool HasGround = false;
    bool Probed = false;
};
struct BrushState
{
    bool Open = false, Active = false, Visible = true, Helpers = true;
    bool Capture = false, Hover = false, Path = false, Dirty = false, Capacity = false;
    float Radius = 4.f, Soft = .65f;
    int Target = 65;
    bool Thin = false;
    xr_string Species, Status;
    Fvector Point{}, Prior{}, Normal{};
    u32 SlotChanges = 0;
    ULONGLONG RedrawUntil = 0;
    DetailSlot* Data = nullptr;
    int Index = -1;
    ObjectList Grounds;
    std::unordered_map<size_t,Edit> Edits;
};
BrushState g;
const char* U(const char8_t* s) { return reinterpret_cast<const char*>(s); }
EDetailManager* Manager()
{
    return Scene && Scene->valid() ? static_cast<EDetailManager*>(Scene->GetTool(OBJCLASS_DO)) : nullptr;
}
bool CanUse(EDetailManager* d)
{
    return d && d->IsEnabled() && d->IsEditable() && !Scene->locked() && !Scene->IsPlayInEditor() &&
        d->dtSlots && d->IsLoaded && d->dtH.size_x>0 && d->dtH.size_z>0 &&
        size_t(d->dtH.size_x)*d->dtH.size_z==d->m_Selected.size() && !d->objects.empty();
}
const EDetail* DetailAt(EDetailManager* d,int idx)
{
    return d && idx>=0 && size_t(idx)<d->objects.size() ? static_cast<EDetail*>(d->objects[idx]) : nullptr;
}
int Species(EDetailManager* d)
{
    if (!d || d->objects.empty()) return -1;
    for (size_t i=0;i<d->objects.size();++i)
        if (g.Species==static_cast<EDetail*>(d->objects[i])->GetName()) return int(i);
    return -1;
}
bool Poppy(EDetail* plant)
{
    return plant && plant->m_pRefs && !xr_strcmp(plant->GetTextureName(),"det\\det_mak");
}
xr_string Friendly(EDetail* plant,int idx)
{
    if (Poppy(plant)) return NetAnomaly::Label("Poppy", U(u8"Мак"));
    return xr_string(NetAnomaly::Label("Grass ", U(u8"Трава ")))+xr_string::ToString(idx+1);
}
bool TerrainSurface(CSurface* material)
{
    if (!material) return false;
    xr_string tex=material->_Texture(), name=material->_ShaderName();
    xr_strlwr(tex); xr_strlwr(name);
    return tex.starts_with("terrain\\") || tex.starts_with("terrain/") ||
        name.starts_with("terrain\\") || name.starts_with("terrain/") ||
        name.starts_with("levels\\escape_");
}
ObjectList previewGrounds;
void CollectGrounds(ObjectList& output,const ObjectList& input)
{
    for (auto* object:input)
    {
        if (!object || !object->Visible() || object->FClassID!=OBJCLASS_SCENEOBJECT) continue;
        auto* model=static_cast<CSceneObject*>(object);
        if (!model->GetReference()) continue;
        for (auto* material:model->m_Surfaces)
            if (TerrainSurface(material))
            { output.push_back(object); break; }
    }
}
void GroundCandidates(EDetailManager* detail)
{
    g.Grounds.clear();
    if (detail && detail->GetSnapList() && !detail->GetSnapList()->empty())
        CollectGrounds(g.Grounds,*detail->GetSnapList());
    if (g.Grounds.empty())
        CollectGrounds(g.Grounds,Scene->ListObj(OBJCLASS_SCENEOBJECT));
}

bool Pick(const Fvector& ray,const Fvector& dir,float range,Fvector& pos,Fvector& normal,bool narrow)
{
    SRayPickInfo hit;
    hit.inf.range=range;
    auto* list=narrow && !g.Grounds.empty()? &g.Grounds : nullptr;
    if (!Scene->RayPickObject(range,ray,dir,OBJCLASS_SCENEOBJECT,&hit,list) || !hit.e_mesh || !hit.e_obj || !hit.s_obj)
        return false;
    const auto face=hit.inf.id;
    if (face<0 || u32(face)>=hit.e_mesh->GetFCount() || !TerrainSurface(hit.e_mesh->GetSurfaceByFaceID(face))) return false;
    Fvector p[3];
    hit.e_obj->GetFaceWorld(hit.s_obj->_Transform(),hit.e_mesh,face,p);
    normal.mknormal(p[0],p[1],p[2]);
    if (normal.y<.24f) return false;
    pos.mad(ray,dir,hit.inf.range);
    return std::isfinite(pos.x) && std::isfinite(pos.y) && std::isfinite(pos.z);
}
int SlotX(const EDetailManager& d,float world){return int(std::floor(world/DETAIL_SLOT_SIZE))+d.dtH.offs_x;}
int SlotZ(const EDetailManager& d,float world){return int(std::floor(world/DETAIL_SLOT_SIZE))+d.dtH.offs_z;}
bool Inside(const EDetailManager& d,int x,int z)
{
    return x>=0 && z>=0 && u32(x)<d.dtH.size_x && u32(z)<d.dtH.size_z;
}
size_t Off(const EDetailManager& d,int x,int z){return size_t(z)*d.dtH.size_x+x;}
float Influence(float dist,float radius,float soft)
{
    if (dist>=radius) return 0.f;
    const float t=std::clamp((1.f-dist/radius)/std::max(.01f,soft),0.f,1.f);
    return t*t*(3.f-2.f*t);
}
int Channel(DetailSlot s,int id)
{
    for (int i=0;i<4;i++) if (s.r_id(i)==id) return i;
    return -1;
}
bool Empty(DetailSlot s)
{
    for (int i=0;i<4;i++) if (s.r_id(i)!=DetailSlot::ID_Empty) return false;
    return true;
}
bool ApplyOne(DetailSlot& slot,DetailSlot source,int id,float coverage,int target,bool thin,bool ground,float y,bool& full)
{
    full=false;
    int channels[4]={}, count=0;
    for (int i=0;i<4;i++) if (source.r_id(i)==id) channels[count++]=i;
    const bool adding=count==0;
    if (adding)
    {
        if (thin) return false;
        const int free=Channel(source,DetailSlot::ID_Empty);
        if (free<0) {full=true;return false;}
        if (!ground) return false;
        channels[count++]=free;
    }
    DetailSlot changed=source;
    bool positive=false;
    for (int index=0;index<count;++index)
    {
        const int dst=channels[index];
        const auto& original=source.palette[dst];
        const int before[4]={adding?0:int(original.a0),adding?0:int(original.a1),
                             adding?0:int(original.a2),adding?0:int(original.a3)};
        int now[4]={};
        for (int i=0;i<4;i++)
        {
            const int goal=thin?std::min(before[i],target):std::max(before[i],target);
            now[i]=std::clamp(int(std::lround(float(before[i])+(goal-before[i])*coverage)),0,15);
        }
        if (now[0] || now[1] || now[2] || now[3])
        {
            positive=true;
            changed.w_id(dst,id);
            changed.palette[dst].a0=u16(now[0]);
            changed.palette[dst].a1=u16(now[1]);
            changed.palette[dst].a2=u16(now[2]);
            changed.palette[dst].a3=u16(now[3]);
        }
        else if (!adding)
        {
            changed.w_id(dst,DetailSlot::ID_Empty);
            changed.palette[dst]={};
        }
    }
    if (adding && positive && Empty(source) && (!source.r_yheight() ||
        y<source.r_ybase()-.1f || y>source.r_ybase()+source.r_yheight()+.1f))
    {
        changed.w_y(y-.25f,.6f);
        if (!changed.c_hemi) changed.c_hemi=12;
    }
    if (!std::memcmp(&slot,&changed,sizeof(slot))) return false;
    slot=changed;
    return true;
}

bool SampleWorldSlot(const EDetailManager& d,int x,int z,float around,float& ground)
{
    Fvector ray, down, pos, n;
    ray.set((float(x)-d.dtH.offs_x+.5f)*DETAIL_SLOT_SIZE,around+3.1f,
            (float(z)-d.dtH.offs_z+.5f)*DETAIL_SLOT_SIZE);
    down.set(0,-1,0);
    if (!Pick(ray,down,6.2f,pos,n,true)) return false;
    ground=pos.y;
    return true;
}
void EditPoint(EDetailManager& d,const Fvector& point)
{
    if (d.dtSlots!=g.Data || !g.Capture || g.Index<0) return;
    Device.details_task.wait();
    if (!Inside(d,SlotX(d,point.x),SlotZ(d,point.z))) {g.Path=false;return;}
    const float radius=std::clamp(g.Radius,1.f,16.f);
    const Fvector prev=g.Path && g.Prior.distance_to_sqr(point)<4096.f ? g.Prior : point;
    g.Path=true; g.Prior=point;
    const float dx=point.x-prev.x,dz=point.z-prev.z,den=std::max(dx*dx+dz*dz,1e-8f);
    const int x0=std::max(0,SlotX(d,std::min(prev.x,point.x)-radius));
    const int z0=std::max(0,SlotZ(d,std::min(prev.z,point.z)-radius));
    const int x1=std::min(int(d.dtH.size_x)-1,SlotX(d,std::max(prev.x,point.x)+radius));
    const int z1=std::min(int(d.dtH.size_z)-1,SlotZ(d,std::max(prev.z,point.z)+radius));
    const int target=std::clamp((g.Target*15+50)/100,0,15);
    bool changed=false;
    for (int z=z0;z<=z1;z++) for (int x=x0;x<=x1;x++)
    {
        const float wx=(float(x)-d.dtH.offs_x+.5f)*DETAIL_SLOT_SIZE;
        const float wz=(float(z)-d.dtH.offs_z+.5f)*DETAIL_SLOT_SIZE;
        const float t=std::clamp(((wx-prev.x)*dx+(wz-prev.z)*dz)/den,0.f,1.f);
        const float ax=wx-prev.x-dx*t, az=wz-prev.z-dz*t;
        const float coverage=Influence(std::sqrt(ax*ax+az*az),radius,g.Soft);
        if (coverage<=0.f) continue;
        auto& current=d.dtSlots[Off(d,x,z)];
        Edit& old=g.Edits.try_emplace(Off(d,x,z),Edit{current}).first->second;
        if (coverage<=old.MaxCoverage) continue;
        old.MaxCoverage=coverage;
        const int channel=Channel(old.Before,g.Index);
        // Existing occupied, horizontally adjacent cliffs/floors must not
        // change when their supported height is outside the stroke plane.
        const float y=prev.y+(point.y-prev.y)*t;
        if (!Empty(old.Before) && old.Before.r_yheight()>0.f &&
            (y<old.Before.r_ybase()-3.2f || y>old.Before.r_ybase()+old.Before.r_yheight()+3.2f)) continue;
        if (channel<0 && !g.Thin && Channel(old.Before,DetailSlot::ID_Empty)>=0 && !old.Probed)
        {
            old.Probed=true;
            old.HasGround=SampleWorldSlot(d,x,z,y,old.Ground);
        }
        bool full=false;
        if (ApplyOne(current,old.Before,g.Index,coverage,target,g.Thin,old.HasGround,old.Ground,full))
        {
            changed=true; g.Dirty=true;
        }
        g.Capacity|=full;
    }
    if (changed) {d.InvalidateCache();g.RedrawUntil=GetTickCount64()+1200;UI->RedrawScene();}
}
bool StartAt(EDetailManager& d,const Fvector& pos)
{
    const int idx=Species(&d);
    if (idx<0 || idx>=DetailSlot::ID_Empty || !Inside(d,SlotX(d,pos.x),SlotZ(d,pos.z))) return false;
    if (Scene->GetUndoCount()==0) Scene->UndoSave();
    g.Capture=true;g.Dirty=false;g.Capacity=false;g.Path=false;g.Edits.clear();
    g.Index=idx;g.Data=d.dtSlots;
    GroundCandidates(&d);
    EditPoint(d,pos);
    return true;
}
class ControlGrass final : public TUI_CustomControl
{
public:
    explicit ControlGrass(EDetailManager* parent):TUI_CustomControl(estDefault,etaSelect,parent){}
    bool Start(TShiftState shift) override
    {
        if (!g.Active || !(shift&ssLeft) || (shift&(ssAlt|ssCtrl|ssShift)))
            return TUI_CustomControl::Start(shift);
        auto* d=static_cast<EDetailManager*>(parent_tool);
        if (!CanUse(d)) return false;
        Device.details_task.wait();
        Fvector pos,n;
        if (!Pick(UI->m_CurrentRStart,UI->m_CurrentRDir,UI->ZFar(),pos,n,false))
        {g.Status=NetAnomaly::Label("Brush on the ground, away from buildings and sky.", U(u8"Веди по земле, не по постройке или небу."));return false;}
        return StartAt(*d,pos);
    }
    void Move(TShiftState shift) override
    {
        if (!g.Capture) {TUI_CustomControl::Move(shift);return;}
        Device.details_task.wait();
        Fvector pos,n;
        if (Pick(UI->m_CurrentRStart,UI->m_CurrentRDir,UI->ZFar(),pos,n,false))
            EditPoint(*static_cast<EDetailManager*>(parent_tool),pos);
        else g.Path=false;
    }
    bool End(TShiftState shift) override
    {
        if (!g.Capture) return TUI_CustomControl::End(shift);
        FinishStroke();return true;
    }
    void OnExit() override {FinishStroke();}
};
} // namespace

TUI_CustomControl* CreateControl(EDetailManager* d){return new ControlGrass(d);}

ObjectList* RenderGrounds(){return &previewGrounds;}
void OnGrassSync(EDetailManager* manager)
{
    Device.details_task.wait();
    previewGrounds.clear();
    if (manager && manager->dtSlots && manager->GetSnapList()->empty())
    {
        CollectGrounds(previewGrounds,Scene->ListObj(OBJCLASS_SCENEOBJECT));
        Msg("* [SDK grass] preview terrain support: %zu objects (not written to scene)",previewGrounds.size());
    }
}
void ForgetGround(CCustomObject* object)
{
    if (previewGrounds.empty()) return;
    if (object && std::find(previewGrounds.begin(),previewGrounds.end(),object)==previewGrounds.end()) return;
    Device.details_task.wait();
    if (object) previewGrounds.remove(object);
    else previewGrounds.clear();
}
bool ShowGrass(){return g.Visible;}
bool CleanView(){return !g.Helpers;}
void SetCleanView(bool Clean)
{
	g.Helpers = !Clean;
}
bool HideTool(int id)
{
    if (g.Helpers) return false;
    if (id==int(LTools->GetTarget()) && id!=OBJCLASS_AIMAP) return false;
    return id==OBJCLASS_AIMAP || id==OBJCLASS_SECTOR || id==OBJCLASS_PORTAL ||
        id==OBJCLASS_SHAPE || id==OBJCLASS_WAY || id==OBJCLASS_SOUND_SRC ||
        id==OBJCLASS_SOUND_ENV || id==OBJCLASS_SPAWNPOINT;
}
bool HideObject(CCustomObject* object)
{
    if (g.Helpers || !object || object->FClassID!=OBJCLASS_SCENEOBJECT) return false;
    const auto* name=object->RefName();
    if (!name) return false;
    const std::string_view reference(name);
    if (!reference.starts_with("levels\\")) return false;
    const auto slash = reference.find_last_of('\\');
    if (slash == std::string_view::npos || slash <= 7) return false;
    const auto level = reference.substr(7, slash-7);
    const auto object_id = reference.substr(slash+1);
    if (!object_id.starts_with(level)) return false;
    const auto suffix = object_id.substr(level.size());
    const char* technical = nullptr;
    unsigned flag = 0;
    if (suffix=="_collision") { technical="prop\\prop_fake_kollision"; flag=1; }
    else if (suffix=="_hom" || suffix=="_som") { technical="prop\\prop_fake_occ"; flag=2; }
    else if (suffix.starts_with("_ladder_") && suffix.size()>8 &&
        std::all_of(suffix.begin()+8,suffix.end(),[](char c){ return c>='0'&&c<='9'; }))
    { technical="prop\\prop_fake_ladder"; flag=4; }
    else return false;

    const auto* model=static_cast<CSceneObject*>(object);
    const bool helper=!model->m_Surfaces.empty() && std::all_of(model->m_Surfaces.begin(),model->m_Surfaces.end(),
        [&](const CSurface* s){return s&&_stricmp(s->_Texture(),technical)==0;});
    if (helper)
    {
        static unsigned logged=0;
        if (!(logged&flag)) { Msg("* [SDK view] technical helper hidden in preview only: %s (%s)",name,technical); logged|=flag; }
    }
    return helper;
}
void FinishStroke()
{
    if (!g.Capture) return;
    auto* d=Manager();
    if (CanUse(d) && d->dtSlots==g.Data && g.Dirty)
    {
        for (const auto& pair:g.Edits)
            if (std::memcmp(d->dtSlots+pair.first,&pair.second.Before,sizeof(DetailSlot))) ++g.SlotChanges;
        if (g.SlotChanges)
        {
            d->SetChanged(true);
            Scene->UndoSave();
            g.Status=xr_string(NetAnomaly::Label("Changed cells: ", U(u8"Изменено участков: ")))+xr_string::ToString(g.SlotChanges);
        }
    }
    else g.Status=NetAnomaly::Label("No changes in this stroke.", U(u8"Мазок ничего не изменил."));
    if (g.Capacity) g.Status+=NetAnomaly::Label(" Cells with four species kept their existing plants.", U(u8" Где заняты 4 вида, остальные сохранены."));
    g.Data=nullptr;g.Index=-1;g.Capture=false;g.Path=false;g.Dirty=false;g.SlotChanges=0;
    g.Edits.clear();g.Grounds.clear();
}
void UpdateHover()
{
    if (g.Visible && GetTickCount64()<g.RedrawUntil) UI->RedrawScene();
    const bool old=g.Hover;
    if (g.Active && Manager() && !Manager()->task_finished.load()) return;
    g.Hover = g.Active && UI->IsMouseInUse() && LTools->GetTarget()==OBJCLASS_DO && CanUse(Manager()) &&
        Pick(UI->m_CurrentRStart,UI->m_CurrentRDir,UI->ZFar(),g.Point,g.Normal,false) &&
        Inside(*Manager(),SlotX(*Manager(),g.Point.x),SlotZ(*Manager(),g.Point.z));
    if (old || g.Hover) UI->RedrawScene();
}
void DrawRing()
{
    if (!g.Hover || !g.Active) return;
    constexpr int n=48;
    Fvector ring[n+1];
    for (int i=0;i<=n;i++)
    {
        const float a=PI_MUL_2*float(i)/n;
        const float x=g.Radius*std::cos(a),z=g.Radius*std::sin(a);
        const float y=-(x*g.Normal.x+z*g.Normal.z)/std::max(.24f,g.Normal.y);
        ring[i].set(g.Point.x+x,g.Point.y+std::clamp(y,-2.f,2.f)+.07f,g.Point.z+z);
    }
    DU_impl.DrawPrimitiveL(ERHI_PRIMITIVE_TOPOLOGY::LINE_STRIP,n,ring,n+1,
        g.Thin?0xffef915e:0xff9ee65e,false,false);
}
void ApplyLaunchView(bool focusCordon)
{
    g.Helpers=false;g.Visible=true;g.RedrawUntil=GetTickCount64()+10000;
    if (auto* detail=Manager()) detail->m_EditFlags.set(ESceneToolBase::flVisible,true);
    EDevice->dwFillMode=D3DFILL_SOLID;
    EDevice->dwShadeMode=D3DSHADE_GOURAUD;
    psDeviceFlags.set(rsRenderTextures,true);
    psDeviceFlags.set(rsEdgedFaces,false);
    psDeviceFlags.set(rsDrawGrid,false);
    if (focusCordon)
    {
        const auto file=std::filesystem::path(LTools->m_LastFileName.c_str()).stem().string();
        if (file=="l01_escape")
        {
            // Use a real ground hit above the Rookie Village viewpoint,
            // not the recovered scene's default camera at (0,0,0).
            GroundCandidates(Manager());
            Fvector ray,dir,pos,n;
            // The patched Cordon has a real poppy species and painted
            // native slots around this field. Prefer an actual occupied
            // slot near the village path marker, not a fictional plant.
            auto* d=Manager();
            bool poppy=false;
            float anchorX=-209.f,anchorZ=-164.f;
            if (CanUse(d))
            {
                for (int id=0;id<int(d->objects.size());++id)
                    if (Poppy(static_cast<EDetail*>(d->objects[id])))
                    {
                        const int x0=SlotX(*d,-181.f),z0=SlotZ(*d,491.f);
                        int best=INT_MAX;
                        for (int dz=-30;dz<=30;++dz) for (int dx=-30;dx<=30;++dx)
                        {
                            const int x=x0+dx,z=z0+dz;
                            if (!Inside(*d,x,z) || dx*dx+dz*dz>=best) continue;
                            auto slot=d->dtSlots[Off(*d,x,z)];
                            const int c=Channel(slot,id);
                            if (c<0) continue;
                            const auto& p=slot.palette[c];
                            if (!(p.a0||p.a1||p.a2||p.a3)) continue;
                            best=dx*dx+dz*dz;
                            anchorX=(float(x)-d->dtH.offs_x+.5f)*DETAIL_SLOT_SIZE;
                            anchorZ=(float(z)-d->dtH.offs_z+.5f)*DETAIL_SLOT_SIZE-6.5f;
                            poppy=true;
                        }
                        if (poppy && g.Species.empty()) g.Species=static_cast<EDetail*>(d->objects[id])->GetName();
                        break;
                    }
            }
            ray.set(anchorX,170.f,anchorZ); dir.set(0,-1,0);
            if (Pick(ray,dir,370.f,pos,n,true))
            {
                Fvector hpb, eye;
                hpb.set(poppy?0.f:.18f,poppy?-.33f:-.41f,0.f);
                eye.set(pos.x,pos.y+(poppy?3.f:6.8f),pos.z);
                UI->CurrentView().m_Camera.Set(hpb,eye);
                Msg("* [SDK view] textured ground view %.2f %.2f %.2f, poppy field=%d",eye.x,eye.y,eye.z,int(poppy));
            }
            else LTools->ZoomObject(false);
            g.Grounds.clear();
        }
    }
    UI->RedrawScene();
}
void DrawScenePreview()
{
    ImGui::TextWrapped("%s", NetAnomaly::Label("Map preview in the DX9 editor.", U(u8"Визуальный предпросмотр текущей карты (DX9). Это редактор, не клиент Lost Zone.")));
    bool quality = SdkTerrainPreview();
    if (ImGui::Checkbox(NetAnomaly::Label("Detailed terrain when stationary###sdkRelief", U(u8"Глубокий рельеф в неподвижном кадре###sdkRelief")), &quality))
        SdkSetTerrainPreview(quality);
    if (ImGui::Button(NetAnomaly::Label("Hide overlays###sdkPlainPreview", U(u8"Убрать служебные слои###sdkPlainPreview")))) ApplyLaunchView(false);
    ImGui::TextWrapped("%s", NetAnomaly::Label("Detailed relief requires the original mask, colour, normals and height for all four layers.", U(u8"Рельеф включается только там, где найдены оригинальные маска, цвет, нормали и высота всех четырёх слоёв.")));
    ImGui::TextWrapped("%s", NetAnomaly::Label("Hold RMB over the viewport and use WASD. Space rises, Ctrl descends, Shift speeds up.", U(u8"Зажми ПКМ над картой: мышь и WASD, Space вверх, Ctrl вниз, Shift быстрее.")));
}
void DrawMenu()
{
    if (ImGui::MenuItem(NetAnomaly::Label("Grass###SdkGrassOpen", U(u8"Трава###SdkGrassOpen")))) g.Open=true;
    if (ImGui::MenuItem(NetAnomaly::Label("Clean view###SdkCleanView", U(u8"Обычный вид###SdkCleanView")))) ApplyLaunchView(false);
}
static bool TextureRef(std::string_view ref)
{
    if (ref.empty() || ref.size()>120 || ref.front()=='\\' || ref.back()=='\\' ||
        ref.find("..")!=std::string_view::npos || ref.find("\\\\")!=std::string_view::npos)
        return false;
    return std::all_of(ref.begin(),ref.end(),[](char c)
    {return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'||c=='-'||c=='\\'||c==' ';});
}
static bool DdsPreview(const char* ref)
{
    if (!TextureRef(ref)) return false;
    const auto path=xr_string(ref)+".dds";
    IReader* reader=FS.r_open("$game_textures$",path.c_str());
    if (!reader) return false;
    bool ok=false;
    if (reader->elapsed()>=128)
    {
        u32 h[32];reader->r(h,sizeof(h));
        const u32 pf=h[20], four=h[21], w=h[4], he=h[3];
        const u64 data=reader->elapsed();
        const u64 blocks=u64((w+3)/4)*u64((he+3)/4);
        const bool block=(pf&4) && ((four==MAKEFOURCC('D','X','T','1') && data>=blocks*8) ||
            ((four==MAKEFOURCC('D','X','T','3')||four==MAKEFOURCC('D','X','T','5'))&&data>=blocks*16));
        const bool a8r8g8b8=(pf&0x40) && h[22]==32 && h[23]==0xff0000 &&
            h[24]==0xff00 && h[25]==0xff && h[26]==0xff000000 && data>=4*u64(w)*he;
        ok=h[0]==MAKEFOURCC('D','D','S',' ') && h[1]==124 && h[19]==32 &&
            !(h[28]&0xfe00) && w && he && w<=8192 && he<=8192 && (block||a8r8g8b8);
    }
    FS.r_close(reader);
    return ok;
}
static bool UvBounds(const EDetail& model,Fvector2& lo,Fvector2& hi)
{
    if (!model.vertices || !model.number_vertices) return false;
    lo.set(FLT_MAX,FLT_MAX);hi.set(-FLT_MAX,-FLT_MAX);
    for (u32 i=0;i<model.number_vertices;i++)
    {
        auto& v=model.vertices[i];
        if (!std::isfinite(v.u)||!std::isfinite(v.v)) return false;
        lo.x=std::min(lo.x,v.u);lo.y=std::min(lo.y,v.v);
        hi.x=std::max(hi.x,v.u);hi.y=std::max(hi.y,v.v);
    }
    return hi.x-lo.x>.0005f && hi.y-lo.y>.0005f;
}
static const char* MakeTextureVariant(EDetailManager& d,int idx,const char* tex,bool normalize)
{
    const auto* base=DetailAt(&d,idx);
    if (!CanUse(&d) || !base || !base->m_pRefs || base->m_pRefs->IsModified() ||
        base->m_pRefs->m_LoadName.empty() || !DdsPreview(tex))
        return NetAnomaly::Label("Choose an existing DDS with alpha in DXT1/3/5 or RGBA8.", U(u8"Укажи существующую DDS с альфой: DXT1/3/5 или RGBA8."));
    const auto prev=base->m_pRefs->m_LoadName;
    CEditableObject draft("grass_variant");
    if (!draft.Load(prev.c_str()) || draft.MeshCount()!=1 || draft.SurfaceCount()!=1 || draft.IsSkeleton())
        return NetAnomaly::Label("Could not load a single-material source model.", U(u8"Не удалось загрузить исходную модель с одним материалом."));
    if (normalize)
    {
        Fvector2 lo,hi;
        if (!UvBounds(*base,lo,hi) || lo.x<-.001f || lo.y<-.001f || hi.x>1.001f || hi.y>1.001f)
            return NetAnomaly::Label("UVs outside the atlas. Keep original UVs to proceed.", U(u8"UV вне атласа. Можно сохранить исходные UV."));
        auto* mesh = *draft.FirstMesh();
        std::unordered_set<Fvector2*> values;
        for (u32 fi=0;fi<mesh->GetFCount();fi++) for (int j=0;j<3;j++)
        {
            const auto vi=mesh->GetFaces()[fi].pv[j].vmref;
            auto& refs = mesh->GetVMRefs()[vi];
            if (!refs.pts || !refs.count) return NetAnomaly::Label("Missing UV coordinates.", U(u8"На модели не хватает UV."));
            auto& map=refs.pts[0];
            values.insert(&mesh->GetVMaps()[map.vmap_index]->getUV(map.index));
        }
        const float u=hi.x-lo.x,v=hi.y-lo.y;
        for (auto* p:values)
        {
            p->x=std::clamp((p->x-lo.x)/u,0.f,1.f);
            p->y=std::clamp((p->y-lo.y)/v,0.f,1.f);
        }
    }
    (*draft.FirstSurface())->m_Texture=tex;
    CMemoryWriter file;
    file.open_chunk(EOBJ_CHUNK_OBJECT_BODY);
    draft.Save(file);
    file.close_chunk();
    string_path dir{},path{};
    FS.update_path(dir,_objects_,"grass_edits");
    if (!CreateDirectoryA(dir,nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)
        return NetAnomaly::Label("Cannot access grass_edits.", U(u8"Папка grass_edits недоступна."));
    const DWORD attrs=GetFileAttributesA(dir);
    if (attrs==INVALID_FILE_ATTRIBUTES || (attrs&FILE_ATTRIBUTE_REPARSE_POINT) || !(attrs&FILE_ATTRIBUTE_DIRECTORY))
        return NetAnomaly::Label("grass_edits is not a local working folder.", U(u8"Папка grass_edits не является локальной рабочей папкой."));
    FILETIME now;
    GetSystemTimeAsFileTime(&now);
    string128 name;
    xr_sprintf(name,"grass_edits\\plant_%08x%08x",now.dwHighDateTime,now.dwLowDateTime);
    FS.update_path(path,_objects_,(xr_string(name)+".object").c_str());
    const auto out=CreateFileA(path,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if (out==INVALID_HANDLE_VALUE) return NetAnomaly::Label("Could not create the model copy.", U(u8"Не удалось создать новую копию модели."));
    DWORD wrote=0;
    bool ok=WriteFile(out,file.pointer(),file.size(),&wrote,nullptr)&&wrote==file.size();
    ok=CloseHandle(out)&&ok;
    if (!ok) {DeleteFileA(path);return NetAnomaly::Label("Could not finish writing the copy.", U(u8"Не удалось записать копию полностью."));}
    if (!FS.TryLoad(path) || !d.SwapGrassReference(idx,name))
    {
        FS.file_delete(path);
        return NetAnomaly::Label("Model validation failed. Original preserved.", U(u8"Новая модель не прошла проверку. Исходная сохранена."));
    }
    g.Species=static_cast<EDetail*>(d.objects[idx])->GetName();
    Msg("* [SDK grass] species=%d private model %s, texture=%s localUV=%d",idx,name,tex,int(normalize));
    return nullptr;
}
static void DrawTextureTool(EDetailManager& d,int idx)
{
    if (idx<0) return;
    auto* plant=static_cast<EDetail*>(d.objects[idx]);
    if (!plant->m_pRefs) return;
    const char* current=plant->GetTextureName();
    if (!ImGui::CollapsingHeader(NetAnomaly::Label("Selected species texture", U(u8"Текстура выбранного вида")))) return;
    ImGui::TextWrapped("%s",current);
    static char input[152]="";
    static bool normalize=true;
    static xr_string currentPlant;
    if (currentPlant!=plant->GetName())
    {
        currentPlant=plant->GetName();
        normalize=std::string_view(current).starts_with("__lz_detail\\");
    }
    if (ImGui::Button(NetAnomaly::Label("Choose DDS", U(u8"Выбрать DDS"))))
    {
        xr_string file;
        if (EFS.GetOpenName("$game_textures$",file,false,0,-1,"*.dds"))
        {
            string_path base{};
            FS.update_path(base,"$game_textures$","");
            char absoluteBase[MAX_PATH]{},absoluteFile[MAX_PATH]{};
            const DWORD a=GetFullPathNameA(base,MAX_PATH,absoluteBase,nullptr);
            const DWORD b=GetFullPathNameA(file.c_str(),MAX_PATH,absoluteFile,nullptr);
            if (a&&a<MAX_PATH&&b&&b<MAX_PATH&&b>a+4&&_strnicmp(absoluteBase,absoluteFile,a)==0)
            {
                auto selected=xr_string(absoluteFile+a);
                xr_strlwr(selected);
                if (selected.ends_with(".dds"))
                {
                    selected.resize(selected.size()-4);
                    if (TextureRef(selected)) xr_sprintf(input,"%s",selected.c_str());
                }
            }
        }
    }
    ImGui::InputText(NetAnomaly::Label("DDS path without extension", U(u8"Путь DDS без расширения")),input,sizeof(input));
    ImGui::Checkbox(NetAnomaly::Label("Fit UVs to a separate texture", U(u8"Подогнать UV под отдельную текстуру")),&normalize);
    if (ImGui::Button(NetAnomaly::Label("Replace for this species only", U(u8"Заменить только у этого вида"))))
    {
        auto ref=xr_string(input);xr_strlwr(ref);
        std::replace(ref.begin(),ref.end(),'/','\\');
        if (ref.ends_with(".dds")) ref.resize(ref.size()-4);
        if (const char* error=MakeTextureVariant(d,idx,ref.c_str(),normalize)) g.Status=error;
        else g.Status=NetAnomaly::Label("Created a separate model for this species. Others remain unchanged.", U(u8"Готово: отдельная модель этого вида. Остальные не изменены."));
    }
    ImGui::TextWrapped("%s",NetAnomaly::Label("The source model and shared atlas remain intact. You can undo this change.", U(u8"Исходная модель и общий атлас остаются как были. Изменение можно отменить.")));
}

void DrawPanel()
{
    if (!g.Open) return;
    ImGui::SetNextWindowSize(ImVec2(370,420),ImGuiCond_FirstUseEver);
    if (ImGui::Begin(NetAnomaly::Label("Grass###SdkGrassPanel", U(u8"Трава###SdkGrassPanel")),&g.Open))
    {
        if (ImGui::Checkbox(NetAnomaly::Label("Show grass", U(u8"Показывать траву")),&g.Visible)) {g.RedrawUntil=GetTickCount64()+1600;UI->RedrawScene();}
        ImGui::SameLine();
        if (ImGui::Checkbox(NetAnomaly::Label("Overlays", U(u8"Служебные слои")),&g.Helpers)) UI->RedrawScene();
        auto* d=Manager();
        if (!CanUse(d))
        {
            ImGui::TextWrapped("%s",NetAnomaly::Label("Open a level with editable grass.", U(u8"Открой локацию с редактируемым слоем травы.")));
            g.Active=false;
        }
        else
        {
            if (Species(d)<0) g.Species=static_cast<EDetail*>(d->objects.front())->GetName();
            if (ImGui::Checkbox(NetAnomaly::Label("Paint in viewport", U(u8"Кисть на карте")),&g.Active) && g.Active)
            {
                ExecCommand(COMMAND_CHANGE_TARGET,OBJCLASS_DO);
                ExecCommand(COMMAND_CHANGE_ACTION,etaSelect);
                g.Visible=true;
            }
            const auto idx=Species(d);
            ImGui::BeginDisabled(g.Capture);
            const auto title=idx>=0?Friendly(static_cast<EDetail*>(d->objects[idx]),idx):xr_string{};
            if (ImGui::BeginCombo(NetAnomaly::Label("Species", U(u8"Вид растения")),title.c_str()))
            {
                for (int row=0;row<int(d->objects.size());++row)
                {
                    auto* plant=static_cast<EDetail*>(d->objects[row]);
                    ImGui::PushID(row);
                    if (ImGui::Selectable(Friendly(plant,row).c_str(),g.Species==plant->GetName()))
                        g.Species=plant->GetName();
                    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s",plant->GetName());
                    ImGui::PopID();
                }
                ImGui::EndCombo();
            }
            if (ImGui::Button(NetAnomaly::Label("Paint / thicken", U(u8"Нанести / гуще")))) {g.Thin=false;g.Target=65;}
            ImGui::SameLine();
            if (ImGui::Button(NetAnomaly::Label("Thin", U(u8"Проредить")))) {g.Thin=true;g.Target=20;}
            ImGui::SameLine();
            if (ImGui::Button(NetAnomaly::Label("Erase", U(u8"Стереть")))) {g.Thin=true;g.Target=0;}
            ImGui::TextUnformatted(g.Thin?NetAnomaly::Label("Reduce the selected species to the target density", U(u8"Убирает выбранный вид до заданной густоты")):NetAnomaly::Label("Add the selected species up to the target density", U(u8"Добавляет выбранный вид до заданной густоты")));
            ImGui::SliderInt(NetAnomaly::Label("Density", U(u8"Густота")),&g.Target,0,100,"%d%%");
            ImGui::SliderFloat(NetAnomaly::Label("Radius, m", U(u8"Радиус, м")),&g.Radius,1.5f,16.f,"%.1f");
            ImGui::SliderFloat(NetAnomaly::Label("Edge softness", U(u8"Мягкость края")),&g.Soft,.05f,1.f,"%.2f");
            ImGui::TextWrapped("%s",NetAnomaly::Label("Left click on the ground. Grid spacing is 2 m. Ctrl+Z undoes a stroke. Other species are preserved.", U(u8"ЛКМ по земле. Шаг сетки 2 м. Ctrl+Z отменяет мазок целиком. Другие виды не вытесняются.")));
            DrawTextureTool(*d,idx);
            ImGui::EndDisabled();
        }
        if (!g.Status.empty()) ImGui::TextWrapped("%s",g.Status.c_str());
    }
    ImGui::End();
    if (!g.Open)
    {
        FinishStroke();g.Active=false;g.Hover=false;
    }
}
void NoteDraw(EDetailManager& d)
{
    static bool logged=false;
    if (logged || !g.Visible) return;
    if (!Scene || !Scene->valid()) return;
    static int probe=0;
    if ((++probe==1 || probe==5 || probe==30) && strstr(Core.Params,"-worldview"))
    {
        size_t active=0;
        for (auto* model:d.objects)
            for (const auto& queue:model->m_items[d.render_key]) active+=queue.size();
        const auto camera=EDevice->vCameraPosition;
        Msg("* [SDK grass] frame=%d current camera=%g/%g/%g rendered candidates=%zu snap=%zu task_done=%u",
            probe,camera.x,camera.y,camera.z,active,previewGrounds.size(),unsigned(d.task_finished.load()));
        xrLogger::FlushLog();
    }
    for (auto* object:d.objects)
    {
        auto* plant=static_cast<EDetail*>(object);
        if (!Poppy(plant)) continue;
        size_t count=0;
        for (auto& queue:plant->m_items[d.render_key]) count+=queue.size();
        if (count)
        {
            string_path virtualTexture{};
            FS.update_path(virtualTexture,"$game_textures$","det\\det_mak.dds");
            const auto* file=FS.exist(virtualTexture);
            Msg("* [SDK grass] poppy draw level=%s instances=%zu atlas=%s source=%s",
                LTools->m_LastFileName.c_str(),count,plant->GetTextureName(),
                file&&file->wrap?file->wrap:virtualTexture);
            logged=true;
            xrLogger::FlushLog();
        }
    }
}

bool AimTerrainQa()
{
    if (!CanUse(Manager())) return false;
    GroundCandidates(Manager());
    const Fvector ray = {-184.f, 175.f, -146.f};
    const Fvector down = {0.f, -1.f, 0.f};
    Fvector hit, n;
    if (!Pick(ray, down, 370.f, hit, n, true)) { g.Grounds.clear(); return false; }
    auto& camera = UI->CurrentView().m_Camera;
    camera.Set(.37f, -.68f, 0.f, hit.x, hit.y + 2.25f, hit.z);
    g.Visible = false; // expose the same real ground in the before/after.
    g.Grounds.clear();
    g.RedrawUntil = GetTickCount64() + 3500;
    Msg("* [SDK terrain QA] original ground point %.2f %.2f %.2f (grass hidden only in fixture)", hit.x,hit.y,hit.z);
    return true;
}

bool RunNativeQa()
{
    auto fail=[](int n){Msg("! [SDK grass QA] failure stage %d",n);return false;};
    if (!std::filesystem::is_regular_file("checks/lz111-grass-write-test.flag") ||
        std::filesystem::path(LTools->m_LastFileName.c_str()).stem().string()!="l01_escape") return fail(1);
    auto* d=Manager();
    if (!CanUse(d) || d->objects.size()!=35) return fail(2);
    int id=-1;
    for (int i=0;i<int(d->objects.size());++i)
        if (Poppy(static_cast<EDetail*>(d->objects[i]))) {id=i;break;}
    if (id!=32) return fail(3);
    const auto originalName=xr_string(static_cast<EDetail*>(d->objects[id])->GetName());
    const auto wantedSectors=Scene->ListObj(OBJCLASS_SECTOR).size();
    const auto wantedPortals=Scene->ListObj(OBJCLASS_PORTAL).size();
    auto sceneIntact=[=](){return Scene->ListObj(OBJCLASS_SECTOR).size()==wantedSectors &&
        Scene->ListObj(OBJCLASS_PORTAL).size()==wantedPortals;};
    g.Species=originalName;g.Radius=1.51f;g.Soft=.05f;g.Thin=true;g.Target=0;
    GroundCandidates(d);
    const int lx=SlotX(*d,-181.f),lz=SlotZ(*d,491.f);
    Fvector point{}, ray{}, dir{}, n{};
    dir.set(0,-1,0);
    int sx=-1,sz=-1;
    for (int k=0;k<=25 && sx<0;k++)
        for (int z=lz-k;z<=lz+k && sx<0;z++) for (int x=lx-k;x<=lx+k && sx<0;x++)
        {
            if (!Inside(*d,x,z)) continue;
            auto slot=d->dtSlots[Off(*d,x,z)];
            if (Channel(slot,id)<0) continue;
            ray.set((float(x)-d->dtH.offs_x+.5f)*DETAIL_SLOT_SIZE,slot.r_ybase()+3.f,
                (float(z)-d->dtH.offs_z+.5f)*DETAIL_SLOT_SIZE);
            if (Pick(ray,dir,6.f,point,n,true)) {sx=x;sz=z;}
        }
    if (sx<0) return fail(4);
    const size_t k=Off(*d,sx,sz);
    auto before=d->dtSlots[k];
    int authoredChannels=0;
    for (int i=0;i<4;i++) authoredChannels += before.r_id(i)==id;
    Msg("* [SDK grass QA] source slot index=%zu original channels for selected species=%d",k,authoredChannels);
    if (!StartAt(*d,point)) return fail(5);
    FinishStroke();
    auto erased=d->dtSlots[k];
    if (Channel(erased,id)>=0) return fail(6);
    for (int i=0;i<4;i++) if (before.r_id(i)!=id && (erased.r_id(i)!=before.r_id(i) ||
        std::memcmp(&erased.palette[i],&before.palette[i],sizeof(before.palette[i])))) return fail(7);
    Msg("* [SDK grass QA] genuine terrain ray x=%.2f y=%.2f z=%.2f slot=%zu id=%d remove/other slots PASS",
        point.x,point.y,point.z,k,id);
    Fvector undoPoint=point;
    Device.details_task.wait();
    if (!Scene->Undo() || !CanUse(Manager()) || !sceneIntact() || std::memcmp(&Manager()->dtSlots[k],&before,sizeof(before))) return fail(8);
    Device.details_task.wait();
    if (!Scene->Redo() || !CanUse(Manager()) || !sceneIntact() || std::memcmp(&Manager()->dtSlots[k],&erased,sizeof(erased))) return fail(9);
    d=Manager();
    g.Thin=false;g.Target=100;
    if (!StartAt(*d,undoPoint)) return fail(10);
    FinishStroke();
    const auto grown=d->dtSlots[k];
    const auto c=Channel(grown,id);
    if (c<0 || grown.palette[c].a0!=15 || grown.palette[c].a3!=15) return fail(11);
    Msg("* [SDK grass QA] undo, redo, new occupancy and 15/15 density PASS");
    const auto count=d->objects.size();
    const auto otherName=xr_string(static_cast<EDetail*>(d->objects[0])->GetName());
    const auto tex=xr_string(static_cast<EDetail*>(d->objects[0])->GetTextureName());
    if (const char* error=MakeTextureVariant(*d,id,"qa111\\sample_grass",true))
    {Msg("! [SDK grass QA] texture variant rejected: %s",error);return fail(12);}
    const auto variant=xr_string(static_cast<EDetail*>(d->objects[id])->GetName());
    if (!variant.starts_with("grass_edits\\") || d->objects.size()!=count ||
        xr_strcmp(static_cast<EDetail*>(d->objects[id])->GetTextureName(),"qa111\\sample_grass") ||
        otherName!=static_cast<EDetail*>(d->objects[0])->GetName() ||
        tex!=static_cast<EDetail*>(d->objects[0])->GetTextureName() ||
        std::memcmp(&d->dtSlots[k],&grown,sizeof(grown))) return fail(13);
    const auto beforeVisible=ShowGrass();g.Visible=false;
    if (ShowGrass()) return fail(14);
    g.Visible=beforeVisible;
    string_path copy{};
    FS.update_path(copy,_maps_,"qa_lz111_grass_probe_v2.level");
    if (FS.exist(copy) || GetFileAttributesA(copy)!=INVALID_FILE_ATTRIBUTES ||
        !ExecCommand(COMMAND_SAVE,xr_string(copy),0) || !FS.TryLoad(copy) ||
        !ExecCommand(COMMAND_LOAD,xr_string(copy))) return fail(15);
    LUI->LoaderEvent.wait();
    d=Manager();
    if (!CanUse(d) || !sceneIntact() || d->objects.size()!=count || variant!=static_cast<EDetail*>(d->objects[id])->GetName() ||
        xr_strcmp(static_cast<EDetail*>(d->objects[id])->GetTextureName(),"qa111\\sample_grass") ||
        tex!=static_cast<EDetail*>(d->objects[0])->GetTextureName() ||
        std::memcmp(&d->dtSlots[k],&grown,sizeof(grown))) return fail(16);
    Msg("* [SDK grass QA] separate scene save/reopen, slots, unique texture and untouched shared atlas, sectors=%zu and portals=%zu PASS",wantedSectors,wantedPortals);
    return true;
}


} // namespace SdkGrass

