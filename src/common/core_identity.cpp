#include "core_identity.h"
#include "log_util.h"

#include <stdio.h>
#include <string.h>
#include <ctype.h>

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

std::string FileNameOnly(const std::string& path)
{
    size_t pos = path.find_last_of("\\/");
    if (pos == std::string::npos)
        return path;
    return path.substr(pos + 1);
}

void CopyDirectoryRecursive(const std::string& src, const std::string& dst)
{
    char pattern[520];
    _snprintf(pattern, sizeof(pattern) - 1, "%s\\*", src.c_str());
    pattern[sizeof(pattern) - 1] = '\0';

    WIN32_FIND_DATAA fd;
    HANDLE handle = FindFirstFileA(pattern, &fd);
    if (handle == INVALID_HANDLE_VALUE)
        return;

    do
    {
        if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0)
            continue;

        std::string child_src = src + "\\" + fd.cFileName;
        std::string child_dst = dst + "\\" + fd.cFileName;

        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
        {
            CreateDirectoryA(child_dst.c_str(), NULL);
            CopyDirectoryRecursive(child_src, child_dst);
        }
        else
        {
            CopyFileA(child_src.c_str(), child_dst.c_str(), FALSE);
        }
    } while (FindNextFileA(handle, &fd));

    FindClose(handle);
}

std::string TrimTrailingSlash(const std::string& path)
{
    std::string out = path;
    while (!out.empty() &&
           (out[out.size() - 1] == '\\' || out[out.size() - 1] == '/'))
    {
        /* 保留形如 game: 之后的冒号语义，仅去末尾分隔符。 */
        out.erase(out.size() - 1);
    }
    return out;
}

void EnsureDirTree(const std::string& dir_path)
{
    std::string p = TrimTrailingSlash(dir_path);
    if (p.empty())
        return;

    for (size_t i = 0; i < p.size(); ++i)
    {
        if (p[i] == '\\' || p[i] == '/')
        {
            std::string sub = p.substr(0, i);
            if (!sub.empty() && sub[sub.size() - 1] != ':')
                CreateDirectoryA(sub.c_str(), NULL);
        }
    }
    CreateDirectoryA(p.c_str(), NULL);
}

bool TryWriteProbe(const std::string& data_dir)
{
    EnsureDirTree(data_dir);
    std::string probe = TrimTrailingSlash(data_dir) + "\\.ljh_wprobe";
    FILE* fp = fopen(probe.c_str(), "wb");
    if (fp == NULL)
        return false;
    const char ok = '1';
    size_t written = fwrite(&ok, 1, 1, fp);
    fclose(fp);
    DeleteFileA(probe.c_str());
    return written == 1;
}
} /* namespace */

std::string CoreIdentity::StripExtension(const std::string& path)
{
    std::string name = FileNameOnly(path);
    size_t dot = name.find_last_of('.');
    if (dot == std::string::npos || dot == 0)
        return name;
    return name.substr(0, dot);
}

std::string CoreIdentity::ResolveCoreKey(const std::string& exe_or_libname)
{
    std::string name = ToLowerText(StripExtension(exe_or_libname));

    if (name == "core_nes" || name == "nestopia" || name == "nes")
        return "core_nes";
    if (name == "core_sega" || name == "genesis-plus-gx" || name == "genesis_plus_gx" ||
        name == "genplusgx" || name == "sega")
        return "core_sega";
    if (name == "core_gba" || name == "gambatte" || name == "mgba" ||
        name == "vba-next" || name == "vba_next" || name == "gba")
        return "core_gba";
    if (name == "core_snes" || name == "snes9x" || name == "snes9x2010" ||
        name == "snes9x_next" || name == "sfc" || name == "snes")
        return "core_snes";
    if (name == "core_arcade" || name == "fbneo" || name == "finalburn" ||
        name == "finalburn neo" || name == "final burn neo" ||
        name == "fbn" || name == "arcade")
        return "core_arcade";
    if (name == "core_fba" || name == "fba" || name == "fbanext" ||
        name == "fb alpha" || name == "finalburn alpha")
        return "core_fba";
    if (name == "core_mame" || name == "mame" || name == "mame-2003-plus" ||
        name == "mame 2003-plus" || name == "mame2003-plus")
        return "core_mame";
    if (name == "core_pce" || name == "beetle-pce" || name == "beetle pce" || name == "pce")
        return "core_pce";
    if (name == "core_ngp" || name == "beetle-ngp" || name == "beetle neopop" || name == "ngp")
        return "core_ngp";
    if (name == "core_n64" || name == "xbox64" || name == "n64")
        return "core_n64";
    if (name == "core_psx" || name == "pcsxr-360" || name == "pcsxr_360" ||
        name == "pcsxr" || name == "psx" || name == "ps1" ||
        name == "beetle-psx" || name == "pcsx_rearmed")
        return "core_psx";

    return "";
}

