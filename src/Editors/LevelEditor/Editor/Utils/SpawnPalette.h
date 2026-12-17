#pragma once

class LevelEditorSpawnPalette
{
public:
    enum class EView { All, Npcs, Traders };
    void DrawEmbedded(EView View = EView::All);
    // QA query only; uses the same filter as the UI without touching the scene.
    static size_t VerifiedCount();

private:
    struct Entry { xr_string Section, Caption, ClassName; };

    // Matches the stock viewport's TEST payload. Keep the string alive for
    // the whole drag because ImGui copies the bytes, not the string's storage.
    struct ViewportPayload { xr_string FileName; } m_Payload;

    void Refresh();
    bool Matches(const Entry& item) const;
    void DrawEntry(const Entry& entry, bool canPlace);

    static constexpr int GroupCount = 10;
    xr_vector<Entry> m_Groups[GroupCount];
    ImGuiTextFilter m_Filter;
    bool m_Loaded = false;
    size_t m_NativeCount = 0;
};
