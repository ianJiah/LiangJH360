#include "gamepad_input.h"

#include <string.h>

#ifdef _XBOX
#include <xtl.h>
#else
#include <windows.h>
#endif

/* XInput 按键位定义（与 xinput.h 保持一致，避免额外头文件依赖）。 */
#define LJ_XINPUT_GAMEPAD_DPAD_UP        0x0001
#define LJ_XINPUT_GAMEPAD_DPAD_DOWN      0x0002
#define LJ_XINPUT_GAMEPAD_DPAD_LEFT      0x0004
#define LJ_XINPUT_GAMEPAD_DPAD_RIGHT     0x0008
#define LJ_XINPUT_GAMEPAD_START          0x0010
#define LJ_XINPUT_GAMEPAD_BACK           0x0020
#define LJ_XINPUT_GAMEPAD_R3             0x0080
#define LJ_XINPUT_GAMEPAD_LEFT_SHOULDER  0x0100
#define LJ_XINPUT_GAMEPAD_RIGHT_SHOULDER 0x0200
#define LJ_XINPUT_GAMEPAD_A              0x1000
#define LJ_XINPUT_GAMEPAD_B              0x2000
#define LJ_XINPUT_GAMEPAD_X              0x4000
#define LJ_XINPUT_GAMEPAD_Y              0x8000

#ifdef _XBOX
typedef XINPUT_STATE LjXInputState;
#else
typedef struct _LJ_XINPUT_GAMEPAD
{
    WORD  wButtons;
    BYTE  bLeftTrigger;
    BYTE  bRightTrigger;
    SHORT sThumbLX;
    SHORT sThumbLY;
    SHORT sThumbRX;
    SHORT sThumbRY;
} LJ_XINPUT_GAMEPAD;

typedef struct _LJ_XINPUT_STATE
{
    DWORD dwPacketNumber;
    LJ_XINPUT_GAMEPAD Gamepad;
} LJ_XINPUT_STATE;

typedef DWORD (WINAPI *LjXInputGetStateFunc)(DWORD dwUserIndex, LJ_XINPUT_STATE* pState);
#endif

/* 与游戏内 Constant::DEADZONE = 10000 统一，降低老化 Xbox 360 手柄漂移误触。 */
const int GamepadInput::kDeadZone = 10000;

namespace
{
#ifndef _XBOX
LjXInputGetStateFunc LoadXInputGetState()
{
    static bool tried = false;
    static LjXInputGetStateFunc cached = NULL;
    if (tried)
        return cached;
    tried = true;

    const char* dlls[3] = { "xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll" };
    for (int i = 0; i < 3; ++i)
    {
        HMODULE module = LoadLibraryA(dlls[i]);
        if (module == NULL)
            continue;
        cached = (LjXInputGetStateFunc)GetProcAddress(module, "XInputGetState");
        if (cached != NULL)
            return cached;
    }
    return NULL;
}
#else
DWORD QueryXInputState(DWORD index, XINPUT_STATE* state)
{
    return XInputGetState(index, state);
}
#endif

int AbsInt(int value)
{
    return (value < 0) ? -value : value;
}

#ifdef _XBOX
bool IsKeyDown(int virtual_key)
{
    (void)virtual_key;
    return false;
}
#else
bool IsKeyDown(int virtual_key)
{
    return (GetAsyncKeyState(virtual_key) & 0x8000) != 0;
}
#endif
} /* namespace */

GamepadInput::GamepadInput()
{
}

