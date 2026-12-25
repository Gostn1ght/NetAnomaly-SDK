#include "stdafx.h"
#include "TerrainMaterialView.h"
#include <algorithm>
#include <cmath>

namespace
{
constexpr unsigned MapCount = 12;
constexpr char VertexShader[] = R"hlsl(
row_major float4x4 ViewProjection : register(c0);
float4 TerrainOrigin : register(c4);

struct BuiltVertex
{
    float4 clip : POSITION0;
    float3 pos : TEXCOORD0;
    float3 normal : TEXCOORD1;
    float4 weights : TEXCOORD2;
    float2 tile : TEXCOORD3;
};

BuiltVertex main(float3 pos : POSITION0, float3 normal : NORMAL0, float4 weights : COLOR0)
{
    BuiltVertex o;
    o.clip = mul(float4(pos, 1.0), ViewProjection);
    o.pos = pos;
    o.normal = normal;
    o.weights = weights;
    o.tile = (pos.xz + TerrainOrigin.xx) * float2(1.0, -1.0);
    return o;
}
)hlsl";

constexpr char PixelShader[] = R"hlsl(
float4 Camera : register(c0);
// x = repetitions per metre, y = normal strength, z = height in metres, w = diffuse present
float4 Settings[4] : register(c1);
// rgb = colour for an untextured layer
float4 Tint[4] : register(c5);
// xy = one height texel's size in UV, zw = one diffuse texel's size
float4 Texel[4] : register(c9);
sampler2D A0 : register(s0);
sampler2D A1 : register(s1);
sampler2D A2 : register(s2);
sampler2D A3 : register(s3);
sampler2D N0 : register(s4);
sampler2D N1 : register(s5);
sampler2D N2 : register(s6);
sampler2D N3 : register(s7);
sampler2D H0 : register(s8);
sampler2D H1 : register(s9);
sampler2D H2 : register(s10);
sampler2D H3 : register(s11);

void Combine(float weight, float2 tile, float2 tileDx, float2 tileDy, float2 drift,
    float4 settings, float4 tint, float4 texel, sampler2D albedo, sampler2D normals, sampler2D heightTex,
    inout float3 colour, inout float3 tangent)
{
    [branch] if (weight > 0.00001)
    {
        float2 uv = tile * settings.x;
        float2 du = tileDx * settings.x;
        float2 dv = tileDy * settings.x;
        float2 hNormal = 0.0;
        [branch] if (settings.z > 0.0)
        {
            // The height texture is linear. Use explicit gradients to keep
            // mip selection and derivatives valid inside the layer branches.
            float2 hUV = uv + 0.5 * texel.xy;
            float h = tex2Dgrad(heightTex, hUV, du, dv).r;
            float2 d = max(texel.xy, min(abs(du) + abs(dv), 0.125));
            float hx = tex2Dgrad(heightTex, hUV + float2(d.x, 0), du, dv).r;
            float hy = tex2Dgrad(heightTex, hUV + float2(0, d.y), du, dv).r;
            float amp = settings.x * settings.z;
            hNormal = clamp(float2(h - hx, hy - h) * amp / d, -1.0, 1.0);
            uv -= drift * (h - 0.5) * amp;
        }

        float3 rgb = tint.rgb;
        [branch] if (settings.w > 0.0)
            rgb = tex2Dgrad(albedo, uv + 0.5 * texel.zw, du, dv).rgb;

        float3 n = float3(0, 0, 1);
        [branch] if (settings.y > 0.0)
        {
            n = tex2Dgrad(normals, uv, du, dv).rgb * 2.0 - 1.0;
            n.xy *= settings.y;
            n.z = max(n.z, 0.1);
        }
        n.xy += hNormal;
        colour += rgb * weight;
        tangent += normalize(n) * weight;
    }
}

