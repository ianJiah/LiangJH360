#pragma once

#include <map>
#include <string>

/*
 * 轻量双语管理器（骨架版本）。
 *
 * 阶段一先支持 key=value 形式的语言文件；后续接入设计文档中的
 * assets\lang\zh_CN.json / en_US.json 与字体图集。
 */
class LocaleManager
{
public:
    static LocaleManager& Instance();

    void SetLanguage(const std::string& lang_code);
    const std::string& GetLanguage() const;

    /* 加载 key=value 文本；成功返回 true。 */
    bool Load(const std::string& file_path);

    /* 缺省返回 "[key]" 便于调试。 */
    std::string Get(const std::string& key) const;

    void Clear();

private:
    LocaleManager() {}

    std::map<std::string, std::string> texts_;
    std::string language_;
};