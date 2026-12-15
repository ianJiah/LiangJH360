#pragma once

#include <string>

/*
 * 核心规范名映射与旧存档迁移。
 * 规范核心键：core_nes / core_sega / core_gba / core_snes / core_arcade。
 */
class CoreIdentity
{
public:
    /* exe 文件名、library_name 或路径 → 规范核心键；无法识别返回空串。 */
    static std::string ResolveCoreKey(const std::string& exe_or_libname);

    /* 提取不含目录与扩展名的文件名。 */
    static std::string StripExtension(const std::string& path);

    /* 判断是否为规范核心键。 */
    static bool IsCoreKey(const std::string& name);

    /*
     * 旧存档目录迁移：将 data\saves|states 下旧核心名目录复制到 core_key 目录。
     * 幂等：目标目录已存在则跳过；不删除旧目录。
     */
    static void MigrateLegacySaves(const std::string& app_dir, const std::string& core_key);
};