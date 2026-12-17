// Compiled in UIObjectTool.cpp. No persistent collision meshes or edits to the
// asset library: all snapshots are temporary and use the full world transform.
#include "PlacementAssist.h"
#include "PlacementGeometry.h"
#include <atomic>
#include <chrono>

namespace PlacementAssist
{
namespace
{
    using PlacementGeometry::V;
    using PlacementGeometry::Bounds;
    using PlacementGeometry::Shape;
    using PlacementGeometry::finitePoint;
    using Clock = std::chrono::steady_clock;

    constexpr unsigned maxFaces = 260000;
    enum class Result { Idle, Clear, Blocked, Limited, NoRoom, Moved };
    std::atomic<const CSceneObject*> marked{nullptr};
    bool enabled=true, fixedHeight=true;
    float radius=1.f, distanceMoved=0.f;
    Result state=Result::Idle;
    Clock::time_point nextCheck{}, messageUntil{};
    const CSceneObject* lastSelected=nullptr;

    V point(const Fvector& v) { return {v.x,v.y,v.z}; }
    bool available()
    {
        if (!Scene || !UI || UI->IsLoading || !Scene->valid() || Scene->locked() ||
            UI->GetEState()!=esEditScene || Scene->IsPlayInEditor()) return false;
        auto* tool=Scene->GetTool(OBJCLASS_SCENEOBJECT);
        return tool && tool->IsEnabled() && tool->IsVisible();
    }
    bool staticMesh(CSceneObject* obj)
    {
        return obj && obj->Visible() && !obj->IsDeleted() && obj->GetReference() &&
               (obj->IsStatic() || obj->IsMUStatic()) && !obj->Motionable();
    }
    bool canMove(CSceneObject* obj)
    {
        return obj && Scene->GetTool(OBJCLASS_SCENEOBJECT)->IsEditable() &&
            !obj->Locked() && obj->Editable() && !obj->GetOwner() &&
            !obj->m_CO_Flags.test(CCustomObject::flObjectInGroup);
    }
    CSceneObject* singleSelection()
    {
        CSceneObject* selected=nullptr;
        for (auto* raw : Scene->ListObj(OBJCLASS_SCENEOBJECT))
        {
            if (!raw->Selected()) continue;
            CSceneObject* obj=static_cast<CSceneObject*>(raw);
            if (selected || !staticMesh(obj)) return nullptr;
            selected=obj;
        }
        return selected;
    }
    bool boundsOf(CSceneObject* obj,Bounds& box)
    {
        Fbox bb;
        if (obj->m_RT_Flags.test(CCustomObject::flRT_UpdateTransform) || !obj->GetBox(bb)) return false;
        box={point(bb.min),point(bb.max)};
        return finitePoint(box.lo) && finitePoint(box.hi) &&
            box.lo.x<=box.hi.x && box.lo.y<=box.hi.y && box.lo.z<=box.hi.z;
    }
    struct Neighbour
    {
        CSceneObject* object;
        Bounds world;
        Shape mesh;
    };
    struct Query
    {
        CSceneObject* object;
        Bounds world;
        Shape mesh;
        std::vector<Neighbour> neighbours;
        unsigned faces=0;
        bool incomplete=false;
        Clock::time_point deadline;
        explicit Query(CSceneObject* obj,float reach) : object(obj),
            deadline(Clock::now()+std::chrono::milliseconds(reach>0.f?650:80))
        {
            if (!boundsOf(obj,world)) { incomplete=true; return; }
            const V r{reach,reach,reach};
            const Bounds region{world.lo-r,world.hi+r};
            for (auto* raw : Scene->ListObj(OBJCLASS_SCENEOBJECT))
            {
                auto* other=static_cast<CSceneObject*>(raw);
                if (obj==other || !staticMesh(other)) continue;
                Bounds b;
                if (!boundsOf(other,b)) { incomplete=true; return; }
                if (region.overlaps(b)) neighbours.push_back({other,b,{}});
            }
        }

