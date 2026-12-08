#ifndef _XBOX

#include "platform_launcher.h"

#include <windows.h>
#include <stdio.h>
#include <string.h>

namespace
{
bool WriteContextFile(const LaunchContext& ctx, char* out_path, size_t out_size)
{
    char temp_dir[MAX_PATH];
    DWORD n = GetTempPathA(MAX_PATH, temp_dir);
    if (n == 0 || n >= MAX_PATH)
        return false;

    _snprintf(out_path, out_size, "%sliangjh_launch_%lu.bin", temp_dir,
              (unsigned long)GetCurrentProcessId());
    out_path[out_size - 1] = '\0';

    FILE* f = fopen(out_path, "wb");
    if (f == NULL)
        return false;

    size_t written = fwrite(&ctx, 1, sizeof(LaunchContext), f);
    fclose(f);
    return written == sizeof(LaunchContext);
}

bool ExtractContextPath(char* out_path, size_t out_size)
{
    const char* cmd = GetCommandLineA();
    const char* key = "--launch-context";
    const char* p = strstr(cmd, key);
    if (p == NULL)
        return false;

    p += strlen(key);
    while (*p == ' ' || *p == '\t')
        ++p;

    size_t i = 0;
    if (*p == '"')
    {
        ++p;
        while (*p != '\0' && *p != '"' && i + 1 < out_size)
            out_path[i++] = *p++;
    }
    else
    {
        while (*p != '\0' && *p != ' ' && *p != '\t' && i + 1 < out_size)
            out_path[i++] = *p++;
    }

    out_path[i] = '\0';
    return i > 0;
}
} /* namespace */

bool PlatformLauncher::LaunchGame(const char* core_image_path, const LaunchContext& ctx)
{
    if (core_image_path == NULL || core_image_path[0] == '\0')
        return false;

    char ctx_path[MAX_PATH];
    if (!WriteContextFile(ctx, ctx_path, sizeof(ctx_path)))
        return false;

    char cmd_line[MAX_PATH * 2];
    _snprintf(cmd_line, sizeof(cmd_line), "\"%s\" --launch-context \"%s\"",
              core_image_path, ctx_path);
    cmd_line[sizeof(cmd_line) - 1] = '\0';

    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    ZeroMemory(&pi, sizeof(pi));

    BOOL ok = CreateProcessA(NULL, cmd_line, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi);
    if (ok)
    {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    return ok != FALSE;
}

bool PlatformLauncher::ReturnToMenu(const LaunchContext& ctx)
{
    LaunchContext copy = ctx;
    copy.mode = MODE_RETURN_MENU;
    return LaunchGame("LiangJH360.exe", copy);
}

bool PlatformLauncher::ReadLaunchContext(LaunchContext* out_ctx)
{
    if (out_ctx == NULL)
        return false;

    char ctx_path[MAX_PATH];
    if (!ExtractContextPath(ctx_path, sizeof(ctx_path)))
        return false;

    FILE* f = fopen(ctx_path, "rb");
    if (f == NULL)
        return false;

    size_t read_bytes = fread(out_ctx, 1, sizeof(LaunchContext), f);
    fclose(f);

    if (read_bytes != sizeof(LaunchContext))
        return false;

    return out_ctx->magic == LJ_LAUNCH_MAGIC;
}

bool PlatformLauncher::HasLaunchContext()
{
    LaunchContext ctx;
    return ReadLaunchContext(&ctx);
}

#endif /* !_XBOX */