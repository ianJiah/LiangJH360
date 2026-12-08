#include "log_util.h"

#include <stdio.h>
#include <stdarg.h>
#include <string.h>

#ifdef _XBOX
#include <xtl.h>
#else
#include <windows.h>
#endif

static char g_log_file[260] = { 0 };

void LJLogSetFile(const char* file_path)
{
    if (file_path == NULL || file_path[0] == '\0')
    {
        g_log_file[0] = '\0';
        return;
    }

    strncpy(g_log_file, file_path, sizeof(g_log_file) - 1);
    g_log_file[sizeof(g_log_file) - 1] = '\0';
}

static const char* LogLevelName(LogLevel level)
{
    switch (level)
    {
    case LOG_LEVEL_DEBUG: return "DEBUG";
    case LOG_LEVEL_INFO:  return "INFO";
    case LOG_LEVEL_WARN:  return "WARN";
    case LOG_LEVEL_ERROR: return "ERROR";
    default:              return "INFO";
    }
}

void LJLog(LogLevel level, const char* key, const char* fmt, ...)
{
    char message[1024];
    va_list args;
    va_start(args, fmt);
#ifdef _XBOX
    _vsnprintf(message, sizeof(message) - 1, fmt, args);
#else
    vsnprintf(message, sizeof(message) - 1, fmt, args);
#endif
    va_end(args);
    message[sizeof(message) - 1] = '\0';

    char line[1200];
    _snprintf(line, sizeof(line) - 1, "[LiangJH][%s][%s] %s\n",
              LogLevelName(level), (key != NULL) ? key : "-", message);
    line[sizeof(line) - 1] = '\0';

#ifdef _XBOX
    OutputDebugStringA(line);
#else
    printf("%s", line);
    OutputDebugStringA(line);
#endif

    if (g_log_file[0] != '\0')
    {
        FILE* fp = fopen(g_log_file, "a");
        if (fp != NULL)
        {
            fputs(line, fp);
            fclose(fp);
        }
    }
}