        bool prepare(CSceneObject* obj,Shape& out)
        {
            if (!out.nodes.empty()) return true;
            const auto* meshes=obj->Meshes();
            if (!meshes) return false;
            for (auto* part : *meshes)
            {
                if (!part || part->GetFCount()>maxFaces-faces) return false;
                faces+=part->GetFCount();
                const auto* indices=part->GetFaces();
                const auto* vertices=part->GetVertices();
                if (!indices || !vertices) return false;
                for (unsigned i=0;i<part->GetFCount();++i)
                {
                    V v[3];
                    for (int j=0;j<3;++j)
                    {
                        const auto index=indices[i].pv[j].pindex;
                        if (index>=part->GetVCount()) return false;
                        Fvector transformed;
                        obj->_Transform().transform_tiny(transformed,vertices[index]);
                        v[j]=point(transformed);
                        if (!finitePoint(v[j])) return false;
                    }
                    out.add(v[0],v[1],v[2]);
                }
            }
            return out.finish();
        }
        bool blocked(V delta)
        {
            if (incomplete) return true;
            const Bounds moved=world.moved(delta);
            for (auto& n : neighbours)
            {
                if (!moved.overlaps(n.world)) continue;
                if (Clock::now()>deadline || !prepare(object,mesh) || !prepare(n.object,n.mesh))
                {
                    incomplete=true;
                    return true;
                }
                if (mesh.overlaps(delta,n.mesh)) return true;
            }
            return false;
        }
    };

    Result inspect(CSceneObject* obj)
    {
        Query q(obj,0);
        const bool hit=q.blocked({});
        return q.incomplete ? Result::Limited : (hit ? Result::Blocked : Result::Clear);
    }

