#include "rom_scanner.h"
#include "log_util.h"
#include "text_encoding.h"

#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <algorithm>
#include <set>
#include <map>
#include <vector>

#ifdef _XBOX
#include <xtl.h>
#else
#include <windows.h>
#endif

#ifndef INVALID_FILE_ATTRIBUTES
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#endif

namespace
{
std::string ToLowerText(const std::string& text)
{
    std::string out(text);
    for (size_t i = 0; i < out.size(); ++i)
        out[i] = (char)tolower((unsigned char)out[i]);
    return out;
}

bool DirectoryExists(const std::string& path)
{
    DWORD attrs = GetFileAttributesA(path.c_str());
    return attrs != INVALID_FILE_ATTRIBUTES &&
           (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

std::string JoinPath(const std::string& base, const std::string& child)
{
    if (base.empty())
        return child;
    char last = base[base.size() - 1];
    if (last == '\\' || last == '/')
        return base + child;
    return base + "\\" + child;
}

#ifndef _XBOX
std::string ExeDirectory()
{
    char exe_path[MAX_PATH];
    DWORD len = GetModuleFileNameA(NULL, exe_path, MAX_PATH);
    if (len == 0 || len >= MAX_PATH)
        return "";

    char* slash = strrchr(exe_path, '\\');
    if (slash != NULL)
        *(slash + 1) = '\0';
    return std::string(exe_path);
}

/* Windows FindFirstFileA 返回 ANSI（GBK）文件名；UI 统一按 UTF-8 绘制。 */
std::string AnsiToUtf8(const std::string& text)
{
    if (text.empty())
        return text;

    /* 文件名已是 UTF-8 时禁止再按 ANSI 转一次，避免二次转码破坏中文。 */
    if (IsValidUtf8(text.c_str()))
        return text;

    int wide_len = MultiByteToWideChar(CP_ACP, 0, text.c_str(), -1, NULL, 0);
    if (wide_len <= 1)
        return text;
    std::wstring wide((size_t)wide_len, L'\0');
    if (MultiByteToWideChar(CP_ACP, 0, text.c_str(), -1, &wide[0], wide_len) <= 0)
        return text;

    int utf8_len = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, NULL, 0, NULL, NULL);
    if (utf8_len <= 1)
        return text;
    std::string utf8((size_t)utf8_len, '\0');
    if (WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, &utf8[0], utf8_len, NULL, NULL) <= 0)
        return text;
    utf8.resize((size_t)utf8_len - 1);
    return utf8;
}
#endif

bool IsIgnoredFile(const WIN32_FIND_DATAA& fd)
{
    if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
        return true;
    if ((fd.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) != 0)
        return true;
    if ((fd.dwFileAttributes & FILE_ATTRIBUTE_SYSTEM) != 0)
        return true;

    const char* name = fd.cFileName;
    if (name[0] == '~' && name[1] == '$')
        return true;

    std::string lower = ToLowerText(name);
    size_t len = lower.size();
    if (len >= 5 && lower.substr(len - 5) == ".part")
        return true;
    if (len >= 4 && lower.substr(len - 4) == ".tmp")
        return true;

    return false;
}

std::string ExtractExtension(const std::string& file_name)
{
    size_t dot = file_name.find_last_of('.');
    if (dot == std::string::npos || dot == 0)
        return "";
    return ToLowerText(file_name.substr(dot));
}

std::string StripExtension(const std::string& file_name)
{
    size_t dot = file_name.find_last_of('.');
    if (dot == std::string::npos || dot == 0)
        return file_name;
    return file_name.substr(0, dot);
}

typedef std::map<std::string, std::string> UserTitles;

std::string TrimTitleField(const std::string& s)
{
    size_t begin = s.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos)
        return "";
    return s.substr(begin, s.find_last_not_of(" \t\r\n") - begin + 1);
}

