#pragma once

#include "launch_context.h"

/*
 * 双端进程调度抽象层。
 *
 * Xbox 360:
 *   前端通过 XSetLaunchData 写入 LaunchContext，然后调用 XLaunchNewImage
 *   冷启动 game:\core_*.xex；子核心退出时同样回写并跳回 default.xex（兼容回退 LiangJH360.xex）。
 *
 * Windows:
 *   前端把 LaunchContext 写入临时文件，通过 "--launch-context <file>"
 *   命令行参数启动同目录 core_*.exe。
 */
class PlatformLauncher
{
public:
    /*
     * 启动子核心执行器。
     * Xbox：成功时本进程被系统替换，wait_exit 被忽略。
     * Windows：wait_exit=false 仅创建子进程立即返回；wait_exit=true 阻塞等待
     *   子核心退出（期间泵消息防窗口假死），并通过环境变量协调子核心退出时
     *   写回归跳上下文而非再启动一个前端实例（防连按回车多开 / 双前端）。
     */
    static bool LaunchGame(const char* core_image_path, const LaunchContext& ctx,
                           bool wait_exit = false);

    /* 从子核心返回主海报墙。 */
    static bool ReturnToMenu(const LaunchContext& ctx);

    /* 读取本进程收到的启动上下文；无上下文或校验失败时返回 false。 */
    static bool ReadLaunchContext(LaunchContext* out_ctx);

    /* 快速判断当前是否由另一进程传递了合法启动上下文。 */
    static bool HasLaunchContext();
};