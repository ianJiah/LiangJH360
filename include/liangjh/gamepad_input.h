#pragma once

/* 键盘 + XInput 手柄的合并输入快照。 */
struct InputSnapshot
{
    bool up;
    bool down;
    bool left;
    bool right;
    bool accept;
    bool back;
    bool save;
    bool favorite;
    bool lb;
    bool rb;
    bool lt;
    bool rt;
    bool search;
    bool settings;
    bool lang;
    bool quit;
    bool details;

    InputSnapshot()
        : up(false), down(false), left(false), right(false),
          accept(false), back(false), save(false), favorite(false), lb(false), rb(false),
          lt(false), rt(false), search(false), settings(false), lang(false), quit(false), details(false)
    {
    }
};

enum DirSource
{
    DIR_NONE = 0,
    DIR_KEYBOARD = 1,
    DIR_GAMEPAD = 2,
    DIR_REPEAT = 3
};

struct DirEvent
{
    bool active;
    int dx;
    int dy;
    DirSource source;
    unsigned long time_ms;

    DirEvent()
        : active(false), dx(0), dy(0), source(DIR_NONE), time_ms(0)
    {
    }
};

/*
 * 0 号 XInput 手柄轮询，与键盘状态合并。
 * 手柄未连接时自动回退键盘，不崩溃、不丢失焦点。
 */
class GamepadInput
{
public:
    GamepadInput();
    InputSnapshot Poll(bool* connected);

    static const int kDeadZone; /* 10000 */
};

/*
 * 方向连发节流器（键盘/手柄共用）：
 * 按下瞬间产生 1 次事件；持续 initial_ms(350ms) 后，每 repeat_ms(120ms) 产生一次。
 * 释放后重置，下一次按下重新立即响应。
 */
class DirRepeater
{
public:
    DirRepeater();
    void SetTiming(unsigned long initial_ms, unsigned long repeat_ms);
    DirEvent Update(int dx, int dy, DirSource source, unsigned long now_ms);
    void Reset();

private:
    unsigned long initial_ms_;
    unsigned long repeat_ms_;
    bool held_;
    int last_dx_;
    int last_dy_;
    unsigned long next_repeat_ms_;
};