InputSnapshot GamepadInput::Poll(bool* connected)
{
    InputSnapshot snapshot;
    bool pad_connected = false;

#ifdef _XBOX
    XINPUT_STATE state;
    ZeroMemory(&state, sizeof(state));
    if (XInputGetState(0, &state) == ERROR_SUCCESS)
        pad_connected = true;
#else
    LjXInputGetStateFunc get_state = LoadXInputGetState();
    LJ_XINPUT_STATE state;
    ZeroMemory(&state, sizeof(state));
    if (get_state != NULL && get_state(0, &state) == ERROR_SUCCESS)
        pad_connected = true;

    /* 键盘输入（无手柄时完全等价于原有键盘映射）。 */
    snapshot.up    = IsKeyDown(VK_UP) || IsKeyDown('W');
    snapshot.down  = IsKeyDown(VK_DOWN) || IsKeyDown('S');
    snapshot.left  = IsKeyDown(VK_LEFT) || IsKeyDown('A');
    snapshot.right = IsKeyDown(VK_RIGHT) || IsKeyDown('D');
    snapshot.accept = IsKeyDown(VK_RETURN);
    snapshot.back   = IsKeyDown('B');
    snapshot.save   = IsKeyDown('Y');
    snapshot.favorite = IsKeyDown('X');
    snapshot.lb     = IsKeyDown('Q');
    snapshot.rb     = IsKeyDown('E');
    snapshot.lt     = IsKeyDown(VK_PRIOR) || IsKeyDown(VK_OEM_4);
    snapshot.rt     = IsKeyDown(VK_NEXT)  || IsKeyDown(VK_OEM_6);
    snapshot.search = IsKeyDown('F') || IsKeyDown(VK_OEM_2);
    snapshot.settings = IsKeyDown(VK_TAB);
    snapshot.lang   = IsKeyDown('L');
    snapshot.quit   = IsKeyDown(VK_ESCAPE);
    snapshot.details = IsKeyDown('I');
#endif

    if (pad_connected)
    {
        WORD buttons = state.Gamepad.wButtons;
        int axis_x = 0;
        int axis_y = 0;

        if (buttons & LJ_XINPUT_GAMEPAD_DPAD_LEFT)  axis_x = -1;
        if (buttons & LJ_XINPUT_GAMEPAD_DPAD_RIGHT) axis_x = 1;
        if (buttons & LJ_XINPUT_GAMEPAD_DPAD_UP)    axis_y = -1;
        if (buttons & LJ_XINPUT_GAMEPAD_DPAD_DOWN)  axis_y = 1;

        int thumb_x = (int)state.Gamepad.sThumbLX;
        int thumb_y = (int)state.Gamepad.sThumbLY;
        if (AbsInt(thumb_x) > kDeadZone || AbsInt(thumb_y) > kDeadZone)
        {
            if (AbsInt(thumb_x) >= AbsInt(thumb_y))
                axis_x = (thumb_x > 0) ? 1 : -1;
            else
                axis_y = (thumb_y > 0) ? -1 : 1;
        }

        if (axis_y < 0) snapshot.up = true;
        if (axis_y > 0) snapshot.down = true;
        if (axis_x < 0) snapshot.left = true;
        if (axis_x > 0) snapshot.right = true;

        if (buttons & LJ_XINPUT_GAMEPAD_A) snapshot.accept = true;
        if (buttons & LJ_XINPUT_GAMEPAD_B) snapshot.back = true;
        if (buttons & LJ_XINPUT_GAMEPAD_X) snapshot.favorite = true;
        if (buttons & LJ_XINPUT_GAMEPAD_Y) snapshot.save = true;
        if (buttons & LJ_XINPUT_GAMEPAD_LEFT_SHOULDER)  snapshot.lb = true;
        if (buttons & LJ_XINPUT_GAMEPAD_RIGHT_SHOULDER) snapshot.rb = true;
        if (buttons & LJ_XINPUT_GAMEPAD_START)          snapshot.search = true;
        if (buttons & LJ_XINPUT_GAMEPAD_BACK)           snapshot.settings = true;
        if (buttons & LJ_XINPUT_GAMEPAD_R3)             snapshot.details = true;
        if (state.Gamepad.bLeftTrigger > 120)           snapshot.lt = true;
        if (state.Gamepad.bRightTrigger > 120)          snapshot.rt = true;
    }

    if (connected != NULL)
        *connected = pad_connected;

    return snapshot;
}

DirRepeater::DirRepeater()
    : initial_ms_(350), repeat_ms_(120), held_(false),
      last_dx_(0), last_dy_(0), next_repeat_ms_(0)
{
}

void DirRepeater::SetTiming(unsigned long initial_ms, unsigned long repeat_ms)
{
    initial_ms_ = initial_ms;
    repeat_ms_ = repeat_ms;
}

void DirRepeater::Reset()
{
    held_ = false;
    last_dx_ = 0;
    last_dy_ = 0;
    next_repeat_ms_ = 0;
}

DirEvent DirRepeater::Update(int dx, int dy, DirSource source, unsigned long now_ms)
{
    DirEvent event;
    event.source = source;
    event.time_ms = now_ms;

    if (dx == 0 && dy == 0)
    {
        held_ = false;
        last_dx_ = 0;
        last_dy_ = 0;
        return event;
    }

    if (!held_ || dx != last_dx_ || dy != last_dy_)
    {
        held_ = true;
        last_dx_ = dx;
        last_dy_ = dy;
        next_repeat_ms_ = now_ms + initial_ms_;
        event.active = true;
        event.dx = dx;
        event.dy = dy;
        return event;
    }

    if (now_ms >= next_repeat_ms_)
    {
        event.active = true;
        event.dx = dx;
        event.dy = dy;
        next_repeat_ms_ = now_ms + repeat_ms_;
    }

    return event;
}
