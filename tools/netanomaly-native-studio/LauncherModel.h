#pragma once
#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace NetAnomaly::Studio
{
enum class Category { All, World, Characters, Visuals };
struct Tool
{
    std::wstring_view Title, Hint, Format, Dll, Search;
    Category Group;
};
inline constexpr std::array<Tool, 5> Tools{{
    {L"Уровни", L"Сцены, спавн и освещение", L".level", L"Studio.LevelEditor.dll", L"level scene map", Category::World},
    {L"Модели и анимация", L"Меши, скелеты и клипы", L".object / .ogf / .omf", L"Studio.ActorEditor.dll", L"actor mesh animation model skeleton", Category::Characters},
    {L"Ландшафт", L"Рельеф, слои и кисти", L".terrain", L"Studio.TerrainEditor.dll", L"terrain landscape height", Category::World},
    {L"Материалы", L"Шейдеры и поверхности", L"shaders.xr", L"Studio.ShaderEditor.dll", L"material shader PBR", Category::Visuals},
    {L"Частицы", L"Эмиттеры и эффекты", L"particles.xr", L"Studio.ParticlesEditor.dll", L"particle effect emitter", Category::Visuals},
}};

inline constexpr wchar_t Fold(wchar_t c)
{
    if (c >= L'A' && c <= L'Z') return c + (L'a' - L'A');
    if (c >= L'А' && c <= L'Я') return c + (L'а' - L'А');
    return c == L'Ё' ? L'ё' : c;
}

inline bool Contains(std::wstring_view label, std::wstring_view query)
{
    if (query.size() > label.size()) return false;
    for (std::size_t i = 0; i + query.size() <= label.size(); ++i)
    {
        std::size_t j = 0;
        while (j < query.size() && Fold(query[j]) == Fold(label[i + j])) ++j;
        if (j == query.size()) return true;
    }
    return false;
}

inline std::vector<std::size_t> Filter(Category category, std::wstring_view query)
{
    const auto first = query.find_first_not_of(L" \t\r\n");
    query = first == std::wstring_view::npos ? std::wstring_view{} :
        query.substr(first, query.find_last_not_of(L" \t\r\n") - first + 1);
    std::vector<std::size_t> result;
    for (std::size_t i = 0; i < Tools.size(); ++i)
    {
        const auto& tool = Tools[i];
        if (category != Category::All && tool.Group != category) continue;
        if (Contains(tool.Title, query) || Contains(tool.Hint, query) ||
            Contains(tool.Format, query) || Contains(tool.Search, query))
            result.push_back(i);
    }
    return result;
}

inline std::size_t KeepSelection(const std::vector<std::size_t>& visible, std::size_t selected)
{
    for (auto v : visible) if (v == selected) return v;
    return visible.empty() ? Tools.size() : visible.front();
}

inline std::size_t StepSelection(const std::vector<std::size_t>& visible, std::size_t selected, int delta)
{
    if (visible.empty()) return Tools.size();
    std::size_t pos = 0;
    while (pos < visible.size() && visible[pos] != selected) ++pos;
    if (pos == visible.size()) return visible.front();
    const auto next = static_cast<int>(pos) + delta;
    if (next < 0) return visible.front();
    if (static_cast<std::size_t>(next) >= visible.size()) return visible.back();
    return visible[static_cast<std::size_t>(next)];
}
}
