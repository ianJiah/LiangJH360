#include "offline_index.h"
#include "log_util.h"
#include "cross_platform_endian.h"
#include "text_encoding.h"

#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <vector>

namespace
{
const char kIndexMagic[8] = { 'L', 'J', 'I', 'D', 'X', '0', '0', '1' };

std::string ToLowerText(const std::string& text)
{
    std::string out(text);
    for (size_t i = 0; i < out.size(); ++i)
        out[i] = (char)tolower((unsigned char)out[i]);
    return out;
}

std::vector<std::string> SplitCsvLine(const std::string& line)
{
    std::vector<std::string> fields;
    std::string current;
    for (size_t i = 0; i < line.size(); ++i)
    {
        char c = line[i];
        if (c == ',')
        {
            fields.push_back(current);
            current.clear();
        }
        else if (c != '\r' && c != '\n')
        {
            current.push_back(c);
        }
    }
    fields.push_back(current);
    return fields;
}

bool ReadLE16(FILE* fp, unsigned int* out)
{
    unsigned char buf[2];
    if (fread(buf, 1, 2, fp) != 2)
        return false;
    *out = LJ_ReadLE16(buf);
    return true;
}

bool ReadLE32(FILE* fp, unsigned long* out)
{
    unsigned char buf[4];
    if (fread(buf, 1, 4, fp) != 4)
        return false;
    *out = LJ_ReadLE32(buf);
    return true;
}

bool ReadByte(FILE* fp, unsigned int* out)
{
    unsigned char buf[1];
    if (fread(buf, 1, 1, fp) != 1)
        return false;
    *out = buf[0];
    return true;
}
} /* namespace */

OfflineIndex::OfflineIndex()
    : loaded_(false)
{
}

OfflineIndex& OfflineIndex::Instance()
{
    static OfflineIndex instance;
    return instance;
}

void OfflineIndex::Clear()
{
    by_crc_.clear();
    by_name_.clear();
    loaded_ = false;
}

void OfflineIndex::AddRecord(unsigned long crc, const Record& record)
{
    if (crc != 0)
        by_crc_[crc] = record;
    if (record.short_name_lower.empty())
        return;
    std::pair<std::map<std::string, Record>::iterator, bool> inserted =
        by_name_.insert(std::make_pair(record.short_name_lower, record));
    Record& old = inserted.first->second;
    // An empty key in the record marks a conflicting short name.
    if (!inserted.second && (old.title.title_zh != record.title.title_zh ||
                             old.title.title_en != record.title.title_en))
        old.short_name_lower.clear();
}

