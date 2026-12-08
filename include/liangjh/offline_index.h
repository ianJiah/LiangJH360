#pragma once

#include "rom_scanner.h"

#include <string>
#include <map>

struct OfflineTitle
{
    std::string title_zh;
    std::string title_en;
};

/*
 * 离线中文游戏索引。
 * 数据文件 assets\db\games_index.dat 为小端二进制；也兼容 UTF-8 CSV 文本：
 *   crc32,short_name,title_zh,title_en
 * 匹配优先级：CRC32 → 去扩展名短名（不区分大小写）。
 */
class OfflineIndex
{
public:
    static OfflineIndex& Instance();

    bool Load(const std::string& dat_path);
    bool Resolve(const RomEntry& entry, OfflineTitle* out) const;
    bool IsLoaded() const { return loaded_; }
    void Clear();

private:
    OfflineIndex();

    struct Record
    {
        std::string short_name_lower;
        OfflineTitle title;
    };

    std::map<unsigned long, Record> by_crc_;
    std::map<std::string, Record> by_name_;
    bool loaded_;
};