float4 main(float3 pos : TEXCOORD0, float3 n : TEXCOORD1,
    float4 weights : TEXCOORD2, float2 tile : TEXCOORD3) : COLOR0
{
    float sum = dot(weights, float4(1, 1, 1, 1));
    float4 w = sum > 0.0001 ? weights / sum : float4(1,0,0,0);
    float3 base = normalize(n);
    float3 right = normalize(float3(max(base.y, .01), -base.x, 0));
    // Image-up is +Z because image V decreases with world Z.
    float3 up = cross(right, base);
    float3 view = normalize(Camera.xyz - pos + float3(0, .000001, 0));
    float2 drift = clamp(float2(dot(view, right), -dot(view, up)) / max(dot(view, base), 0.25), -2.0, 2.0);
    float2 dx = ddx(tile), dy = ddy(tile);
    float3 colour = 0.0, t = 0.0;
    Combine(w.x, tile, dx, dy, drift, Settings[0], Tint[0], Texel[0], A0, N0, H0, colour, t);
    Combine(w.y, tile, dx, dy, drift, Settings[1], Tint[1], Texel[1], A1, N1, H1, colour, t);
    Combine(w.z, tile, dx, dy, drift, Settings[2], Tint[2], Texel[2], A2, N2, H2, colour, t);
    Combine(w.w, tile, dx, dy, drift, Settings[3], Tint[3], Texel[3], A3, N3, H3, colour, t);
    float3 normal = normalize(t.x * right + t.y * up + t.z * base);
    float lighting = 0.3 + 0.7 * saturate(dot(normal, normalize(float3(.45, 1.0, .3))));
    return float4(colour * lighting, 1);
}
)hlsl";

template<class T> void Drop(T*& ptr)
{
    if (ptr) { ptr->Release(); ptr = nullptr; }
}

struct Source
{
    const U32Vec* pixels;
    const xr_string* ref;
    u32 width, height;
    bool Valid() const
    {
        return width && height && width <= 8192 && height <= 8192 &&
            pixels->size() == size_t(width) * height;
    }
};

// For NPOT-only legacy adapters floor to a power of two; use a filtered
// resample so the art still tiles once at the configured metre interval.
u32 FloorPow2(u32 n)
{
    u32 p = 1;
    while (p <= n / 2) p *= 2;
    return p;
}

struct Size { u32 x, y; };
Size Fit(const Source& src, const D3DCAPS9& caps, u32 limit)
{
    u32 w = (std::min)({ src.width, limit, u32(caps.MaxTextureWidth) });
    u32 h = (std::min)({ src.height, limit, u32(caps.MaxTextureHeight) });
    if (caps.TextureCaps & D3DPTEXTURECAPS_POW2)
    {
        w = FloorPow2(w);
        h = FloorPow2(h);
    }
    if (caps.TextureCaps & D3DPTEXTURECAPS_SQUAREONLY)
        h = w = (std::min)(w, h);
    // A genuinely degenerate cap should never result in a giant resource.
    return { (std::max)(1u, w), (std::max)(1u, h) };
}

void Downsample(const u32* in, u32 iw, u32 ih, U32Vec& dst, u32 w, u32 h)
{
    dst.resize(size_t(w) * h);
    for (u32 y = 0; y < h; ++y)
    {
        const u32 y0 = y * ih / h, y1 = (y + 1) * ih / h;
        for (u32 x = 0; x < w; ++x)
        {
            const u32 x0 = x * iw / w, x1 = (x + 1) * iw / w;
            u64 r = 0, g = 0, b = 0;
            for (u32 sy = y0; sy < y1; ++sy)
            for (u32 sx = x0; sx < x1; ++sx)
            {
                const u32 c = in[size_t(sy) * iw + sx];
                r += (c >> 16) & 255;
                g += (c >> 8) & 255;
                b += c & 255;
            }
            const u32 n = (y1 - y0) * (x1 - x0);
            dst[size_t(y) * w + x] = color_rgba(u32((r+n/2)/n), u32((g+n/2)/n), u32((b+n/2)/n), 255);
        }
    }
}