bool OfflineIndex::Load(const std::string& dat_path)
{
    Clear();

    /* 外部索引必须为 UTF-8；Windows 端兼容旧 GBK 文件，Xbox 端强制过滤非法字节。 */
    int sanitized_count = 0;

    FILE* fp = fopen(dat_path.c_str(), "rb");
    if (fp == NULL)
    {
        LJLog(LOG_LEVEL_WARN, "index missing", "index file not found: %s", dat_path.c_str());
        return false;
    }

    char header[8];
    if (fread(header, 1, 8, fp) != 8)
    {
        fclose(fp);
        LJLog(LOG_LEVEL_WARN, "index corrupt", "index file too short: %s", dat_path.c_str());
        return false;
    }

    if (memcmp(header, kIndexMagic, 8) == 0)
    {
        unsigned long count = 0;
        if (!ReadLE32(fp, &count))
        {
            fclose(fp);
            LJLog(LOG_LEVEL_WARN, "index corrupt", "index count unreadable");
            return false;
        }

        for (unsigned long i = 0; i < count; ++i)
        {
            unsigned long crc = 0;
            unsigned int sys_tag = 0;
            unsigned int name_len = 0;
            unsigned int zh_len = 0;
            unsigned int en_len = 0;

            if (!ReadLE32(fp, &crc) || !ReadByte(fp, &sys_tag) ||
                !ReadLE16(fp, &name_len) || name_len > 256)
            {
                LJLog(LOG_LEVEL_WARN, "index corrupt", "index truncated at record %lu", i);
                break;
            }

            std::vector<char> name_buf(name_len + 1, 0);
            if (name_len > 0 && fread(&name_buf[0], 1, name_len, fp) != name_len)
                break;

            if (!ReadLE16(fp, &zh_len) || zh_len > 512)
                break;
            std::vector<char> zh_buf(zh_len + 1, 0);
            if (zh_len > 0 && fread(&zh_buf[0], 1, zh_len, fp) != zh_len)
                break;

            if (!ReadLE16(fp, &en_len) || en_len > 512)
                break;
            std::vector<char> en_buf(en_len + 1, 0);
            if (en_len > 0 && fread(&en_buf[0], 1, en_len, fp) != en_len)
                break;

            Record record;
            record.short_name_lower = ToLowerText(&name_buf[0]);
            record.title.title_zh = &zh_buf[0];
            record.title.title_en = &en_buf[0];
            if (!IsValidUtf8(record.title.title_zh.c_str()) ||
                !IsValidUtf8(record.title.title_en.c_str()))
            {
                record.title.title_zh = SanitizeToUtf8(record.title.title_zh);
                record.title.title_en = SanitizeToUtf8(record.title.title_en);
                ++sanitized_count;
            }

            AddRecord(crc, record);
        }
    }
    else
    {
        /* CSV 文本格式（UTF-8 无 BOM 优先，兼容记事本 BOM）：crc32,short_name,title_zh,title_en */
        fseek(fp, 0, SEEK_SET);
        char line[1024];
        bool first_csv_line = true;
        while (fgets(line, sizeof(line), fp) != NULL)
        {
            char* line_start = line;
            if (first_csv_line)
            {
                first_csv_line = false;
                if ((unsigned char)line_start[0] == 0xEF &&
                    (unsigned char)line_start[1] == 0xBB &&
                    (unsigned char)line_start[2] == 0xBF)
                {
                    line_start += 3;
                }
            }
            if (line_start[0] == '#' || line_start[0] == '\r' || line_start[0] == '\n')
                continue;

            std::vector<std::string> fields = SplitCsvLine(line_start);
            if (fields.size() < 4)
                continue;

            Record record;
            record.short_name_lower = ToLowerText(fields[1]);
            record.title.title_zh = fields[2];
            record.title.title_en = fields[3];
            if (!IsValidUtf8(record.title.title_zh.c_str()) ||
                !IsValidUtf8(record.title.title_en.c_str()))
            {
                record.title.title_zh = SanitizeToUtf8(record.title.title_zh);
                record.title.title_en = SanitizeToUtf8(record.title.title_en);
                ++sanitized_count;
            }

            unsigned long crc = (unsigned long)strtoul(fields[0].c_str(), NULL, 10);
            AddRecord(crc, record);
        }
    }

    fclose(fp);
    loaded_ = true;
    if (sanitized_count > 0)
    {
        LJLog(LOG_LEVEL_WARN, "index encoding",
              "%d title(s) were not valid UTF-8 and were sanitized", sanitized_count);
    }
    LJLog(LOG_LEVEL_INFO, "index loaded", "%d entries", (int)by_name_.size());
    return true;
}

bool OfflineIndex::Resolve(const RomEntry& entry, OfflineTitle* out) const
{
    if (out == NULL)
        return false;

    *out = OfflineTitle();
    std::map<unsigned long, Record>::const_iterator crc =
        (entry.crc32 != 0) ? by_crc_.find(entry.crc32) : by_crc_.end();
    std::map<std::string, Record>::const_iterator name_it =
        by_name_.find(ToLowerText(entry.short_name));
    if (crc != by_crc_.end())
        *out = crc->second.title;
    else if (name_it != by_name_.end() && !name_it->second.short_name_lower.empty())
        *out = name_it->second.title;
    if (!entry.user_title.empty())
        out->title_zh = entry.user_title;
    return !out->title_zh.empty() || !out->title_en.empty();
}
