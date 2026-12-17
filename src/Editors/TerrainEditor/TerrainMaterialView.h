#pragma once

// A TerrainEditor-only DX9 pass. Keep every raw device mutation inside Begin /
// End; all engine drawing, including density overlay and brush lines, happens
// outside the pass. Owned D3DPOOL_MANAGED textures have no engine cache refs.
#include "TerrainData.h"
#include <d3d9.h>

class CTerrainMaterialView
{
public:
    struct Vertex
    {
        Fvector Position;
        Fvector Normal;
        u32 Weights; // color_rgba(layer0, layer1, layer2, layer3)
    };

    CTerrainMaterialView() = default;
    ~CTerrainMaterialView();
    CTerrainMaterialView(const CTerrainMaterialView&) = delete;
    CTerrainMaterialView& operator=(const CTerrainMaterialView&) = delete;

    bool Begin(const CTerrainData& data);
    bool Draw(const Vertex* vertices, size_t count);
    void End();
    bool Ready() const { return m_drew; }
    void Release();
    bool Capture(const char* path); // Explicit isolated QA only. No overwrite.

private:
    struct Map
    {
        xr_string Ref;
        const u32* Pixels = nullptr; // Identity only; never dereferenced.
        u32 SourceW = 0, SourceH = 0, W = 0, H = 0;
        IDirect3DTexture9* Texture = nullptr;
    };
    static_assert(CTerrainData::LayerCount == 4);
    Map m_maps[4 * 3];
    IDirect3DDevice9* m_device = nullptr;
    D3DCAPS9 m_caps{};
    IDirect3DVertexDeclaration9* m_decl = nullptr;
    IDirect3DVertexShader9* m_vs = nullptr;
    IDirect3DPixelShader9* m_ps = nullptr;
    IDirect3DStateBlock9* m_restore = nullptr;
    IDirect3DVertexBuffer9* m_stream = nullptr;
    UINT m_streamOffset = 0, m_streamStride = 0, m_streamFreq = 1;
    bool m_streamSaved = false;
    bool m_attempted = false, m_active = false, m_drew = false, m_logged = false;

    bool Init(IDirect3DDevice9* device);
    bool Bind(const CTerrainData& data);
};