IDirect3DTexture9* Upload(IDirect3DDevice9* device, const Source& src, Size dim)
{
    IDirect3DTexture9* texture = nullptr;
    if (FAILED(device->CreateTexture(dim.x, dim.y, 0, 0, D3DFMT_X8R8G8B8,
        D3DPOOL_MANAGED, &texture, nullptr))) return nullptr;

    const u32* pixels = src.pixels->data();
    u32 w = src.width, h = src.height;
    U32Vec current, next;
    for (u32 mip = 0; mip < texture->GetLevelCount(); ++mip)
    {
        if (w != dim.x || h != dim.y)
        {
            Downsample(pixels, w, h, next, dim.x, dim.y);
            current.swap(next);
            pixels = current.data();
            w = dim.x; h = dim.y;
        }
        D3DLOCKED_RECT lock{};
        if (FAILED(texture->LockRect(mip, &lock, nullptr, 0)))
        {
            Drop(texture);
            return nullptr;
        }
        for (u32 y = 0; y < h; ++y)
            memcpy(static_cast<char*>(lock.pBits) + size_t(y) * lock.Pitch,
                pixels + size_t(y) * w, size_t(w) * sizeof(u32));
        if (FAILED(texture->UnlockRect(mip)))
        {
            Drop(texture);
            return nullptr;
        }
        dim.x = (std::max)(1u, w / 2);
        dim.y = (std::max)(1u, h / 2);
    }
    return texture;
}
} // namespace


CTerrainMaterialView::~CTerrainMaterialView() { Release(); }

void CTerrainMaterialView::End()
{
    m_active = false;
    if (m_restore)
    {
        // DrawPrimitiveUP clears stream 0. Restore it explicitly, even on an
        // older driver that doesn't include stream metadata in its state block.
        const HRESULT hr = m_restore->Apply();
        if (m_streamSaved)
        {
            m_device->SetStreamSourceFreq(0, m_streamFreq);
            m_device->SetStreamSource(0, m_stream, m_streamOffset, m_streamStride);
        }
        if (FAILED(hr) && hr != D3DERR_DEVICELOST)
            Msg("! [Terrain material] Couldn't restore DX9 state (%08x)", u32(hr));
        Drop(m_restore);
    }
    Drop(m_stream);
    m_streamSaved = false;
}

void CTerrainMaterialView::Release()
{
    End();
    for (auto& map : m_maps)
    {
        Drop(map.Texture);
        map = {};
    }
    Drop(m_decl);
    Drop(m_vs);
    Drop(m_ps);
    m_device = nullptr;
    m_attempted = m_drew = m_logged = false;
}

