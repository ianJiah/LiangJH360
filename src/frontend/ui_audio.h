#pragma once

#include <string>

/*
 * 前端界面音效标识。
 */
enum UiSfxId
{
    UI_SFX_MOVE = 0,
    UI_SFX_CONFIRM,
    UI_SFX_BACK
};

/*
 * LiangJH360 主海报墙双端音频控制器。
 *
 * 职责：
 * - 无外部资源依赖地程序化合成 16-bit PCM UI 提示音（移动 / 确认 / 返回）；
 * - 若存在 assets\music\menu.mp3 或 menu.wav，则流式循环播放菜单背景音乐；
 * - Win32 端使用 waveOut（跳转核心前可安全释放设备），Xbox 360 端使用 XAudio2；
 * - 自测无头模式或缺少音频设备时静默降级，不阻塞、不报错。
 */
class UiAudio
{
public:
    UiAudio();
    ~UiAudio();

    void Init(const std::string& asset_dir, bool sound_enabled, bool headless = false);
    void Shutdown();
    void Update();

    void PlaySfx(UiSfxId sfx);
    void SetEnabled(bool enabled);
    bool IsEnabled() const { return enabled_; }

    /* 启动子核心期间暂停并释放音频占用，返回海报墙后恢复。 */
    void Pause(bool paused);
    bool HasBgm() const;

private:
    UiAudio(const UiAudio&);
    UiAudio& operator=(const UiAudio&);

    struct Impl;
    Impl* impl_;
    bool enabled_;
    bool paused_;
    bool headless_;
};
