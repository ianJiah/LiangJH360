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
 * 中文优先使用同目录用户标题。内置索引按 CRC32、无歧义短名匹配。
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

    void AddRecord(unsigned long crc, const Record& record);
    std::map<unsigned long, Record> by_crc_;
    std::map<std::string, Record> by_name_;
    bool loaded_;
};
