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

#pragma pack(push, 1)
struct LaunchContext
{
    uint32_t magic;             /* LJ_LAUNCH_MAGIC */
    uint32_t mode;              /* LaunchMode */
    char     rom_path[260];     /* 目标 ROM 路径，如 "usb:\\Roms\\nes\\contra.zip" */
    char     lang_code[8];      /* "zh_CN" / "en_US" */
    uint8_t  aspect_ratio;      /* 0 = 4:3, 1 = 全屏 */
    uint8_t  scanlines_enabled; /* 0 = 关, 1 = 开 */
    uint8_t  auto_load_slot;    /* 0xFF = 正常启动, 0~2 = 直接读取存档槽 */
    uint8_t  reserved;
    int32_t  last_category_idx; /* 返回主界面时恢复的左侧分类索引 */
    int32_t  last_game_page;    /* 返回主界面时恢复的页码 */
    int32_t  last_game_slot;    /* 返回主界面时恢复的卡片位置（0~7） */
    uint8_t  padding[220];      /* 补齐至 512 字节固定长度 */
};
#pragma pack(pop)

/* C++03 兼容的编译期尺寸断言：若结构体不是 512 字节则编译失败。 */
typedef char LaunchContextSizeCheck[(sizeof(LaunchContext) == 512) ? 1 : -1];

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