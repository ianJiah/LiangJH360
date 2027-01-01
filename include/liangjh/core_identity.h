#pragma once

#include <string>
#include <vector>

/*
 * 核心规范名映射、旧存档迁移与可写数据目录探测。
 * 规范核心键：core_nes / core_sega / core_gba / core_snes / core_arcade / core_fba / core_mame / core_psx / core_ngp / core_n64 / core_pce。
 */
class CoreIdentity
{
public:
    /* exe 文件名、library_name 或路径 → 规范核心键；无法识别返回空串。 */
    static std::string ResolveCoreKey(const std::string& exe_or_libname);

    // GB, GBC and GBA share an executable but need independent save directories.
    static std::string SaveKey(const std::string& core, const std::string& rom);

    /* 提取不含目录与扩展名的文件名。 */
    static std::string StripExtension(const std::string& path);

    /* 判断是否为规范核心键。 */
    static bool IsCoreKey(const std::string& name);

    /* 返回按优先级排列的候选 data 根目录列表（不含末尾反斜杠）。 */
    static std::vector<std::string> GetCandidateDataDirs(const std::string& app_dir);

    /*
     * 探测首个可写 data 根目录（Xbox: game:\data -> Usb0:\LiangJH360\data ->
     * Usb1:\LiangJH360\data -> Hdd1:\LiangJH360\data；Win32: <app_dir>\data），
     * 并自动创建 saves/states 子目录；全只读时回退首项。
     */
    static std::string ResolveWritableDataDir(const std::string& app_dir);

    /*
     * 旧存档目录迁移：将 data\saves|states 下旧核心名目录复制到 core_key 目录。
     * 幂等：目标目录已存在则跳过；不删除旧目录。
     */
    static void MigrateLegacySaves(const std::string& app_dir, const std::string& core_key);
};
