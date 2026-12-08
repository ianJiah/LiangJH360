#include "locale_manager.h"
#include "log_util.h"
#include "text_encoding.h"

#include <fstream>
#include <string>

LocaleManager& LocaleManager::Instance()
{
    static LocaleManager instance;
    return instance;
}

void LocaleManager::SetLanguage(const std::string& lang_code)
{
    language_ = lang_code;
}

const std::string& LocaleManager::GetLanguage() const
{
    return language_;
}

bool LocaleManager::Load(const std::string& file_path)
{
    std::ifstream file(file_path.c_str());
    if (!file.is_open())
        return false;

    texts_.clear();

    /* 语言文件属于外部资产，必须为 UTF-8；非法内容在进入 UI 前完成兜底。 */
    int sanitized_count = 0;
    std::string line;
    while (std::getline(file, line))
    {
        if (line.empty() || line[0] == '#' || line[0] == ';')
            continue;

        std::string::size_type pos = line.find('=');
        if (pos == std::string::npos)
            continue;

        std::string key = line.substr(0, pos);
        std::string value = line.substr(pos + 1);

        /* 去掉键与值两端的空白（C++03 + <cctype>）。 */
        std::string::size_type first = key.find_first_not_of(" \t\r\n");
        std::string::size_type last = key.find_last_not_of(" \t\r\n");
        if (first == std::string::npos)
            continue;
        key = key.substr(first, last - first + 1);

        first = value.find_first_not_of(" \t\r\n");
        last = value.find_last_not_of(" \t\r\n");
        value = (first == std::string::npos) ? "" : value.substr(first, last - first + 1);

        if (!IsValidUtf8(value.c_str()))
        {
            value = SanitizeToUtf8(value);
            ++sanitized_count;
        }
        texts_[key] = value;
    }

    if (sanitized_count > 0)
    {
        LJLog(LOG_LEVEL_WARN, "locale encoding",
              "%d value(s) were not valid UTF-8 and were sanitized", sanitized_count);
    }
    return !texts_.empty();
}

std::string LocaleManager::Get(const std::string& key) const
{
    std::map<std::string, std::string>::const_iterator it = texts_.find(key);
    if (it != texts_.end())
        return it->second;
    return "[" + key + "]";
}

void LocaleManager::Clear()
{
    texts_.clear();
}