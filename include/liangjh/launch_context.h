#pragma once

#include <stdint.h>
#include <string.h>

/*
 * LiangJH360 跨进程启动上下文。
 *
 * 该结构体同时用于 Xbox 360 的 XSetLaunchData / XGetLaunchData 与
 * Windows 端的临时文件传递，因此必须保持固定 512 字节、1 字节对齐。
 */
#define LJ_LAUNCH_MAGIC 0x4C4A3336u /* "LJ36" */

enum LaunchMode
{
    MODE_LAUNCH_GAME = 1, /* 从主海报墙启动指定游戏 */
    MODE_RETURN_MENU = 2  /* 从子核心退出并返回主海报墙 */
};

/*
 * 画面比例预设（存储在 LaunchContext::aspect_ratio 与 liangjh360.cfg）。
 * 保留 0=4:3、1=铺满全屏 以兼容旧版配置文件。
 */
enum AspectRatioMode
{
    ASPECT_MODE_4_3   = 0, /* 经典 4:3 */
    ASPECT_MODE_FILL  = 1, /* 铺满全屏（无黑边拉伸填满） */
    ASPECT_MODE_16_9  = 2, /* 经典 16:9 */
    ASPECT_MODE_3_2   = 3, /* 经典 3:2 */
    ASPECT_MODE_COUNT = 4
};

#pragma pack(push, 1)
struct LaunchContext
{
    uint32_t magic;             /* LJ_LAUNCH_MAGIC */
    uint32_t mode;              /* LaunchMode */
    char     rom_path[260];     /* 目标 ROM 路径，如 "usb:\\Roms\\nes\\contra.zip" */
    char     lang_code[8];      /* "zh_CN" / "en_US" */
    uint8_t  aspect_ratio;      /* AspectRatioMode: 0=4:3, 1=铺满, 2=16:9, 3=3:2 */
    uint8_t  scanlines_enabled; /* 0 = 关, 1 = 开 */
    uint8_t  auto_load_slot;    /* 0xFF = 正常启动, 0~9 = 直接读取存档槽 */
    uint8_t  reserved;
    int32_t  last_category_idx; /* 返回主界面时恢复的左侧分类索引 */
    int32_t  last_game_page;    /* 返回主界面时恢复的页码 */
    int32_t  last_game_slot;    /* 返回主界面时恢复的卡片位置（0~7） */
    char     shader_id[48];     /* GPU 滤镜预设 ID，如 "13-super-2xsai"；为空时回退 scanlines_enabled */
    char     stats_platform[12]; /* Empty for BIOS, old launchers and diagnostics. */
    uint32_t played_seconds;     /* Summary only. The core owns the durable record. */
    uint16_t unlocked_mask;
    uint8_t  stats_status;       /* 0 absent, 1 saved, 2 write failed */
    uint8_t  detail_return;      /* 0 poster wall, 1..4 details tab */
    uint8_t  padding[152];
};
#pragma pack(pop)

/* C++03 兼容的编译期尺寸断言：若结构体不是 512 字节则编译失败。 */
typedef char LaunchContextSizeCheck[(sizeof(LaunchContext) == 512) ? 1 : -1];

inline int NormalizeAspectRatioMode(int mode)
{
    if (mode < 0 || mode >= ASPECT_MODE_COUNT)
        return ASPECT_MODE_4_3;
    return mode;
}

/* UI 切换顺序：经典 4:3 -> 经典 3:2 -> 经典 16:9 -> 铺满全屏。 */
inline int StepAspectRatioMode(int current, int delta)
{
    static const int kOrder[ASPECT_MODE_COUNT] = {
        ASPECT_MODE_4_3,
        ASPECT_MODE_3_2,
        ASPECT_MODE_16_9,
        ASPECT_MODE_FILL
    };
    const int normalized = NormalizeAspectRatioMode(current);
    int idx = 0;
    for (int i = 0; i < ASPECT_MODE_COUNT; ++i)
    {
        if (kOrder[i] == normalized)
        {
            idx = i;
            break;
        }
    }
    int next = (idx + delta) % ASPECT_MODE_COUNT;
    if (next < 0)
        next += ASPECT_MODE_COUNT;
    return kOrder[next];
}

inline void LaunchContext_Init(LaunchContext* ctx)
{
    if (ctx == NULL)
        return;

    memset(ctx, 0, sizeof(LaunchContext));
    ctx->magic = LJ_LAUNCH_MAGIC;
    ctx->mode = MODE_LAUNCH_GAME;
    ctx->auto_load_slot = 0xFF;
    strncpy(ctx->lang_code, "zh_CN", sizeof(ctx->lang_code) - 1);
    ctx->lang_code[sizeof(ctx->lang_code) - 1] = '\0';
}