void LoadUserTitles(const std::string& dir, SystemKey sys, UserTitles& titles)
{
    FILE* fp = fopen(JoinPath(dir, "games.txt").c_str(), "rb");
    if (!fp)
        return;
    char buf[2048];
    bool first = true;
    while (fgets(buf, sizeof(buf), fp))
    {
        std::string line(buf);
        if (first && line.compare(0, 3, "\xEF\xBB\xBF") == 0)
            line.erase(0, 3);
        first = false;
        if (!strchr(buf, '\n') && !feof(fp))
        {
            int ch;
            do { ch = fgetc(fp); } while (ch != EOF && ch != '\n');
            continue;
        }
        line = TrimTitleField(line);
        if (line.empty() || line[0] == '#')
            continue;
        if (!IsValidUtf8(line.c_str()))
        {
#ifdef _XBOX
            line = DecodeGbkText(line.c_str());
#else
            line = SanitizeToUtf8(line);
#endif
        }
        size_t sep = line.find('=');
        size_t wide = line.find("\xEF\xBC\x9D");
        if (wide < sep)
            sep = wide;
        if (sep == std::string::npos)
            continue;
        std::string key = ToLowerText(TrimTitleField(line.substr(0, sep)));
        std::string value = TrimTitleField(line.substr(sep + (sep == wide ? 3 : 1)));
        if (RomScanner::IsAcceptedExtension(sys, ExtractExtension(key)))
            key = StripExtension(key);
        if (!key.empty() && !value.empty())
            titles[key] = value;
    }
    fclose(fp);
}

void ScanDirectory(const std::string& dir, SystemKey sys, std::vector<RomEntry>* out)
{
    UserTitles titles;
    LoadUserTitles(dir, sys, titles);
    char pattern[520];
    _snprintf(pattern, sizeof(pattern) - 1, "%s\\*", dir.c_str());
    pattern[sizeof(pattern) - 1] = '\0';

    WIN32_FIND_DATAA fd;
    HANDLE handle = FindFirstFileA(pattern, &fd);
    if (handle == INVALID_HANDLE_VALUE)
        return;

    do
    {
        if (IsIgnoredFile(fd))
            continue;

        std::string file_name = fd.cFileName;
        std::string ext = ExtractExtension(file_name);
        if (!RomScanner::IsAcceptedExtension(sys, ext))
            continue;

        RomEntry entry;
        entry.full_path = JoinPath(dir, file_name);
        entry.short_name = StripExtension(file_name);
        UserTitles::const_iterator title = titles.find(ToLowerText(entry.short_name));
        if (title != titles.end())
            entry.user_title = title->second;
        entry.ext = ext;
        entry.crc32 = 0;
#ifdef _XBOX
        /*
         * FatX 文件名为窄字符：已是 UTF-8 则直接使用；否则保持原样，
         * 由 DrawText 的 GBK 兜底路径渲染，避免二次转码。
         */
        entry.display_name = entry.short_name;
#else
        entry.display_name = AnsiToUtf8(entry.short_name);
#endif
        out->push_back(entry);
    } while (FindNextFileA(handle, &fd));

    FindClose(handle);
}

struct RomEntryLess
{
    bool operator()(const RomEntry& a, const RomEntry& b) const
    {
        std::string an = ToLowerText(a.short_name);
        std::string bn = ToLowerText(b.short_name);
        if (an != bn)
            return an < bn;
        return a.full_path < b.full_path;
    }
};

std::string ParentDirectory(const std::string& path)
{
    size_t pos = path.find_last_of("\\/");
    if (pos == std::string::npos)
        return "";
    return path.substr(0, pos);
}

std::string NormalizeRelativeLine(const std::string& raw)
{
    std::string s = raw;
    /* 跳过 UTF-8 BOM。 */
    if (s.size() >= 3 &&
        (unsigned char)s[0] == 0xEF &&
        (unsigned char)s[1] == 0xBB &&
        (unsigned char)s[2] == 0xBF)
    {
        s = s.substr(3);
    }
    while (!s.empty() && (s[0] == ' ' || s[0] == '\t'))
        s.erase(0, 1);
    while (!s.empty() && (s[s.size() - 1] == '\r' || s[s.size() - 1] == '\n' ||
                          s[s.size() - 1] == ' ' || s[s.size() - 1] == '\t'))
    {
        s.erase(s.size() - 1, 1);
    }
    for (size_t i = 0; i < s.size(); ++i)
    {
        if (s[i] == '/')
            s[i] = '\\';
    }
    if (s.size() >= 2 && s[0] == '.' && s[1] == '\\')
        s = s.substr(2);
    return s;
}