    // The same post-validation is used by the toolbar and the QA fixture.
    Result resolve(CSceneObject* obj, bool preserveHeight, float reach, bool commitUndo, float& moved)
    {
        if (!staticMesh(obj) || !canMove(obj) || reach<=0 || reach>5) return Result::Limited;
        Query q(obj,reach);
        if (!q.blocked({})) return Result::Clear;
        if (q.incomplete) return Result::Limited;
        V offset;
        const bool found=PlacementGeometry::nearest(preserveHeight,reach,[&q](V d){return q.blocked(d);},offset);
        if (q.incomplete) return Result::Limited;
        if (!found) return Result::NoRoom;
        const V old=point(obj->GetPosition());
        const V proposed=old+offset;
        // Validate the position as actually rounded at this world coordinate.
        if (!finitePoint(proposed) || q.blocked(proposed-old)) return q.incomplete?Result::Limited:Result::NoRoom;
        Fvector dest;
        dest.set(proposed.x,proposed.y,proposed.z);
        obj->SetPosition(dest);
        obj->UpdateTransform(true);
        moved=PlacementGeometry::length(proposed-old);
        if (commitUndo)
        {
            Scene->UndoSave(); // Undo restores the previous full scene snapshot.
            UI->UpdateScene();
            UI->RedrawScene();
        }
        return Result::Moved;
    }
    void setHighlight(const CSceneObject* obj)
    {
        if (marked.exchange(obj)!=obj && UI) UI->RedrawScene();
    }
    void refresh(bool force)
    {
        const auto now=Clock::now();
        if (!force && now<nextCheck) return;
        nextCheck=now+std::chrono::milliseconds(80);
        CSceneObject* obj=enabled && available()?singleSelection():nullptr;
        if (!obj)
        {
            setHighlight(nullptr);
            state=Result::Idle; lastSelected=nullptr;
            return;
        }
        if (!force && obj==lastSelected && now<messageUntil) return;
        lastSelected=obj;
        state=inspect(obj);
        setHighlight(state==Result::Blocked?obj:nullptr);
    }
}

bool IsHighlighted(const CSceneObject* object)
{
    return enabled && marked.load()==object && LTools && LTools->GetTarget()==OBJCLASS_SCENEOBJECT;
}
void Forget(const CSceneObject* object)
{
    marked.compare_exchange_strong(object,nullptr);
}
void OnFrame() { refresh(false); }

// u8 literal storage works in both the C++17 and C++20 project configurations.
#define PLACEMENT_LABEL(s) reinterpret_cast<const char*>(u8##s)
void DrawPanel()
{
    refresh(false);
    ImGui::PushID("PlacementAssist");
    if (ImGui::Checkbox(PLACEMENT_LABEL("Проверять пересечения"),&enabled)) refresh(true);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s",PLACEMENT_LABEL("Один статичный объект. Проверка видимых статичных соседей по сетке модели."));
    if (enabled)
    {
        if (state==Result::Blocked || state==Result::NoRoom)
        {
            ImGui::TextColored(ImVec4(1.f,.37f,.32f,1.f),"%s",PLACEMENT_LABEL("Есть пересечение"));
            ImGui::Checkbox(PLACEMENT_LABEL("Сохранять высоту"),&fixedHeight);
            ImGui::SetNextItemWidth(-1.f);
            ImGui::SliderFloat("##reach",&radius,0.05f,5.f,PLACEMENT_LABEL("Радиус: %.2f м"),ImGuiSliderFlags_AlwaysClamp);
            const bool allow=available() && canMove(singleSelection());
            ImGui::BeginDisabled(!allow);
            if (XRay::ImGui::Button(PLACEMENT_LABEL("Сдвинуть без пересечения"),{-0.01f,0}))
            {
                CSceneObject* obj=available()?singleSelection():nullptr;
                if (obj && canMove(obj))
                {
                    state=resolve(obj,fixedHeight,radius,true,distanceMoved);
                    setHighlight(state==Result::NoRoom?obj:nullptr);
                    messageUntil=Clock::now()+std::chrono::milliseconds(1750);
                }
            }
            ImGui::EndDisabled();
            if (!allow) ImGui::TextWrapped("%s",PLACEMENT_LABEL("Разблокируйте объект или вынесите его из группы."));
            else if (state==Result::NoRoom) ImGui::TextWrapped("%s",PLACEMENT_LABEL("Свободный вариант не найден. Увеличьте радиус."));
        }
        else if (state==Result::Moved)
            ImGui::TextColored(ImVec4(.35f,.85f,.62f,1.f),PLACEMENT_LABEL("Сдвиг: %.1f см · Ctrl+Z"),distanceMoved*100.f);
        else if (state==Result::Clear)
            ImGui::TextColored(ImVec4(.35f,.85f,.62f,1.f),"%s",PLACEMENT_LABEL("Пересечений не найдено"));
        else if (state==Result::Limited)
            ImGui::TextWrapped("%s",PLACEMENT_LABEL("Проверка неполная. Геометрия недоступна или слишком сложна. Позиция не менялась."));
        else ImGui::TextWrapped("%s",PLACEMENT_LABEL("Выберите один статичный объект."));
    }
    ImGui::PopID();
    XRay::ImGui::Separator();
}
#undef PLACEMENT_LABEL

bool RunPlacementSmoke()
{
    if (!Scene || Scene->ListObj(OBJCLASS_SCENEOBJECT).size()!=1) return false;
    auto* source=static_cast<CSceneObject*>(Scene->ListObj(OBJCLASS_SCENEOBJECT).front());
    if (!source->RefCompare("qa\\smoke_pad")) return false;
    if (source->m_RT_Flags.test(CCustomObject::flRT_UpdateTransform)) source->UpdateTransform(true);
    const V original=point(source->GetPosition());
    auto* clone=new CSceneObject(nullptr,"qa_placement_probe");
    bool pass=false;
    if (clone->SetReference(source->RefName()))
    {
        Fvector p;
        p.set(original.x+2.92f,original.y,original.z);
        clone->SetPosition(p);
        clone->UpdateTransform(true);
        const Result before=inspect(clone);
        float offset=0;
        const Result correction=resolve(clone,true,.5f,false,offset);
        const Result after=inspect(clone);
        pass=before==Result::Blocked && correction==Result::Moved && after==Result::Clear &&
            offset>.079f && offset<.083f && clone->GetPosition().y==original.y &&
            PlacementGeometry::length(point(source->GetPosition())-original)==0.f;
        Msg("[Placement QA] before=%d correction=%d after=%d metres=%.5f result=%s",
            int(before),int(correction),int(after),offset,pass?"PASS":"FAIL");
    }
    xr_delete(clone);
    return pass;
}
}