bool CTerrainMaterialView::Init(IDirect3DDevice9* device)
{
    if (device != m_device)
    {
        Release();
        m_device = device;
    }
    if (!device) return false;
    if (m_attempted) return m_decl && m_vs && m_ps;
    m_attempted = true;
    if (FAILED(device->GetDeviceCaps(&m_caps)) || m_caps.VertexShaderVersion < D3DVS_VERSION(3, 0) ||
        m_caps.PixelShaderVersion < D3DPS_VERSION(3, 0) || !GRHI->ShaderCompiler)
        return false;

    auto build = [](const char* src, size_t len, const char* profile, xr_vector<u8>& code)
    {
        xr_vector<u8> errors;
        const HRESULT hr = GRHI->BuildShader("", src, len, "TerrainMaterialView", nullptr, nullptr,
            "main", profile, 0, 0, code, errors);
        if (FAILED(hr))
            Msg("! [Terrain material] %s compile: %s", profile,
                errors.empty() ? "(no diagnostics)" : reinterpret_cast<const char*>(errors.data()));
        return SUCCEEDED(hr) && !code.empty();
    };
    xr_vector<u8> vs, ps;
    if (!build(VertexShader, sizeof(VertexShader) - 1, "vs_3_0", vs) ||
        !build(PixelShader, sizeof(PixelShader) - 1, "ps_3_0", ps))
        return false;

    const D3DVERTEXELEMENT9 layout[] = {
        { 0, WORD(offsetof(Vertex, Position)), D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
        { 0, WORD(offsetof(Vertex, Normal)), D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0 },
        { 0, WORD(offsetof(Vertex, Weights)), D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0 },
        D3DDECL_END()
    };
    if (FAILED(device->CreateVertexDeclaration(layout, &m_decl)) ||
        FAILED(device->CreateVertexShader(reinterpret_cast<const DWORD*>(vs.data()), &m_vs)) ||
        FAILED(device->CreatePixelShader(reinterpret_cast<const DWORD*>(ps.data()), &m_ps)))
    {
        Drop(m_decl);
        Drop(m_vs);
        Drop(m_ps);
        Msg("! [Terrain material] DX9 shader objects unavailable, using the CPU preview");
        return false;
    }
    return true;
}

bool CTerrainMaterialView::Bind(const CTerrainData& data)
{
    Source sources[MapCount]{};
    for (unsigned i = 0; i < CTerrainData::LayerCount; ++i)
    {
        const auto& l = data.Layers[i];
        sources[i] = { &l.Pixels, &l.Texture, l.Width, l.Height };
        sources[i + 4] = { &l.NormalPixels, &l.NormalTexture, l.NormalWidth, l.NormalHeight };
        sources[i + 8] = { &l.HeightPixels, &l.HeightTexture, l.HeightWidth, l.HeightHeight };
    }

    // One 4K albedo/normal/height triplet fits; huge collections lose preview
    // resolution uniformly before allocation. The raw/exported maps are unchanged.
    u32 limit = 4096;
    constexpr u64 budget = 256ull * 1024 * 1024;
    for (; limit > 512; limit /= 2)
    {
        u64 bytes = 0;
        for (auto& s : sources)
        {
            if (!s.Valid()) continue;
            const auto dim = Fit(s, m_caps, limit);
            bytes += u64(dim.x) * dim.y * 16 / 3;
        }
        if (bytes <= budget) break;
    }

    // Drop previous large maps before uploading replacements; during a scene
    // swap the two terrain projects need not occupy video memory together.
    for (unsigned i = 0; i < MapCount; ++i)
    {
        auto& m = m_maps[i];
        const auto& s = sources[i];
        const Size dim = s.Valid() ? Fit(s, m_caps, limit) : Size{ 0, 0 };
        const auto* pixels = dim.x ? s.pixels->data() : nullptr;
        if (m.Pixels != pixels || (pixels && (m.Ref != *s.ref || m.SourceW != s.width ||
            m.SourceH != s.height || m.W != dim.x || m.H != dim.y)))
        {
            Drop(m.Texture);
            m = {};
        }
    }

    for (unsigned i = 0; i < MapCount; ++i)
    {
        auto& m = m_maps[i];
        const auto& s = sources[i];
        if (!s.Valid()) continue;
        if (!m.Pixels)
        {
            const Size dim = Fit(s, m_caps, limit);
            m.Pixels = s.pixels->data();
            m.Ref = *s.ref;
            m.SourceW = s.width; m.SourceH = s.height;
            m.W = dim.x; m.H = dim.y;
            m.Texture = Upload(m_device, s, dim);
            if (!m.Texture)
                Msg("! [Terrain material] DX9 couldn't upload %ux%u map %s", dim.x, dim.y, m.Ref.c_str());
        }
        if (!m.Texture) return false;
    }

    auto* device = m_device;
    if (FAILED(device->CreateStateBlock(D3DSBT_ALL, &m_restore)) ||
        FAILED(m_restore->Capture())) return false;
    // Capture before the pass changes bindings, regardless of partial failure.
    if (FAILED(device->GetStreamSource(0, &m_stream, &m_streamOffset, &m_streamStride)) ||
        FAILED(device->GetStreamSourceFreq(0, &m_streamFreq))) return false;
    m_streamSaved = true;

    const std::pair<D3DRENDERSTATETYPE, DWORD> states[] = {
        { D3DRS_ZENABLE, D3DZB_TRUE }, { D3DRS_ZWRITEENABLE, TRUE },
        { D3DRS_ZFUNC, D3DCMP_LESSEQUAL }, { D3DRS_CULLMODE, D3DCULL_NONE },
        { D3DRS_FILLMODE, EDevice->dwFillMode == D3DFILL_WIREFRAME ? D3DFILL_WIREFRAME : D3DFILL_SOLID }, { D3DRS_ALPHABLENDENABLE, FALSE },
        { D3DRS_ALPHATESTENABLE, FALSE }, { D3DRS_FOGENABLE, FALSE },
        { D3DRS_STENCILENABLE, FALSE }, { D3DRS_DEPTHBIAS, 0 },
        { D3DRS_SLOPESCALEDEPTHBIAS, 0 }, { D3DRS_SRGBWRITEENABLE, FALSE },
        { D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN |
            D3DCOLORWRITEENABLE_BLUE | D3DCOLORWRITEENABLE_ALPHA }
    };
    for (const auto& state : states)
        if (FAILED(device->SetRenderState(state.first, state.second))) return false;

    const auto& cam = EDevice->vCameraPosition;
    const float origin[4] = { data.HalfSize(), 0, 0, 0 };
    float constants[13][4]{};
    constants[0][0] = cam.x; constants[0][1] = cam.y; constants[0][2] = cam.z;
    for (unsigned i = 0; i < CTerrainData::LayerCount; ++i)
    {
        const auto& l = data.Layers[i];
        auto& settings = constants[1 + i];
        settings[0] = 1.f / (std::max)(.01f, l.TileMeters);
        settings[1] = m_maps[i+4].Texture && l.HasNormal() ? std::clamp(l.NormalStrength, 0.f, 2.f) : 0.f;
        settings[2] = m_maps[i+8].Texture && l.HasHeight() ? std::clamp(l.HeightMeters, 0.f, .10f) : 0.f;
        settings[3] = m_maps[i].Texture ? 1.f : 0.f;
        auto& rgb = constants[5 + i];
        rgb[0] = color_get_R(l.PreviewColor) / 255.f;
        rgb[1] = color_get_G(l.PreviewColor) / 255.f;
        rgb[2] = color_get_B(l.PreviewColor) / 255.f;
        auto& texel = constants[9 + i];
        texel[0] = 1.f / (std::max)(1u, m_maps[i+8].W);
        texel[1] = 1.f / (std::max)(1u, m_maps[i+8].H);
        texel[2] = 1.f / (std::max)(1u, m_maps[i].W);
        texel[3] = 1.f / (std::max)(1u, m_maps[i].H);
    }
    if (FAILED(device->SetVertexDeclaration(m_decl)) || FAILED(device->SetVertexShader(m_vs)) ||
        FAILED(device->SetPixelShader(m_ps)) || FAILED(device->SetStreamSourceFreq(0, 1)) ||
        FAILED(device->SetVertexShaderConstantF(0, &EDevice->mFullTransform._11, 4)) ||
        FAILED(device->SetVertexShaderConstantF(4, origin, 1)) ||
        FAILED(device->SetPixelShaderConstantF(0, &constants[0][0], 13))) return false;

    const DWORD aniso = (std::max)(1u, (std::min)(8u, u32(m_caps.MaxAnisotropy)));
    const DWORD minFilter = aniso > 1 && (m_caps.TextureFilterCaps & D3DPTFILTERCAPS_MINFANISOTROPIC) ?
        D3DTEXF_ANISOTROPIC : D3DTEXF_LINEAR;
    const DWORD mipFilter = (m_caps.TextureFilterCaps & D3DPTFILTERCAPS_MIPFLINEAR) ?
        D3DTEXF_LINEAR : D3DTEXF_POINT;
    const std::pair<D3DSAMPLERSTATETYPE, DWORD> sampling[] = {
        { D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP }, { D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP },
        { D3DSAMP_MAGFILTER, D3DTEXF_LINEAR }, { D3DSAMP_MINFILTER, minFilter },
        { D3DSAMP_MIPFILTER, mipFilter }, { D3DSAMP_MAXANISOTROPY, aniso },
        { D3DSAMP_MAXMIPLEVEL, 0 }, { D3DSAMP_MIPMAPLODBIAS, 0 }, { D3DSAMP_SRGBTEXTURE, FALSE }
    };
    for (unsigned i = 0; i < MapCount; ++i)
    {
        if (FAILED(device->SetTexture(i, m_maps[i].Texture))) return false;
        for (const auto& state : sampling)
            if (FAILED(device->SetSamplerState(i, state.first, state.second))) return false;
    }
    return true;
}

bool CTerrainMaterialView::Begin(const CTerrainData& data)
{
    End();
    m_drew = false;
    if (!data.IsValid() || !GRHI || GRHI->APILevel != ERHI_API_LAYER::D3D9 || !GRHI->DevicePtr ||
        !Init(static_cast<IDirect3DDevice9*>(GRHI->DevicePtr->RawDevice))) return false;
    if (!Bind(data))
    {
        End();
        return false;
    }
    m_active = true;
    return true;
}

bool CTerrainMaterialView::Draw(const Vertex* vertices, size_t count)
{
    if (!m_active || !vertices || count % 3 || !m_caps.MaxPrimitiveCount) return false;
    while (count != 0)
    {
        const UINT n = UINT((std::min)(size_t(m_caps.MaxPrimitiveCount), count / 3));
        if (FAILED(m_device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, n, vertices, sizeof(Vertex))))
        {
            m_drew = false;
            return false;
        }
        m_drew = true;
        vertices += size_t(n) * 3;
        count -= size_t(n) * 3;
    }
    if (m_drew && !m_logged)
    {
        Msg("* [Terrain material] DX9 per-pixel repeat + relief active");
        m_logged = true;
    }
    return true;
}


