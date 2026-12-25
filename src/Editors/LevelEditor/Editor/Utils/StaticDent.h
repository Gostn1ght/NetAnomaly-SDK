#pragma once

// Private implementation of UITopBarForm's static brush. A live library
// reference is always read-only. Undo and redo swap distinct on-disk variants.
#include <cmath>
namespace StaticDent
{
// ImGui expects UTF-8 even on a Windows-1251 build.
template<class T> static const char* Utf8(const T* s) { return reinterpret_cast<const char*>(s); }

struct Brush
{
    Fvector point;
    int side = 2;
    bool Terrain = false;
    bool Flatten = false;
    float Target = 0.f;
    float Strength = .65f;
    xr_vector<Fvector> Stroke;
    Fvector Scale{1.f, 1.f, 1.f};
    Fvector Nearest(const Fvector& P) const
    {
        Fvector Best = point;
        float Distance = FLT_MAX;
        for (const Fvector& Sample : Stroke)
        {
            const float X = (P.x - Sample.x) * Scale.x, Z = (P.z - Sample.z) * Scale.z;
            if (X * X + Z * Z < Distance)
            {
                Distance = X * X + Z * Z;
                Best = Sample;
            }
        }
        return Best;
    }
    float radius = .10f;
    float depth = .01f;
    int Axis() const { return side / 2; }
    float Front() const { return (side & 1) ? -1.f : 1.f; }
    int Across() const { return Axis() == 0 ? 2 : 0; }
    int Up() const { return Axis() == 1 ? 2 : 1; }
    float Weight(const Fvector& p) const
    {
        Fvector Delta;
        Delta.sub(p, Nearest(p));
        if (Terrain)
        {
            Delta.y = 0.f;
            Delta.mul(Scale);
        }
        const float q = 1.f - Delta.square_magnitude() / (radius * radius);
        return q > 0.f ? q * q : 0.f;
    }
    Fvector Move(Fvector p) const
    {
        const float Offset = Terrain && Flatten ? Strength * (Target - p.y) : -Front() * depth;
        p[Axis()] += Offset * Weight(p);
        return p;
    }
};

// The swept XZ bounds reject distant vertices before scanning up to 128
// samples. Non-terrain tools still use the full 3D falloff.
struct StrokeBounds
{
    Fvector Low, High;
    bool Active;

    explicit StrokeBounds(const Brush& B) : Low(B.point), High(B.point),
        Active(B.Terrain && B.Scale.x > 0.f && B.Scale.z > 0.f)
    {
        if (!Active)
        {
            return;
        }
        for (const auto& Sample : B.Stroke)
        {
            Low.min(Sample);
            High.max(Sample);
        }
        const float X = B.radius / B.Scale.x + EPS_L;
        const float Z = B.radius / B.Scale.z + EPS_L;
        Low.x -= X;
        Low.z -= Z;
        High.x += X;
        High.z += Z;
    }

