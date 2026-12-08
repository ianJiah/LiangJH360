#include <stdio.h>

#include "launch_context.h"
#include "platform_launcher.h"

/*
 * CoreRunner_<System> 子核心执行器模板骨架。
 * 阶段一验证启动上下文读取；阶段三接入 Salvia 的 libretro 桥接与音频/视频管线。
 */
int main(int argc, char* argv[])
{
    (void)argc;
    (void)argv;

    LaunchContext ctx;
    if (!PlatformLauncher::ReadLaunchContext(&ctx))
    {
        printf("CoreRunner: no valid launch context\n");
        return 0;
    }

    printf("CoreRunner: mode=%u rom=%s lang=%s slot=%u\n",
           (unsigned)ctx.mode,
           ctx.rom_path,
           ctx.lang_code,
           (unsigned)ctx.auto_load_slot);

    return 0;
}