/*
 * PS1 多碟游戏防重复卡片：解析 .m3u 播放列表引用的 .chd / .cue 路径，
 * 从外层扫描结果中剔除已被 .m3u 收录的单碟文件，仅保留整套 .m3u 合集卡片。
 */
void FilterM3uReferencedDiscs(std::vector<RomEntry>* entries)
{
    if (entries == NULL || entries->empty())
        return;

    std::set<std::string> referenced;
    for (size_t i = 0; i < entries->size(); ++i)
    {
        if ((*entries)[i].ext != ".m3u")
            continue;

        FILE* fp = fopen((*entries)[i].full_path.c_str(), "rb");
        if (fp == NULL)
            continue;

        std::string base_dir = ParentDirectory((*entries)[i].full_path);
        char line_buf[512];
        while (fgets(line_buf, sizeof(line_buf), fp) != NULL)
        {
            std::string rel = NormalizeRelativeLine(line_buf);
            if (rel.empty() || rel[0] == '#')
                continue;

            bool is_abs = (rel.find(':') != std::string::npos) ||
                          (!rel.empty() && rel[0] == '\\');
            std::string full_ref = is_abs ? rel : JoinPath(base_dir, rel);
            referenced.insert(ToLowerText(full_ref));
        }
        fclose(fp);
    }

    if (referenced.empty())
        return;

    std::vector<RomEntry> filtered;
    for (size_t i = 0; i < entries->size(); ++i)
    {
        const RomEntry& entry = (*entries)[i];
        if (entry.ext != ".m3u" &&
            referenced.find(ToLowerText(entry.full_path)) != referenced.end())
        {
            continue;
        }
        filtered.push_back(entry);
    }
    entries->swap(filtered);
}
} /* namespace */

const char* RomScanner::SystemDirName(SystemKey sys)
{
    switch (sys)
    {
    case SYS_NES:    return "nes";
    case SYS_SEGA:   return "md";
    case SYS_GB:     return "gb";
    case SYS_NGP:    return "ngp";
    case SYS_N64:    return "n64";
    case SYS_GBC:    return "gbc";
    case SYS_GBA:    return "gba";
    case SYS_SNES:   return "snes";
    case SYS_ARCADE: return "arcade";
    case SYS_FBA:    return "fba";
    case SYS_MAME:   return "mame";
    case SYS_PSX:    return "psx";
    default:         return "nes";
    }
}

bool RomScanner::IsAcceptedExtension(SystemKey sys, const std::string& ext_lower)
{
    if (ext_lower.empty() || ext_lower[0] != '.')
        return false;

    switch (sys)
    {
    case SYS_NES:
        return ext_lower == ".nes" || ext_lower == ".zip";
    case SYS_SEGA:
        return ext_lower == ".md" || ext_lower == ".bin" ||
               ext_lower == ".gen" || ext_lower == ".smd" || ext_lower == ".zip";
    case SYS_GB:
        return ext_lower == ".gb" || ext_lower == ".zip";
    case SYS_NGP:
        return ext_lower == ".ngp" || ext_lower == ".ngc" ||
               ext_lower == ".ngpc" || ext_lower == ".npc";
    case SYS_N64:
        return ext_lower == ".z64" || ext_lower == ".v64" || ext_lower == ".n64";
    case SYS_GBC:
        return ext_lower == ".gbc" || ext_lower == ".zip";
    case SYS_GBA:
        return ext_lower == ".gba" || ext_lower == ".zip";
    case SYS_SNES:
        return ext_lower == ".sfc" || ext_lower == ".smc" ||
               ext_lower == ".fig" || ext_lower == ".swc" || ext_lower == ".zip";
    case SYS_ARCADE:
    case SYS_FBA:
    case SYS_MAME:
        return ext_lower == ".zip";
    case SYS_PSX:
        /* PS1 仅扫描光盘入口格式，严禁把孤立 .bin 音轨列作独立游戏卡片。 */
        return ext_lower == ".chd" || ext_lower == ".m3u" ||
               ext_lower == ".pbp" || ext_lower == ".cue";
    default:
        return false;
    }
}

std::string RomScanner::ResolveRomRoot()
{
#ifdef _XBOX
    for (int i = 0; i < 4; ++i)
    {
        char root[64];
        _snprintf(root, sizeof(root) - 1, "Usb%d:\\Roms", i);
        root[sizeof(root) - 1] = '\0';
        if (DirectoryExists(root))
            return std::string(root);
    }
    return "game:\\Roms";
#else
    std::string exe_dir = ExeDirectory();
    if (!exe_dir.empty())
        return JoinPath(exe_dir, "Roms");
    return "Roms";
#endif
}

