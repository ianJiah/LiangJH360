#ifdef _XBOX

#include "platform_launcher.h"

#include <xtl.h>

#ifndef INVALID_FILE_ATTRIBUTES
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#endif

bool PlatformLauncher::LaunchGame(const char* core_image_path, const LaunchContext& ctx,
                                  bool wait_exit)
{
    (void)wait_exit; /* Xbox 端 XLaunchNewImage 为替换进程语义，等待无意义。 */
    if (core_image_path == NULL || core_image_path[0] == '\0')
        return false;

    DWORD result = XSetLaunchData((PVOID)&ctx, sizeof(LaunchContext));
    if (result != 0)
        return false;

    /* 成功时不会返回：当前前端进程被系统释放并冷启动目标核心。 */
    XLaunchNewImage(core_image_path, 0);
    return true;
}

bool PlatformLauncher::ReturnToMenu(const LaunchContext& ctx)
{
    LaunchContext copy = ctx;
    copy.mode = MODE_RETURN_MENU;

    DWORD result = XSetLaunchData((PVOID)&copy, sizeof(LaunchContext));
    if (result != 0)
        return false;

    /* 优先跳回 Aurora 标准主入口 default.xex，兼容旧版 LiangJH360.xex 命名。 */
    if (GetFileAttributesA("game:\\default.xex") != INVALID_FILE_ATTRIBUTES)
        XLaunchNewImage("game:\\default.xex", 0);
    else
        XLaunchNewImage("game:\\LiangJH360.xex", 0);
    return true;
}

bool PlatformLauncher::ReadLaunchContext(LaunchContext* out_ctx)
{
    if (out_ctx == NULL)
        return false;

    DWORD size = 0;
    if (XGetLaunchDataSize(&size) != 0)
        return false;
    if (size != sizeof(LaunchContext))
        return false;
    if (XGetLaunchData(out_ctx, sizeof(LaunchContext)) != 0)
        return false;

    return out_ctx->magic == LJ_LAUNCH_MAGIC;
}

bool PlatformLauncher::HasLaunchContext()
{
    LaunchContext ctx;
    return ReadLaunchContext(&ctx);
}

#endif /* _XBOX */