    bool Contains(const Fvector& P) const
    {
        return !Active || (P.x >= Low.x && P.x <= High.x && P.z >= Low.z && P.z <= High.z);
    }
};

// LoadMesh negates authored per-corner normals' X/Z. Transform them in editor
// space by the inverse transpose of the deformation then restore file axes.
static void TransferNormals(CEditableMesh* mesh, const Brush& b, const StrokeBounds& Bounds)
{
    if (!mesh->m_Normals) return;
    const int axis = b.Axis();
    for (u32 f = 0; f < mesh->GetFCount(); ++f)
    for (u32 k = 0; k < 3; ++k)
    {
        Fvector& n = mesh->m_Normals[3 * f + k];
        Fvector g;
        const Fvector& Vertex = mesh->GetVertices()[mesh->GetFaces()[f].pv[k].pindex];
        if (!Bounds.Contains(Vertex))
        {
            // Save expects file-space normals even outside the brush.
            n.x = -n.x;
            n.z = -n.z;
            continue;
        }
        g.sub(Vertex, b.Nearest(Vertex));
        const float r2 = b.radius * b.radius;
        const float Height = Vertex.y;
        if (b.Terrain)
        {
            g.y = 0.f;
            g.mul(b.Scale);
        }
        const float q = 1.f - g.square_magnitude() / r2;
        if (q > 0.f)
        {
            // Chain rule for weights defined in world metres.
            if (b.Terrain)
            {
                g.mul(b.Scale);
            }
            if (b.Terrain && b.Flatten)
            {
                g.mul(-4.f * b.Strength * (b.Target - Height) * q / r2);
                g.y = -b.Strength * q * q;
            }
            else
            {
                g.mul(4.f * b.Front() * b.depth * q / r2);
            }
            n.mad(g, -n[axis] / (1.f + g[axis]));
            n.normalize_safe();
        }
        n.x = -n.x;
        n.z = -n.z;
    }
}

static bool SafeFaces(CEditableMesh* original, CEditableMesh* changed, const xr_vector<u8>& Moved)
{
    for (u32 f = 0; f < original->GetFCount(); ++f)
    {
        const auto& face = original->GetFaces()[f];
        if (!Moved[face.pv[0].pindex] && !Moved[face.pv[1].pindex] && !Moved[face.pv[2].pindex])
        {
            continue;
        }
        auto normal = [&](CEditableMesh* mesh)
        {
            const Fvector* v = mesh->GetVertices();
            Fvector e0, e1, n;
            e0.sub(v[face.pv[1].pindex], v[face.pv[0].pindex]);
            e1.sub(v[face.pv[2].pindex], v[face.pv[0].pindex]);
            n.crossproduct(e0, e1);
            return n;
        };
        Fvector before = normal(original), after = normal(changed);
        if (!std::isfinite(after.square_magnitude()) ||
            before.dotproduct(after) < .05f * before.square_magnitude()) return false;
    }
    return true;
}

static const char* Check(CSceneObject* item)
{
    if (!item || !item->GetReference()) return Utf8(u8"Выделите один статический объект на карте.");
    if (item->Locked() || !item->Visible() || item->GetOwner() || !item->Editable() || item->IsDeleted())
        return Utf8(u8"Выберите видимый незаблокированный объект вне группы.");
    CEditableObject* src = item->GetReference();
    if (!(src->IsStatic() || src->IsMUStatic()) || src->IsSkeleton() || !src->MeshCount())
        return Utf8(u8"Нужна статическая модель без скелета.");
    if (src->IsModified() || src->m_LoadName.empty())
        return Utf8(u8"Сначала сохраните исходный объект в библиотеке.");
    if (src->SurfaceCount() != item->m_Surfaces.size())
        return Utf8(u8"Материалы экземпляра не совпадают с моделью.");
    if (EPrefs->scene_undo_level < 2)
        return Utf8(u8"Включите минимум два шага отмены в настройках.");
    return nullptr;
}

static bool Available()
{
    return Scene && !Scene->locked() && !Scene->IsPlayInEditor() &&
        UI->GetEState() == esEditScene && !LTools->IsCompilerRunning() &&
        !LTools->IsGameRunning() && Scene->GetOTool(OBJCLASS_SCENEOBJECT)->IsEditable();
}

static CSceneObject* Selected()
{
    CSceneObject* result = nullptr;
    for (auto* object : Scene->ListObj(OBJCLASS_SCENEOBJECT))
        if (object->Selected())
        {
            if (result) return nullptr;
            result = static_cast<CSceneObject*>(object);
        }
    return result;
}

static const char* Apply(CSceneObject* item, const Brush& brush, xr_string& result)
{
    if (!Available()) return Utf8(u8"Редактирование сейчас недоступно.");
    if (const char* reason = Check(item)) return reason;
    if (brush.Terrain && (brush.side != 2 || !std::isfinite(brush.Target) ||
        !(brush.Strength > 0.f && brush.Strength <= .98f)))
    {
        return Utf8(u8"Проверьте высоту и силу кисти.");
    }
    if (brush.side < 0 || brush.side > 5 || !std::isfinite(brush.radius) || brush.radius <= 0 ||
        !std::isfinite(brush.depth) || std::abs(brush.depth * brush.Scale.y) > .36f * brush.radius)
        return Utf8(u8"Проверьте размер и глубину кисти.");
    CEditableObject* src = item->GetReference();
    xr_vector<CSector*> Sectors;
    for (auto* Mesh : src->Meshes())
    {
        CSector* Sector = PortalUtils.FindSector(item, Mesh);
        if (Sector && (Sector->Locked() || !Sector->Editable()))
        {
            return Utf8(u8"Сектор заблокирован.");
        }
        Sectors.push_back(Sector);
    }

    // Save(IWriter&) changes the dirty flag, hence the separate disk-loaded draft.
    CEditableObject draft("dent_preview");
    if (!draft.Load(src->m_LoadName.c_str()) || draft.MeshCount() != src->MeshCount() ||
        draft.SurfaceCount() != src->SurfaceCount() || draft.IsSkeleton())
        return Utf8(u8"Не удалось открыть исходник.");

    const StrokeBounds Bounds(brush);
    u32 count = 0;
    for (int i = 0; i < draft.MeshCount(); ++i)
    {
        CEditableMesh* m = draft.Meshes()[i];
        CEditableMesh* old = src->Meshes()[i];
        if (old->GetVCount() != m->GetVCount() || old->GetFCount() != m->GetFCount() ||
            memcmp(old->GetVertices(), m->GetVertices(), sizeof(Fvector) * m->GetVCount()) ||
            memcmp(old->GetFaces(), m->GetFaces(), sizeof(st_Face) * m->GetFCount()))
            return Utf8(u8"Обновите изменившуюся модель перед правкой.");
        TransferNormals(m, brush, Bounds);
        xr_vector<u8> Moved(m->GetVCount(), 0);
        for (u32 v = 0; v < m->GetVCount(); ++v)
        {
            Fvector& p = m->Vertices()[v];
            if (!Bounds.Contains(p))
            {
                continue;
            }
            const Fvector next = brush.Move(p);
            if (next[brush.Axis()] != p[brush.Axis()])
            {
                Moved[v] = 1;
                ++count;
            }
            p = next;
        }
        if (!SafeFaces(old, m, Moved)) return Utf8(u8"Грань вывернулась. Уменьшите глубину или увеличьте радиус.");
        m->RecomputeBBox();
    }
    if (!count) return Utf8(u8"Кисть не сдвинула ни одной вершины.");
    draft.UpdateBox();
    draft.m_objectFlags.set(CEditableObject::eoMultipleUsage | CEditableObject::eoUsingLOD, false);
    draft.m_LODs = "";
    for (int i = 0; i < draft.SurfaceCount(); ++i)
    {
        // Preserve per-instance materials. Never copy rendering/image pointers.
        CSurface* to = draft.Surfaces()[i];
        CSurface* from = item->m_Surfaces[i];
        if (to->m_Name != from->m_Name) return Utf8(u8"Порядок материалов изменился.");
        to->m_Texture = from->m_Texture;
        to->m_VMap = from->m_VMap;
        to->m_ShaderName = from->m_ShaderName;
        to->m_ShaderXRLCName = from->m_ShaderXRLCName;
        to->m_GameMtlName = from->m_GameMtlName;
        to->m_Flags = from->m_Flags;
        to->m_dwFVF = from->m_dwFVF;
    }
    CMemoryWriter bytes;
    bytes.open_chunk(EOBJ_CHUNK_OBJECT_BODY);
    draft.Save(bytes);
    bytes.close_chunk();
    string_path dir = {}, file = {};
    FS.update_path(dir, _objects_, "edits");
    if (!CreateDirectoryA(dir, nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
        return Utf8(u8"Нет доступа к rawdata\\objects\\edits.");
    const DWORD attrs = GetFileAttributesA(dir);
    if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & FILE_ATTRIBUTE_REPARSE_POINT) ||
        !(attrs & FILE_ATTRIBUTE_DIRECTORY)) return Utf8(u8"Папка edits недоступна или является ссылкой.");
    FILETIME now;
    GetSystemTimeAsFileTime(&now);
    string128 name;
    xr_sprintf(name, brush.Stroke.empty() ? "edits\\dent_%08x%08x" : "edits\\land_brush_%08x%08x", now.dwHighDateTime, now.dwLowDateTime);
    xr_string rel = xr_string(name) + ".object";
    FS.update_path(file, _objects_, rel.c_str());
    if (FS.exist(file)) return Utf8(u8"Это имя уже занято. Повторите ещё раз.");
    HANDLE out = CreateFileA(file, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (out == INVALID_HANDLE_VALUE) return Utf8(u8"Не удалось создать файл варианта.");
    DWORD wrote = 0;
    bool ok = WriteFile(out, bytes.pointer(), bytes.size(), &wrote, nullptr) && wrote == bytes.size();
    ok = CloseHandle(out) && ok;
    if (!ok) { DeleteFileA(file); return Utf8(u8"Не удалось записать вариант. Проверьте место на диске."); }

    FS.rescan_path(dir, true, false);
    // Keep a live library reference throughout the swap.
    CEditableObject* next = Lib.CreateEditObject(name);
    if (!next)
    {
        FS.file_delete(file);
        return Utf8(u8"Не удалось загрузить вариант. Исходная ссылка сохранена.");
    }
    xr_string previous = item->RefName();
    if (Scene->GetUndoCount() == 0) Scene->UndoSave();
    // Keep the original mesh pointers alive until every sector has been rebound.
    auto* Pinned = Lib.CreateEditObject(previous.c_str());
    const bool swapped = Pinned == src && next->MeshCount() == src->MeshCount() &&
        item->SetReference(name) == next;
    if (swapped)
    {
        for (u32 I = 0; I < Sectors.size(); ++I)
        {
            if (Sectors[I])
            {
                Sectors[I]->RebindMesh(item, src->Meshes()[I], next->Meshes()[I]);
                Scene->GetOTool(OBJCLASS_SECTOR)->SetChanged(true);
            }
        }
    }
    else
    {
        item->SetReference(previous.c_str());
    }
    if (Pinned)
    {
        Lib.RemoveEditObject(Pinned);
    }
    Lib.RemoveEditObject(next);
    if (!swapped) return Utf8(u8"Исходная модель восстановлена.");
    item->UpdateTransform(true);
    Scene->GetOTool(OBJCLASS_SCENEOBJECT)->SetChanged(true);
    Scene->UndoSave();
    UI->UpdateScene();
    Tools->UpdateProperties();
    result = name;
    Msg("* [DENT] %s -> %s : %u vertices", previous.c_str(), name, count);
    return nullptr;
}

// Orthographic picking snaps to an actual vertex. At coincident projections
// prefer the frontmost vertex. The opposite side button flips the choice.
static void Aim(Brush& b, CEditableObject* obj, float x, float y)
{
    float nearest = 1.e30f, front = -1.e30f;
    for (auto* mesh : obj->Meshes())
    for (u32 j = 0; j < mesh->GetVCount(); ++j)
    {
        const Fvector& p = mesh->GetVertices()[j];
        const float u = p[b.Across()] - x, v = p[b.Up()] - y;
        const float d = u * u + v * v, z = b.Front() * p[b.Axis()];
        if (d < nearest || (d == nearest && z > front))
        {
            b.point = p;
            nearest = d;
            front = z;
        }
    }
}

static void Preview(Brush& b, CEditableObject* obj, const Fvector& center,
    const Fvector& size, bool profile)
{
    const int u = b.Across(), v = profile ? b.Axis() : b.Up();
    const float h = ImGui::GetFontSize() * (profile ? 6.0f : 11.0f);
    const float w = (std::max)(16.f, ImGui::GetContentRegionAvail().x);
    const float span = size[v] + (profile ? std::abs(b.depth) * 2.f : 0.f);
    const float zoom = 0.84f * (std::min)(w / (std::max)(size[u], .001f),
        h / (std::max)(span, .001f));
    const float sign = profile ? b.Front() : 1.f;
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const ImVec2 mid(origin.x + w * .5f, origin.y + h * .5f);
    const ImVec2 end(origin.x + w, origin.y + h);
    auto screen = [&](Fvector p) {
        return ImVec2(mid.x + (p[u] - center[u]) * zoom,
            mid.y - sign * (p[v] - center[v]) * zoom);
    };
    ImGui::InvisibleButton(profile ? "##dentProfile" : "##dentMap", ImVec2(w, h));
    if (!profile)
    {
        if (ImGui::IsItemHovered()) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        if (ImGui::IsItemActive() && ImGui::IsMouseDown(ImGuiMouseButton_Left))
        {
            const ImVec2 mouse = ImGui::GetMousePos();
            Aim(b, obj, center[u] + (mouse.x - mid.x) / zoom, center[v] - (mouse.y - mid.y) / zoom);
        }
    }
    auto* list = ImGui::GetWindowDrawList();
    list->AddRectFilled(origin, end, IM_COL32(19, 26, 34, 255), 6.f);
    list->PushClipRect(origin, end, true);
    for (int i = 1; i < 10; ++i)
    {
        float x = origin.x + w * i * .1f;
        list->AddLine(ImVec2(x, origin.y), ImVec2(x, end.y), IM_COL32(46, 60, 75, 135));
    }
    list->AddLine(ImVec2(origin.x, mid.y), ImVec2(end.x, mid.y), IM_COL32(78, 91, 108, 155));
    const ImU32 warm = IM_COL32(255, 170, 55, 240);
    const ImU32 cool = IM_COL32(160, 194, 214, 110);
    // Bound the preview's draw-list budget on large assets. Picking and the
    // deformation always use the full mesh.
    u32 faces = 0, index = 0;
    for (auto* m : obj->Meshes()) faces += m->GetFCount();
    const u32 step = 1 + faces / 780;
    for (auto* m : obj->Meshes())
    {
        const Fvector* verts = m->GetVertices();
        for (u32 i = 0; i < m->GetFCount(); ++i, ++index)
        {
            if (index % step) continue;
            const auto& f = m->GetFaces()[i];
            for (int k = 0; k < 3; ++k)
            {
                const Fvector& a = verts[f.pv[k].pindex];
                const Fvector& p = verts[f.pv[(k + 1) % 3].pindex];
                const bool affected = b.Weight(a) + b.Weight(p) > 0;
                if (profile && affected)
                    list->AddLine(screen(b.Move(a)), screen(b.Move(p)), warm, 1.5f);
                else
                    list->AddLine(screen(a), screen(p), affected ? warm : cool);
            }
        }
    }
    const ImVec2 at = screen(b.point);
    if (!profile)
    {
        list->AddCircleFilled(at, b.radius * zoom, IM_COL32(255, 157, 36, 36), 48);
        list->AddCircle(at, b.radius * zoom, warm, 48, 1.6f);
    }
    else
    {
        list->AddLine(at, screen(b.Move(b.point)), IM_COL32(242, 242, 242, 230), 2.f);
        list->AddCircleFilled(screen(b.Move(b.point)), 3.5f, warm);
    }
    list->AddCircleFilled(at, 3.5f, IM_COL32(255, 255, 255, 255));
    list->PopClipRect();
}

static bool open = false;
static void Draw()
{
    if (!open) return;
    const float em = ImGui::GetFontSize();
    ImGui::SetNextWindowSize(ImVec2(em * 28, em * 36), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin(NetAnomaly::Label("Terrain and mesh###StaticDentPanel", Utf8(u8"Рельеф и форма###StaticDentPanel")), &open))
    {
        ImGui::End();
        return;
    }
    ImGui::PushTextWrapPos(0);
    static Brush b;
    static xr_string lastRef, status;
    static bool error = false;
    CSceneObject* item = Available() ? Selected() : nullptr;
    if (const char* reason = Check(item))
    {
        ImGui::TextUnformatted(reason);
        lastRef.clear();
        status.clear();
    }
    else
    {
        CEditableObject* obj = item->GetReference();
        Fvector center, size;
        obj->GetBox().getcenter(center);
        obj->GetBox().getsize(size);
        const float length = (std::max)(.02f, (std::max)(size.x, (std::max)(size.y, size.z)));
        if (lastRef != item->RefName())
        {
            lastRef = item->RefName();
            status.clear();
            b.radius = length * .15f;
            b.depth = b.radius * .09f;
            Aim(b, obj, center[b.Across()], center[b.Up()]);
            b.Target = b.point.y;
        }
        ImGui::TextUnformatted(Platform::ANSI_TO_UTF8(item->GetName()).c_str());
        if (ImGui::Checkbox(NetAnomaly::Label("Terrain XZ", Utf8(u8"Рельеф XZ")), &b.Terrain))
        {
            b.side = 2;
            Aim(b, obj, center.x, center.z);
            b.Target = b.point.y;
        }
        if (b.Terrain)
        {
            ImGui::SameLine();
            ImGui::Checkbox(NetAnomaly::Label("Flatten", Utf8(u8"Выравнивание")), &b.Flatten);
            ImGui::TextDisabled(NetAnomaly::Label("Pick a vertex on the top view. Local Y.", Utf8(u8"Выберите вершину на плане. Высота по локальной Y.")));
        }
        else
        {
            ImGui::TextDisabled(Utf8(u8"Выберите сторону, затем точку на сетке"));
            ImGui::SetNextItemWidth(-1);
            if (ImGui::Combo("##dentSide", &b.side,
                Utf8(u8"Справа  +X\0Слева  -X\0Сверху  +Y\0Снизу  -Y\0Со стороны +Z\0Со стороны -Z\0")))
            {
                Aim(b, obj, center[b.Across()], center[b.Up()]);
            }
        }
        Preview(b, obj, center, size, false);
        ImGui::TextDisabled(Utf8(u8"Профиль после правки"));
        Preview(b, obj, center, size, true);
        ImGui::SetNextItemWidth(em * 16);
        ImGui::SliderFloat(Utf8(u8"Радиус, м"), &b.radius, (std::max)(.001f, length * .002f),
            length * .8f, "%.3f", ImGuiSliderFlags_AlwaysClamp);
        const float bound = b.radius * .35f;
        b.depth = (std::max)(-bound, (std::min)(bound, b.depth));
        if (b.Terrain && b.Flatten)
        {
            ImGui::DragFloat(NetAnomaly::Label("Target Y", Utf8(u8"Высота Y")), &b.Target, .05f, -10000.f, 10000.f);
            if (ImGui::SmallButton(NetAnomaly::Label("Sample Y", Utf8(u8"Взять высоту точки"))))
            {
                b.Target = b.point.y;
            }
            ImGui::SliderFloat(NetAnomaly::Label("Strength", Utf8(u8"Сила")), &b.Strength, .01f, .98f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        }
        else if (b.Terrain)
        {
            float Rise = -b.depth;
            if (ImGui::SliderFloat(NetAnomaly::Label("Raise / lower", Utf8(u8"Подъём / спуск")), &Rise, -bound, bound, "%+.3f", ImGuiSliderFlags_AlwaysClamp))
            {
                b.depth = -Rise;
            }
        }
        else
        {
            ImGui::SetNextItemWidth(em * 16);
            ImGui::SliderFloat(Utf8(u8"Глубина, м"), &b.depth, -bound, bound,
                "%+.3f", ImGuiSliderFlags_AlwaysClamp);
            ImGui::TextDisabled(Utf8(u8"Плюс — продавить, минус — вытянуть."));
        }
        u32 moved = 0, total = 0;
        for (auto* m : obj->Meshes())
        {
            total += m->GetVCount();
            for (u32 i = 0; i < m->GetVCount(); ++i)
                if (b.Weight(m->GetVertices()[i]) > 0) ++moved;
        }
        ImGui::Text(Utf8(u8"В зоне кисти: %u из %u вершин"), moved, total);
        ImGui::BeginDisabled(!moved || (!(b.Terrain && b.Flatten) && b.depth == 0.f));
        if (ImGui::Button(Utf8(u8"Применить к копии")))
        {
            xr_string ref;
            if (const char* issue = Apply(item, b, ref)) { status = issue; error = true; }
            else
            {
                lastRef = ref;
                b.point = b.Move(b.point);
                status = xr_string(Utf8(u8"Готово: ")) + ref;
                error = false;
            }
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button(Utf8(u8"Сброс"))) { lastRef.clear(); status.clear(); }
        if (!status.empty())
            ImGui::TextColored(error ? ImVec4(1.f,.55f,.42f,1.f) : ImVec4(.4f,.91f,.69f,1.f),
                "%s", status.c_str());
        ImGui::TextDisabled(Utf8(u8"Меняется только этот экземпляр. Ctrl+Z вернёт исходник. Вариант останется в objects\\edits."));
    }
    ImGui::PopTextWrapPos();
    ImGui::End();
}

static bool Smoke()
{
    if (!Available() || Scene->ObjCount(OBJCLASS_SCENEOBJECT) != 1) return false;
    auto first = []() -> CSceneObject* {
        auto& list = Scene->ListObj(OBJCLASS_SCENEOBJECT);
        return list.size() == 1 ? static_cast<CSceneObject*>(list.front()) : nullptr;
    };
    auto* item = first();
    if (!item || !item->RefCompare("qa\\smoke_pad")) return false;
    if (auto* issue = Check(item)) { Msg("! [DENT] check: %s", issue); return false; }
    auto* original = item->GetReference();
    if (original->MeshCount() != 1 || original->Meshes()[0]->GetVCount() != 8) return false;
    Brush brush;
    brush.radius = .05f;
    brush.depth = .012f;
    Aim(brush, original, 1.5f, 1.5f);
    const Fvector originalPoint = brush.point;
    auto contains = [&](CSceneObject* obj, Fvector expected) {
        if (!obj || !obj->GetReference()) return false;
        for (auto* mesh : obj->GetReference()->Meshes())
            for (u32 j=0; j<mesh->GetVCount(); ++j)
                if (mesh->GetVertices()[j].distance_to_sqr(expected) < 1.e-10f) return true;
        return false;
    };
    Scene->UndoSave();
    xr_string result;
    if (const char* issue = Apply(item, brush, result))
    {
        Msg("! [DENT] apply: %s", issue);
        return false;
    }
    const Fvector movedPoint = brush.Move(originalPoint);
    if (!item->RefCompare(result.c_str()) || !contains(item, movedPoint) ||
        contains(item, originalPoint) || !Scene->Undo()) return false;
    LUI->LoaderEvent.wait();
    auto* old = first();
    if (!old || !old->RefCompare("qa\\smoke_pad") || !contains(old, originalPoint) ||
        contains(old, movedPoint) || !Scene->Redo()) return false;
    LUI->LoaderEvent.wait();
    auto* after = first();
    return after && after->RefCompare(result.c_str()) && contains(after, movedPoint);
}
} // namespace StaticDent
