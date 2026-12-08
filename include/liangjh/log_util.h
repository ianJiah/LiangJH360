#pragma once

/* Windows 编译单元统一 UTF-8 打包窄字符字面量；XDK 不支持该 pragma。 */
#if defined(_MSC_VER) && !defined(_XBOX)
#pragma execution_character_set("utf-8")
#endif

/*
 * 分级日志工具：Windows 输出到控制台与文件，Xbox 360 输出到调试通道与文件。
 * key 为可检索的关键字（如 romdir missing / index corrupt / cover load failed）。
 */
enum LogLevel
{
    LOG_LEVEL_DEBUG = 0,
    LOG_LEVEL_INFO  = 1,
    LOG_LEVEL_WARN  = 2,
    LOG_LEVEL_ERROR = 3
};

/* 设置日志文件路径；传 NULL 关闭文件日志。 */
void LJLogSetFile(const char* file_path);

/* 输出一条日志。 */
void LJLog(LogLevel level, const char* key, const char* fmt, ...);