std::vector<RomEntry> RomScanner::Scan(SystemKey sys)
{
    std::vector<RomEntry> result;
    const char* sys_dir = SystemDirName(sys);

#ifdef _XBOX
    std::vector<std::string> candidates;
    for (int i = 0; i < 4; ++i)
    {
        char root[64];
        _snprintf(root, sizeof(root) - 1, "Usb%d:\\Roms\\%s", i, sys_dir);
        root[sizeof(root) - 1] = '\0';
        candidates.push_back(root);
    }
    {
        char game_path[128];
        _snprintf(game_path, sizeof(game_path) - 1, "game:\\Roms\\%s", sys_dir);
        game_path[sizeof(game_path) - 1] = '\0';
        candidates.push_back(game_path);
    }
#else
    std::vector<std::string> candidates;
    std::string exe_dir = ExeDirectory();
    if (!exe_dir.empty())
        candidates.push_back(JoinPath(JoinPath(exe_dir, "Roms"), sys_dir));

    /* 工作目录回退：转为绝对路径，避免与 exe 同级目录重复。 */
    char cwd[MAX_PATH];
    std::string cwd_root;
    if (GetCurrentDirectoryA(MAX_PATH, cwd) > 0)
        cwd_root = std::string(cwd) + "\\Roms";
    else
        cwd_root = "Roms";

    candidates.push_back(JoinPath(cwd_root, sys_dir));
    if (sys == SYS_SEGA)
        candidates.push_back(JoinPath(cwd_root, "Genesis"));
    if (sys == SYS_SNES)
        candidates.push_back(JoinPath(cwd_root, "sfc"));
    if (sys == SYS_ARCADE)
        candidates.push_back(JoinPath(cwd_root, "fbneo"));
    if (sys == SYS_PSX)
        candidates.push_back(JoinPath(cwd_root, "ps1"));
#endif

    bool found_dir = false;
    for (size_t i = 0; i < candidates.size(); ++i)
    {
        if (!DirectoryExists(candidates[i]))
            continue;
        found_dir = true;
        ScanDirectory(candidates[i], sys, &result);
    }

    if (!found_dir)
    {
        LJLog(LOG_LEVEL_WARN, "romdir missing", "rom directory not found for %s", sys_dir);
        return result;
    }

    /* 去重：exe 同级目录与工作目录可能指向同一物理目录。 */
    {
        std::set<std::string> seen;
        std::vector<RomEntry> unique;
        for (size_t i = 0; i < result.size(); ++i)
        {
            std::string key = ToLowerText(result[i].full_path);
            if (seen.insert(key).second)
                unique.push_back(result[i]);
        }
        result.swap(unique);
    }

    if (sys == SYS_PSX)
        FilterM3uReferencedDiscs(&result);

    std::sort(result.begin(), result.end(), RomEntryLess());

    for (size_t i = 0; i < result.size(); ++i)
    {
        if (result[i].short_name.size() > 42)
            LJLog(LOG_LEVEL_WARN, "fatx long name", "%s exceeds 42 chars", result[i].full_path.c_str());
    }

    LJLog(LOG_LEVEL_DEBUG, "rom scan", "%s: %d rom(s)", sys_dir, (int)result.size());
    return result;
}

unsigned long RomScanner::ComputeCrc32(const std::string& file_path)
{
    FILE* fp = fopen(file_path.c_str(), "rb");
    if (fp == NULL)
        return 0;

    unsigned long crc = 0xFFFFFFFFu;
    unsigned char buffer[4096];
    for (;;)
    {
        size_t read_size = fread(buffer, 1, sizeof(buffer), fp);
        if (read_size == 0)
            break;
        for (size_t i = 0; i < read_size; ++i)
        {
            crc ^= buffer[i];
            for (int bit = 0; bit < 8; ++bit)
            {
                if (crc & 1u)
                    crc = (crc >> 1) ^ 0xEDB88320u;
                else
                    crc >>= 1;
            }
        }
    }
    fclose(fp);
    return crc ^ 0xFFFFFFFFu;
}