bool CTerrainMaterialView::Capture(const char* path)
{
    if (!m_active || !m_drew || !path || !*path) return false;
    string_path fixed = {}, actual = {}, requested = {};
    FS.update_path(fixed, "$fs_root$", "checks\\brush-view.tga");
    const DWORD n = GetFullPathNameA(fixed, sizeof(actual), actual, nullptr);
    const DWORD m = GetFullPathNameA(path, sizeof(requested), requested, nullptr);
    if (!n || n >= sizeof(actual) || !m || m >= sizeof(requested) || _stricmp(requested, actual) != 0)
        return false;
    string_path directory;
    xr_strcpy(directory, actual);
    char* sep = strrchr(directory, '\\');
    if (!sep) return false;
    *sep = '\0';
    const DWORD attrs = GetFileAttributesA(directory);
    if (attrs == INVALID_FILE_ATTRIBUTES || !(attrs & FILE_ATTRIBUTE_DIRECTORY) ||
        (attrs & FILE_ATTRIBUTE_REPARSE_POINT)) return false;

    IDirect3DSurface9* target = nullptr;
    if (FAILED(m_device->GetRenderTarget(0, &target)) || !target) return false;
    D3DSURFACE_DESC desc{};
    const HRESULT described = target->GetDesc(&desc);
    const bool rgb = desc.Format == D3DFMT_X8R8G8B8 || desc.Format == D3DFMT_A8R8G8B8;
    if (FAILED(described) || !rgb || !desc.Width || !desc.Height ||
        desc.Width > 8192 || desc.Height > 8192 || desc.MultiSampleType != D3DMULTISAMPLE_NONE)
    {
        Drop(target);
        return false;
    }
    IDirect3DSurface9* staging = nullptr;
    if (FAILED(m_device->CreateOffscreenPlainSurface(desc.Width, desc.Height, desc.Format,
        D3DPOOL_SYSTEMMEM, &staging, nullptr)))
    {
        Drop(target);
        return false;
    }
    HRESULT copy = m_device->GetRenderTargetData(target, staging);
    Drop(target);
    D3DLOCKED_RECT lock{};
    if (FAILED(copy) || FAILED(staging->LockRect(&lock, nullptr, D3DLOCK_READONLY)))
    {
        Drop(staging);
        return false;
    }
    bool ok = false;
    HANDLE out = CreateFileA(actual, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (out != INVALID_HANDLE_VALUE)
    {
        DWORD wrote = 0;
        u8 hdr[18]{};
        hdr[2] = 2;  // uncompressed true colour
        hdr[12] = u8(desc.Width); hdr[13] = u8(desc.Width >> 8);
        hdr[14] = u8(desc.Height); hdr[15] = u8(desc.Height >> 8);
        hdr[16] = 24; hdr[17] = 0x20; // top origin, BGR8
        ok = WriteFile(out, hdr, sizeof(hdr), &wrote, nullptr) && wrote == sizeof(hdr);
        xr_vector<u8> row(size_t(desc.Width) * 3);
        for (u32 y = 0; ok && y < desc.Height; ++y)
        {
            const auto* src = static_cast<const u8*>(lock.pBits) + size_t(y) * lock.Pitch;
            for (u32 x = 0; x < desc.Width; ++x)
                memcpy(row.data() + size_t(x) * 3, src + size_t(x) * 4, 3);
            ok = WriteFile(out, row.data(), DWORD(row.size()), &wrote, nullptr) && wrote == row.size();
        }
        ok = CloseHandle(out) && ok;
        if (!ok) DeleteFileA(actual); // Only our CREATE_NEW output.
    }
    staging->UnlockRect();
    Drop(staging);
    if (ok) Msg("* [Terrain material] captured %ux%u renderer pixels: %s", desc.Width, desc.Height, actual);
    return ok;
}

