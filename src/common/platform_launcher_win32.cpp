#ifndef _XBOX

#include "platform_launcher.h"

#include <windows.h>
#include <stdio.h>
#include <string.h>

namespace
{
char g_last_launch_ctx_path[MAX_PATH] = "";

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

bool PlatformLauncher::LaunchGame(const char* core_image_path, const LaunchContext& ctx,
                                  bool wait_exit)
{
    if (core_image_path == NULL || core_image_path[0] == '\0')
        return false;

    char ctx_path[MAX_PATH];
    if (!WriteContextFile(ctx, ctx_path, sizeof(ctx_path)))
        return false;

    if (wait_exit)
    {
        strncpy(g_last_launch_ctx_path, ctx_path, sizeof(g_last_launch_ctx_path) - 1);
        g_last_launch_ctx_path[sizeof(g_last_launch_ctx_path) - 1] = '\0';
    }

    char cmd_line[MAX_PATH * 2];
    // The isolated library test exercises the same wait/return path as a real launch.
    char test[2] = {0};
    bool probe = wait_exit && GetEnvironmentVariableA("LIANGJH_LIBRARY_TEST", test, sizeof(test)) == 1 && test[0] == '1';
    _snprintf(cmd_line, sizeof(cmd_line), "\"%s\" --launch-context \"%s\"%s",
              core_image_path, ctx_path, probe ? " --core-test" : "");
    cmd_line[sizeof(cmd_line) - 1] = '\0';

    /* 标记子核心：退出时写回回跳上下文而非启动新前端（防双前端）。 */
    SetEnvironmentVariableA("LIANGJH_NO_RELAUNCH", wait_exit ? "1" : NULL);

    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    ZeroMemory(&pi, sizeof(pi));

    BOOL ok = CreateProcessA(NULL, cmd_line, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi);
    if (!ok)
    {
        if (wait_exit)
            SetEnvironmentVariableA("LIANGJH_NO_RELAUNCH", NULL);
        return false;
    }
    CloseHandle(pi.hThread);

    if (wait_exit)
    {
        /*
         * 阻塞等待核心退出；期间泵消息避免前端窗口被系统标记"未响应"。
         * 主循环暂停 → 键盘/手柄输入无响应 → 连按回车不会重复启动（多实例修复）。
         */
        typedef BOOL (WINAPI *PeekMessageAFunc)(LPMSG, HWND, UINT, UINT, UINT);
        typedef BOOL (WINAPI *TranslateMessageFunc)(const MSG*);
        typedef LRESULT (WINAPI *DispatchMessageAFunc)(const MSG*);
        HMODULE user32 = GetModuleHandleA("user32.dll");
        if (user32 == NULL) user32 = LoadLibraryA("user32.dll");
        PeekMessageAFunc pPeekMessageA = user32
            ? (PeekMessageAFunc)GetProcAddress(user32, "PeekMessageA") : NULL;
        TranslateMessageFunc pTranslateMessage = user32
            ? (TranslateMessageFunc)GetProcAddress(user32, "TranslateMessage") : NULL;
        DispatchMessageAFunc pDispatchMessageA = user32
            ? (DispatchMessageAFunc)GetProcAddress(user32, "DispatchMessageA") : NULL;

        for (;;)
        {
            DWORD wait_result = WaitForSingleObject(pi.hProcess, 50);
            if (wait_result == WAIT_OBJECT_0)
                break;

            if (pPeekMessageA != NULL)
            {
                MSG msg;
                while (pPeekMessageA(&msg, NULL, 0, 0, PM_REMOVE))
                {
                    if (pTranslateMessage != NULL) pTranslateMessage(&msg);
                    if (pDispatchMessageA != NULL) pDispatchMessageA(&msg);
                }
            }
        }
        CloseHandle(pi.hProcess);
        SetEnvironmentVariableA("LIANGJH_NO_RELAUNCH", NULL);
        return true;
    }

    CloseHandle(pi.hProcess);
    return ok != FALSE;
}

bool PlatformLauncher::ReturnToMenu(const LaunchContext& ctx)
{
    LaunchContext copy = ctx;
    copy.mode = MODE_RETURN_MENU;

    /*
     * wait_exit 协调：父前端通过 LIANGJH_NO_RELAUNCH 环境变量声明"我在等待"。
     * 此时不再启动新前端实例，而是把回跳上下文覆写进自己的 --launch-context
     * 文件；父前端 WaitForSingleObject 返回后读同一文件恢复海报墙焦点。
     */
    char flag_buf[8];
    if (GetEnvironmentVariableA("LIANGJH_NO_RELAUNCH", flag_buf, sizeof(flag_buf)) > 0)
    {
        char ctx_path[MAX_PATH];
        if (!ExtractContextPath(ctx_path, sizeof(ctx_path)))
            return false;

        FILE* f = fopen(ctx_path, "wb");
        if (f == NULL)
            return false;
        size_t written = fwrite(&copy, 1, sizeof(LaunchContext), f);
        fclose(f);
        return written == sizeof(LaunchContext);
    }

    return LaunchGame("LiangJH360.exe", copy);
}

bool PlatformLauncher::ReadLaunchContext(LaunchContext* out_ctx)
{
    if (out_ctx == NULL)
        return false;

    char ctx_path[MAX_PATH];
    if (!ExtractContextPath(ctx_path, sizeof(ctx_path)))
    {
        if (g_last_launch_ctx_path[0] == '\0')
            return false;
        strncpy(ctx_path, g_last_launch_ctx_path, sizeof(ctx_path) - 1);
        ctx_path[sizeof(ctx_path) - 1] = '\0';
    }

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