#pragma once
#include "../../../xrCore/SdkReadonlyAssetTag.h"
#include <filesystem>
#include <fstream>
#include <limits>

// Layout: physical SDK gamedata is writable, mounted sources supply only
// missing files. Native writers always resolve the local alias, never wrap.
namespace SdkAssetOverlay
{
inline bool CleanTreePath(const std::filesystem::path& path)
{
    if (!path.is_absolute() || path != path.lexically_normal()) return false;
    for (auto component = path; component.has_relative_path(); component = component.parent_path())
    {
        const DWORD attr = GetFileAttributesW(component.c_str());
        if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_REPARSE_POINT)) return false;
    }
    return true;
}

inline void Mount()
{
    namespace fs = std::filesystem;
    string_path config{}, target{};
    FS.update_path(config, "$fs_root$", "sdk-data\\readonly-assets.tsv");
    if (GetFileAttributesA(config) == INVALID_FILE_ATTRIBUTES) return;
    if (!CleanTreePath(fs::absolute(config))) { Msg("! [SDK asset source] invalid config"); return; }
    FS.update_path(target, "$game_data$", "");
    std::error_code ec;
    const auto destination = fs::absolute(target, ec).lexically_normal();
    if (ec || !fs::is_directory(destination, ec) || !CleanTreePath(destination.parent_path())) return;
    std::ifstream input(config, std::ios::binary);
    if (!input) return;

    size_t files = 0;
    std::string line;
    unsigned rows = 0;
    // Insert while core initialization is still single threaded.
    auto put = [](const std::string& k, const std::string& real, u32 size, time_t mtime) -> bool
    {
        if (k.empty() || k.size() >= sizeof(string_path)-1 || real.size() >= sizeof(string_path)-1) return false;
        xr_string virtualKey(k.c_str()); xr_strlwr(virtualKey);
        struct CLocatorAPI::file entry = {};
        entry.name = virtualKey.c_str();
        if (FS.m_files.find(entry) != FS.m_files.end()) return false;
        entry.name = xr_strdup(entry.name);
        entry.wrap = real.empty() ? nullptr : xr_strdup(real.c_str());
        entry.vfs = 0xffffffff;
        entry.ptr = kSdkReadonlyLoose;
        entry.size_real = entry.size_compressed = size;
        entry.modif = mtime;
        FS.m_files.insert(entry);
        return true;
    };
    for (; rows < 32 && std::getline(input, line); ++rows)
    {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#' || line.size() > 840) continue;
        const auto sep = line.find('\t');
        if (sep == std::string::npos || line.find('\t',sep+1) != std::string::npos) continue;
        const auto category = line.substr(0,sep);
        // No aliases point to foreign files: directory names enumerated here,
        // never from incoming map or spawn data.
        if (category != "textures" && category != "meshes" && category != "levels" &&
            category != "sounds" && category != "anims" && category != "ai") continue;
        const fs::path source(line.substr(sep+1));
        if (source.filename().string() != category || !CleanTreePath(source) || !fs::is_directory(source, ec))
        { Msg("! [SDK asset source] rejected: %s", line.c_str()); continue; }
        ec.clear();
        const std::string src = source.string() + '\\';
        const auto vp = (fs::path(target) / category).string() + '\\';
        put(vp, {}, 0, time_t(-1));
        size_t count = 0;
        for (fs::recursive_directory_iterator it(source, fs::directory_options::skip_permission_denied, ec), end;
             !ec && it != end && files < 250000; it.increment(ec))
        {
            const auto& path = it->path();
            const DWORD attr = GetFileAttributesW(path.c_str());
            if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_REPARSE_POINT))
            {
                it.disable_recursion_pending();
                continue;
            }
            const auto real = path.string();
            if (real.size() <= src.size() || _strnicmp(real.c_str(),src.c_str(),src.size()) != 0) continue;
            const auto virt = vp + real.substr(src.size());
            if (attr & FILE_ATTRIBUTE_DIRECTORY)
            {
                put(virt+'\\', {}, 0, time_t(-1));
                continue;
            }
            const auto size = it->file_size(ec);
            if (ec || size > (std::numeric_limits<u32>::max)()) { ec.clear(); continue; }
            const auto mtime = it->last_write_time(ec);
            if (ec) { ec.clear(); continue; }
            if (put(virt,real,u32(size),xr_chrono_to_time_t(mtime))) { ++count; ++files; }
        }
        Msg("* [SDK asset source] %s: %zu read-only files (%s)", category.c_str(), count, src.c_str());
    }
    Msg("* [SDK asset source] mounted %zu read-only loose files; writes use %s", files,target);
}

inline bool SetSceneTextureScope(const char* scene)
{
    if (GetFileAttributesA("sdk-data\\readonly-assets.tsv") == INVALID_FILE_ATTRIBUTES ||
        !FS.path_exist("$level$")) return false;
    const auto levelName=std::filesystem::path(scene).stem().string();
    if (levelName.empty() || levelName.size()>96 || !std::all_of(levelName.begin(),levelName.end(),
        [](char c){return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_';})) return false;
    string_path level{};
    const auto rel=levelName+"\\";
    FS.update_path(level,"$game_levels$",rel.c_str());
    if (const auto flags=GetFileAttributesA(level); flags==INVALID_FILE_ATTRIBUTES ||
        !(flags&FILE_ATTRIBUTE_DIRECTORY) || (flags&FILE_ATTRIBUTE_REPARSE_POINT)) return false;
    auto* alias=FS.get_path("$level$");
    if (!xr_strcmp(alias->m_Path,level)) return false;
    alias->_set_root(level);
    Msg("* [SDK asset source] level texture scope: %s",level);
    return true;
}
}