std::string CoreIdentity::SaveKey(const std::string& core, const std::string& rom)
{
    if (core != "core_gba" && core != "core_sega" && core != "core_pce") return core;
    size_t end = rom.find_last_of("\\/");
    if (end == std::string::npos) return core;
    std::string dir = ToLowerText(FileNameOnly(rom.substr(0, end)));
    if (core == "core_sega" && (dir == "sms" || dir == "gg" || dir == "sg1000" || dir == "segacd")) return "core_" + dir;
    if (core == "core_pce" && (dir == "sgx" || dir == "pcecd")) return "core_" + dir;
    if (core == "core_gba" && (dir == "gb" || dir == "gbc")) return "core_" + dir;
    return core;
}

bool CoreIdentity::IsCoreKey(const std::string& name)
{
    return name == "core_nes" || name == "core_sega" ||
           name == "core_gba" || name == "core_snes" ||
           name == "core_arcade" || name == "core_fba" ||
           name == "core_mame" || name == "core_psx" ||
           name == "core_ngp" || name == "core_n64" || name == "core_pce";
}

void CoreIdentity::MigrateLegacySaves(const std::string& app_dir, const std::string& core_key)
{
    if (app_dir.empty() || core_key.empty())
        return;

    const char* legacy_name = "";
    if (core_key == "core_nes")
        legacy_name = "Nestopia";
    else if (core_key == "core_sega")
        legacy_name = "Genesis-Plus-GX";
    else if (core_key == "core_gba")
        legacy_name = "Gambatte";
    else if (core_key == "core_snes")
        legacy_name = "Snes9x";
    else if (core_key == "core_arcade")
        legacy_name = "fbneo";
    else if (core_key == "core_psx")
        legacy_name = "pcsxr-360";
    else
        return;

    const char* kinds[2] = { "saves", "states" };
    for (int i = 0; i < 2; ++i)
    {
        std::string root = app_dir + "\\data\\" + kinds[i];
        std::string legacy = root + "\\" + legacy_name;
        std::string target = root + "\\" + core_key;

        if (GetFileAttributesA(legacy.c_str()) == INVALID_FILE_ATTRIBUTES)
            continue;

        /* 目标已存在说明迁移已完成，保证幂等。 */
        if (GetFileAttributesA(target.c_str()) != INVALID_FILE_ATTRIBUTES)
            continue;

        CreateDirectoryA(root.c_str(), NULL);
        CreateDirectoryA(target.c_str(), NULL);
        CopyDirectoryRecursive(legacy, target);
        LJLog(LOG_LEVEL_INFO, "save migrate", "%s -> %s", legacy.c_str(), target.c_str());
    }
}

std::vector<std::string> CoreIdentity::GetCandidateDataDirs(const std::string& app_dir)
{
    std::vector<std::string> dirs;
    std::string base = TrimTrailingSlash(app_dir);
    if (!base.empty())
        dirs.push_back(base + "\\data");

#ifdef _XBOX
    const char* xbox_fallbacks[3] = {
        "Usb0:\\LiangJH360\\data",
        "Usb1:\\LiangJH360\\data",
        "Hdd1:\\LiangJH360\\data"
    };
    for (int i = 0; i < 3; ++i)
    {
        if (dirs.empty() || ToLowerText(dirs[0]) != ToLowerText(xbox_fallbacks[i]))
            dirs.push_back(xbox_fallbacks[i]);
    }
    if (dirs.empty())
        dirs.push_back("game:\\data");
#else
    if (dirs.empty())
        dirs.push_back("data");
#endif
    return dirs;
}

std::string CoreIdentity::ResolveWritableDataDir(const std::string& app_dir)
{
    std::vector<std::string> candidates = GetCandidateDataDirs(app_dir);
    for (size_t i = 0; i < candidates.size(); ++i)
    {
        if (TryWriteProbe(candidates[i]))
        {
            EnsureDirTree(candidates[i] + "\\saves");
            EnsureDirTree(candidates[i] + "\\states");
            if (i > 0)
                LJLog(LOG_LEVEL_INFO, "writable data fallback", "%s", candidates[i].c_str());
            return candidates[i];
        }
    }
    return candidates.empty() ? std::string("data") : candidates[0];
}
