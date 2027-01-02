#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <algorithm>
#include <vector>

#ifdef _XBOX
#include <xtl.h>
#else
#include <windows.h>
#include <d3dx9.h>
#endif

#include "core_identity.h"
#include "d3d9_canvas.h"
#include "log_util.h"
#include "pixel_swizzle.h"
#include "platform_launcher.h"
#include "poster_wall.h"
#include "shape_pipeline.h"
#include "text_encoding.h"
#include "ui_audio.h"

#ifndef _XBOX
static LRESULT CALLBACK LiangJHWindowProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
{
    if (msg == WM_DESTROY)
    {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hwnd, msg, wparam, lparam);
}

static void InitLogFile()
{
    char exe_path[MAX_PATH];
    DWORD len = GetModuleFileNameA(NULL, exe_path, MAX_PATH);
    if (len == 0 || len >= MAX_PATH)
        return;

    char* slash = strrchr(exe_path, '\\');
    if (slash == NULL)
        return;
    *(slash + 1) = '\0';

    char dir_path[MAX_PATH];
    _snprintf(dir_path, sizeof(dir_path) - 1, "%slogs", exe_path);
    dir_path[sizeof(dir_path) - 1] = '\0';
    CreateDirectoryA(dir_path, NULL);

    char log_path[MAX_PATH];
    _snprintf(log_path, sizeof(log_path) - 1, "%s\\liangjh360.log", dir_path);
    log_path[sizeof(log_path) - 1] = '\0';
    LJLogSetFile(log_path);
}

static int RunDirRepeaterTest()
{
    int failures = 0;

    /* 按住方向 0~1000ms：预期 7 次事件（t0 + 350/470/590/710/830/950）。 */
    {
        DirRepeater repeater;
        unsigned long times[] =
        {
            0, 100, 200, 300, 349, 350, 400, 469, 470, 589, 590,
            709, 710, 829, 830, 949, 950, 1000
        };
        int events = 0;
        for (int i = 0; i < (int)(sizeof(times) / sizeof(times[0])); ++i)
        {
            DirEvent ev = repeater.Update(1, 0, DIR_KEYBOARD, times[i]);
            if (ev.active)
                ++events;
        }
        printf("[dir-repeater] hold-1000ms events=%d (expect 7)\n", events);
        if (events != 7) ++failures;
    }

    /* 快速点按 10 次：预期 10 次事件。 */
    {
        DirRepeater repeater;
        int events = 0;
        unsigned long t = 0;
        for (int i = 0; i < 10; ++i)
        {
            DirEvent down = repeater.Update(1, 0, DIR_KEYBOARD, t);
            if (down.active) ++events;
            t += 50;
            repeater.Update(0, 0, DIR_KEYBOARD, t);
            t += 50;
        }
        printf("[dir-repeater] tap-10 events=%d (expect 10)\n", events);
        if (events != 10) ++failures;
    }

    /* 按住 300ms：预期 1 次事件。 */
    {
        DirRepeater repeater;
        int events = 0;
        for (unsigned long t = 0; t <= 300; t += 50)
        {
            DirEvent ev = repeater.Update(0, 1, DIR_GAMEPAD, t);
            if (ev.active) ++events;
        }
        printf("[dir-repeater] hold-300ms events=%d (expect 1)\n", events);
        if (events != 1) ++failures;
    }

    return failures;
}

static bool ShapeNearlyEqual(float a, float b)
{
    float diff = a - b;
    if (diff < 0.0f)
        diff = -diff;
    return diff <= 1e-5f;
}

static int RunShapeTransformTest()
{
    int failures = 0;
    float x = 0.0f;
    float y = 0.0f;

    ShapePipeline::Transform(0.0f, 0.0f, 1280, 720, &x, &y);
    if (!ShapeNearlyEqual(x, -1.0f) || !ShapeNearlyEqual(y, 1.0f))
    {
        printf("FAIL transform top-left: %.6f %.6f\n", x, y);
        ++failures;
    }

    ShapePipeline::Transform(1280.0f, 720.0f, 1280, 720, &x, &y);
    if (!ShapeNearlyEqual(x, 1.0f) || !ShapeNearlyEqual(y, -1.0f))
    {
        printf("FAIL transform bottom-right: %.6f %.6f\n", x, y);
        ++failures;
    }

    ShapePipeline::Transform(640.0f, 360.0f, 1280, 720, &x, &y);
    if (!ShapeNearlyEqual(x, 0.0f) || !ShapeNearlyEqual(y, 0.0f))
    {
        printf("FAIL transform center: %.6f %.6f\n", x, y);
        ++failures;
    }

    ShapePipeline::Transform(640.0f, 360.0f, 640, 360, &x, &y);
    if (!ShapeNearlyEqual(x, 1.0f) || !ShapeNearlyEqual(y, -1.0f))
    {
        printf("FAIL transform alt-size: %.6f %.6f\n", x, y);
        ++failures;
    }

    /* 退化尺寸不得产生 NaN。 */
    ShapePipeline::Transform(100.0f, 100.0f, 0, 0, &x, &y);
    if (x != x || y != y)
    {
        printf("FAIL transform degenerate NaN\n");
        ++failures;
    }

    if (failures == 0)
        printf("shape transform ok\n");
    return failures;
}

static int RunShapeShaderTest()
{
    int failures = 0;
    ID3DXBuffer* code = NULL;
    ID3DXBuffer* errors = NULL;

    HRESULT hr = D3DXCompileShader(ShapePipeline::ShaderSource(),
                                   (UINT)strlen(ShapePipeline::ShaderSource()),
                                   NULL, NULL, "main_vs", "vs_2_0", 0,
                                   &code, &errors, NULL);
    if (errors != NULL)
    {
        errors->Release();
        errors = NULL;
    }
    if (SUCCEEDED(hr) && code != NULL)
    {
        code->Release();
        code = NULL;
    }
    else
    {
        printf("FAIL positive shader compile\n");
        ++failures;
    }

    /* 负样本必须编译失败，证明自测真实生效。 */
    const char* bad_source = "this is intentionally not valid hlsl";
    hr = D3DXCompileShader(bad_source, (UINT)strlen(bad_source), NULL, NULL,
                           "main_vs", "vs_2_0", 0, &code, &errors, NULL);
    if (errors != NULL)
    {
        errors->Release();
        errors = NULL;
    }
    if (code != NULL)
    {
        code->Release();
        code = NULL;
    }
    if (SUCCEEDED(hr))
    {
        printf("FAIL negative shader unexpectedly compiled\n");
        ++failures;
    }

    if (failures == 0)
        printf("shape shader ok\n");
    return failures;
}

static int RunShapeDegenerateTest()
{
    int failures = 0;

    ShapePipeline pipeline;
    pipeline.SetViewport(0, 0);
    pipeline.DrawFan(NULL, 0);
    pipeline.DrawList(NULL, 2);

    ShapeVertex dummy[3];
    memset(dummy, 0, sizeof(dummy));
    pipeline.DrawFan(dummy, 3);
    pipeline.DrawList(dummy, 3);

    float x = 0.0f;
    float y = 0.0f;
    ShapePipeline::Transform(0.0f, 0.0f, 0, 0, &x, &y);
    if (x != x || y != y)
    {
        printf("FAIL degenerate transform NaN\n");
        ++failures;
    }

    /* 无设备时画布的全部形状入口必须安全返回。 */
    D3D9Canvas canvas;
    canvas.FillRoundedRect(0.0f, 0.0f, 0.0f, 0.0f, -5.0f, 0xFFFFFFFF);
    canvas.DrawRoundedRectOutline(0.0f, 0.0f, 10.0f, 10.0f, 16.0f, 0.0f, 0xFFFFFFFF);
    canvas.DrawGlowRoundedRect(0.0f, 0.0f, 10.0f, 10.0f, 16.0f, 4.0f, 0xFFFFFFFF, 6, 3.0f);
    canvas.FillTriangle(0.0f, 0.0f, 1.0f, 1.0f, 2.0f, 2.0f, 0xFFFFFFFF);

    if (failures == 0)
        printf("shape degenerate ok\n");
    return failures;
}

static int RunEncodingTest()
{
    int failures = 0;
    /* GBK: 红白机（Xbox 端 XDK 编译结果同样为这 6 个字节）。 */
    const char* gbk_text = "\xBA\xEC\xB0\xD7\xBB\xFA";
    const char* utf8_text = "红白机";

    if (!IsValidUtf8(NULL) || !IsValidUtf8("") || !IsValidUtf8("ABC"))
    {
        printf("FAIL utf8 ascii/null\n");
        ++failures;
    }
    if (!IsValidUtf8(utf8_text))
    {
        printf("FAIL utf8 chinese rejected\n");
        ++failures;
    }
    if (IsValidUtf8(gbk_text))
    {
        printf("FAIL gbk bytes accepted as utf8\n");
        ++failures;
    }
    if (IsValidUtf8("\xC0\xAF") || IsValidUtf8("\xED\xA0\x80") ||
        IsValidUtf8("\xE7\xBA") || IsValidUtf8("\xF4\x90\x80\x80"))
    {
        printf("FAIL utf8 invalid class accepted\n");
        ++failures;
    }

    if (SanitizeToUtf8(std::string(utf8_text)) != std::string(utf8_text))
    {
        printf("FAIL sanitize changed valid utf8\n");
        ++failures;
    }
    if (SanitizeToUtf8(std::string(gbk_text)) != std::string(utf8_text))
    {
        printf("FAIL sanitize gbk -> utf8\n");
        ++failures;
    }
    /* 非法单字节在 Windows 端可能转成 GBK 私用区字符，但输出必须始终是合法 UTF-8。 */
    std::string invalid_byte = SanitizeToUtf8(std::string("\xFF", 1));
    if (!IsValidUtf8(invalid_byte.c_str()))
    {
        printf("FAIL sanitize invalid byte not utf8\n");
        ++failures;
    }

    printf(failures == 0 ? "ENCODING_OK\n" : "ENCODING_FAIL\n");
    return failures;
}

static int RunP2Test()
{
    int failures = 0;

    /* 1. 中英文混排视觉宽度截断测试：altered_beast（13*55=715）在中文模式下不得误截断。 */
    int w_altered = PosterWall::MeasureTitleVisualWidth("altered_beast");
    std::string t_altered = PosterWall::TruncateTitleByWidth("altered_beast", 935);
    if (w_altered != 715 || t_altered != "altered_beast")
    {
        printf("FAIL p2 width altered_beast w=%d out=%s\n", w_altered, t_altered.c_str());
        ++failures;
    }

    std::string long_zh = "\xE8\xB6\x85\xE7\xBA\xA7\xE9\xA9\xAC\xE9\x87\x8C\xE5\xA5\xA5\xE5\x85\x84\xE5\xBC\x9F\xE4\xBC\xA0\xE5\xA5\x87\xE7\x89\x88\xE5\x90\x88\xE9\x9B\x86"; /* 12 汉字=1200 */
    int w_zh = PosterWall::MeasureTitleVisualWidth(long_zh.c_str());
    std::string t_zh = PosterWall::TruncateTitleByWidth(long_zh, 935);
    int w_zh_trunc = PosterWall::MeasureTitleVisualWidth(t_zh.c_str());
    if (w_zh != 1200 || t_zh.size() <= 3 || w_zh_trunc > 935 ||
        t_zh.compare(t_zh.size() - 3, 3, "...") != 0)
    {
        printf("FAIL p2 zh truncate w=%d trunc_w=%d out=%s\n", w_zh, w_zh_trunc, t_zh.c_str());
        ++failures;
    }

    /* 2. 可写数据目录回退探测（创建临时 data\saves 与 data\states）。 */
    char temp_dir[MAX_PATH];
    if (GetTempPathA(MAX_PATH, temp_dir) > 0)
    {
        std::string probe_root = std::string(temp_dir) + "liangjh_p2_probe";
        std::string resolved = CoreIdentity::ResolveWritableDataDir(probe_root);
        std::string expect_data = probe_root + "\\data";
        if (resolved != expect_data ||
            GetFileAttributesA((expect_data + "\\saves").c_str()) == INVALID_FILE_ATTRIBUTES ||
            GetFileAttributesA((expect_data + "\\states").c_str()) == INVALID_FILE_ATTRIBUTES)
        {
            printf("FAIL p2 writable data dir resolved=%s\n", resolved.c_str());
            ++failures;
        }
        RemoveDirectoryA((expect_data + "\\saves").c_str());
        RemoveDirectoryA((expect_data + "\\states").c_str());
        RemoveDirectoryA(expect_data.c_str());
        RemoveDirectoryA(probe_root.c_str());
    }

    /* 3. UI 音频初始化、无头静默保护、静音与暂停生命周期。 */
    {
        UiAudio audio;
        audio.Init("", true, true);
        audio.PlaySfx(UI_SFX_MOVE);
        audio.PlaySfx(UI_SFX_CONFIRM);
        audio.SetEnabled(false);
        audio.Pause(true);
        audio.Pause(false);
        audio.SetEnabled(true);
        audio.Update();
        audio.Shutdown();
    }

    /* 4. 画面比例 4 档归一化与渐进宽屏切换顺序（4:3 <-> 3:2 <-> 16:9 <-> 铺满）。 */
    if (NormalizeAspectRatioMode(-1) != ASPECT_MODE_4_3 ||
        NormalizeAspectRatioMode(99) != ASPECT_MODE_4_3 ||
        NormalizeAspectRatioMode(ASPECT_MODE_FILL) != ASPECT_MODE_FILL ||
        NormalizeAspectRatioMode(ASPECT_MODE_16_9) != ASPECT_MODE_16_9 ||
        NormalizeAspectRatioMode(ASPECT_MODE_3_2) != ASPECT_MODE_3_2)
    {
        printf("FAIL p2 aspect normalize\n");
        ++failures;
    }
    if (StepAspectRatioMode(ASPECT_MODE_4_3, 1) != ASPECT_MODE_3_2 ||
        StepAspectRatioMode(ASPECT_MODE_3_2, 1) != ASPECT_MODE_16_9 ||
        StepAspectRatioMode(ASPECT_MODE_16_9, 1) != ASPECT_MODE_FILL ||
        StepAspectRatioMode(ASPECT_MODE_FILL, 1) != ASPECT_MODE_4_3 ||
        StepAspectRatioMode(ASPECT_MODE_4_3, -1) != ASPECT_MODE_FILL)
    {
        printf("FAIL p2 aspect step\n");
        ++failures;
    }

    printf(failures == 0 ? "P2_TEST_OK\n" : "P2_TEST_FAIL\n");
    return failures;
}
#endif

#ifdef _XBOX
/* 真机日志落盘：优先 xex 同级的 game:\log，其次 Usb0:\log；均不可写则退回调试输出。 */
static void InitXboxLogFile()
{
    const char* paths[2] =
    {
        "game:\\log\\liangjh360.log",
        "Usb0:\\log\\liangjh360.log"
    };

    for (int i = 0; i < 2; ++i)
    {
        FILE* fp = fopen(paths[i], "a");
        if (fp != NULL)
        {
            fclose(fp);
            LJLogSetFile(paths[i]);
            return;
        }
    }
}
#endif

int main(int argc, char* argv[])
{
    (void)argc;
    (void)argv;

    int max_frames = 0;
    int initial_language = -1;
    int initial_category = 0;
    int initial_page = 0;
    bool auto_launch = false;
    const char* screenshot_path = NULL;
    bool dump_roms = false;
    bool dump_cache = false;
    bool input_log = false;
    bool stats = false;
    bool cycle_pages = false;
    bool no_input = false;
    bool dump_launch = false;
    bool test_pixel_swizzle = false;
    bool test_dir_repeater = false;
    bool test_sidebar = false, test_library = false;
    bool shape_probe = false;
    int shape_backend = 0; /* 0=fixed, 1=hlsl */
    bool shape_stats = false;
    int device_cycle = 0;
    bool shape_force_fail = false;
    bool test_shape_transform = false;
    bool test_shape_shader = false;
    bool test_shape_degenerate = false;
    bool test_encoding = false;
    bool test_p2 = false;
    bool open_settings = false;
    int detail_tab = -1;
    bool open_guide = false;
    bool force_async_covers = false;
    bool test_idle = false;
    int sweep_pages = 0, sweep_hold = 2;

#ifndef _XBOX
    for (int i = 1; i < argc; ++i)
    {
        if (strcmp(argv[i], "--frames") == 0 && i + 1 < argc)
            max_frames = atoi(argv[++i]);
        else if (strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc)
            screenshot_path = argv[++i];
        else if (strcmp(argv[i], "--lang") == 0 && i + 1 < argc)
            initial_language = (strcmp(argv[++i], "en") == 0) ? 1 : 0;
        else if (strcmp(argv[i], "--category") == 0 && i + 1 < argc)
            initial_category = atoi(argv[++i]);
        else if (strcmp(argv[i], "--page") == 0 && i + 1 < argc)
            initial_page = atoi(argv[++i]);
        else if (strcmp(argv[i], "--auto-launch") == 0)
            auto_launch = true;
        else if (strcmp(argv[i], "--dump-roms") == 0)
            dump_roms = true;
        else if (strcmp(argv[i], "--dump-cache") == 0)
            dump_cache = true;
        else if (strcmp(argv[i], "--input-log") == 0)
            input_log = true;
        else if (strcmp(argv[i], "--no-input") == 0)
            no_input = true;
        else if (strcmp(argv[i], "--cycle-pages") == 0)
            cycle_pages = true;
        else if (strcmp(argv[i], "--stats") == 0)
            stats = true;
        else if (strcmp(argv[i], "--dump-launch") == 0)
            dump_launch = true;
        else if (strcmp(argv[i], "--test-pixel-swizzle") == 0)
            test_pixel_swizzle = true;
        else if (strcmp(argv[i], "--test-sidebar") == 0)
            test_sidebar = true;
        else if (strcmp(argv[i], "--test-library") == 0)
            test_library = true;
        else if (strcmp(argv[i], "--test-dir-repeater") == 0)
            test_dir_repeater = true;
        else if (strcmp(argv[i], "--shape-probe") == 0)
            shape_probe = true;
        else if (strncmp(argv[i], "--shape-backend=", 16) == 0)
            shape_backend = (strcmp(argv[i] + 16, "hlsl") == 0) ? 1 : 0;
        else if (strcmp(argv[i], "--shape-stats") == 0)
            shape_stats = true;
        else if (strncmp(argv[i], "--device-cycle=", 15) == 0)
            device_cycle = atoi(argv[i] + 15);
        else if (strcmp(argv[i], "--shape-force-compile-fail") == 0)
            shape_force_fail = true;
        else if (strcmp(argv[i], "--test-shape-transform") == 0)
            test_shape_transform = true;
        else if (strcmp(argv[i], "--test-shape-shader") == 0)
            test_shape_shader = true;
        else if (strcmp(argv[i], "--test-shape-degenerate") == 0)
            test_shape_degenerate = true;
        else if (strcmp(argv[i], "--test-encoding") == 0)
            test_encoding = true;
        else if (strcmp(argv[i], "--test-p2") == 0)
            test_p2 = true;
        else if (strcmp(argv[i], "--open-settings") == 0)
            open_settings = true;
        else if (strcmp(argv[i], "--details") == 0 && i + 1 < argc)
            detail_tab = atoi(argv[++i]);
        else if (strcmp(argv[i], "--open-guide") == 0)
            open_guide = true;
        else if (strcmp(argv[i], "--test-idle") == 0)
            test_idle = true;
        else if (strcmp(argv[i], "--sweep-pages") == 0 && i + 1 < argc)
            sweep_pages = atoi(argv[++i]);
        else if (strcmp(argv[i], "--sweep-hold") == 0 && i + 1 < argc)
            sweep_hold = atoi(argv[++i]);
        else if (strcmp(argv[i], "--async-covers") == 0)
            force_async_covers = true;
        else if (strcmp(argv[i], "--launch-context") == 0)
            ++i;
        else
            printf("Unknown argument ignored: %s\n", argv[i]);
    }
#endif

#ifndef _XBOX
    if (test_shape_transform)
    {
        int failures = RunShapeTransformTest();
        return failures;
    }
    if (test_shape_shader)
    {
        int failures = RunShapeShaderTest();
        return failures;
    }
    if (test_shape_degenerate)
    {
        int failures = RunShapeDegenerateTest();
        printf(failures == 0 ? "SHAPE_DEGENERATE_OK\n" : "SHAPE_DEGENERATE_FAIL\n");
        return failures;
    }
    if (test_encoding)
        return RunEncodingTest();
    if (test_p2)
        return RunP2Test();
#endif

#ifndef _XBOX
    if (test_dir_repeater)
    {
        int failures = RunDirRepeaterTest();
        printf(failures == 0 ? "DIR_REPEATER_OK\n" : "DIR_REPEATER_FAIL\n");
        return failures;
    }
#endif

    if (test_pixel_swizzle)
    {
        LjColor32 color = SwizzleARGB(128, 255, 0, 0);
        if (color != 0x80FF0000u)
        {
            printf("FAIL swizzle: expected 0x80FF0000, got 0x%08lX\n", (unsigned long)color);
            return 1;
        }

        /* 交换 G/B 的用例必须与原值不同。 */
        LjColor32 swapped = SwizzleARGB(128, 0, 255, 0);
        if (swapped == 0x80FF0000u)
        {
            printf("FAIL swizzle: G/B channel swap not detected\n");
            return 1;
        }

        printf("OK swizzle: 0x%08lX\n", (unsigned long)color);
        return 0;
    }

#ifdef _XBOX
    InitXboxLogFile();
#else
    InitLogFile();
#endif

    if (dump_roms)
    {
        PosterWall wall;
        wall.SetHeadlessAudio(true);
        wall.Init(NULL);
        wall.DumpRoms();
        wall.Shutdown();
        return 0;
    }

    if (test_sidebar || test_library)
    {
        initial_category = 0;
        no_input = true;
        max_frames = 2;
    }
    if (screenshot_path != NULL && max_frames <= 0)
        max_frames = 1;
    if (auto_launch && max_frames <= 0)
        max_frames = 10;

#ifndef _XBOX
    WNDCLASSA wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.lpfnWndProc = LiangJHWindowProc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.lpszClassName = "LiangJH360Window";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassA(&wc);

    RECT client_rect;
    client_rect.left = 0;
    client_rect.top = 0;
    client_rect.right = 1280;
    client_rect.bottom = 720;
    AdjustWindowRect(&client_rect, WS_OVERLAPPEDWINDOW, FALSE);

    /* 字面量已统一 UTF-8；ANSI 窗口 API 用 ASCII 标题，宽字符标题在创建后设置。 */
    HWND hwnd = CreateWindowA("LiangJH360Window", "LiangJH360",
                              WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                              client_rect.right - client_rect.left,
                              client_rect.bottom - client_rect.top,
                              NULL, NULL, GetModuleHandleA(NULL), NULL);
    if (hwnd == NULL)
        return 1;

    SetWindowTextW(hwnd, L"LiangJH360 - 复古游戏模拟器");
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    if (device_cycle > 0)
    {
        int total_created = 0;
        int total_released = 0;
        int last_created = 0;
        int last_released = 0;
        for (int cycle = 0; cycle < device_cycle; ++cycle)
        {
            D3D9Canvas cycle_canvas;
            cycle_canvas.SetShapeBackend(SHAPE_BACKEND_HLSL);
            if (!cycle_canvas.Init(hwnd, 1280, 720, true))
                return 2;
            ShapeResourceStats created_stats = cycle_canvas.ShapeResources();
            last_created = created_stats.created_this;
            total_created += created_stats.created_this;
            cycle_canvas.Shutdown();
            ShapeResourceStats released_stats = cycle_canvas.ShapeResources();
            last_released = released_stats.released_this;
            total_released += released_stats.released_this;
        }
        printf("[device-cycle] cycle=%d last_created=%d last_released=%d total_created=%d total_released=%d outstanding=%d\n",
               device_cycle, last_created, last_released, total_created, total_released,
               total_created - total_released);
        if (max_frames <= 0)
            max_frames = 3;
    }

    D3D9Canvas canvas;
    if (shape_force_fail || device_cycle > 0)
        shape_backend = 1;
    canvas.SetShapeBackend((ShapeBackend)shape_backend);
    canvas.SetShapeForceCompileFail(shape_force_fail);
    if (!canvas.Init(hwnd, 1280, 720, true))
        return 2;
#else
    D3D9Canvas canvas;
    canvas.SetShapeBackend(SHAPE_BACKEND_HLSL);
    if (!canvas.Init(NULL, 1280, 720, false))
        return 2;
#endif

    LARGE_INTEGER frequency, init_start, frame_begin, frame_finish;
    const bool precise = stats && QueryPerformanceFrequency(&frequency) &&
                         frequency.QuadPart > 0 && QueryPerformanceCounter(&init_start);
    PosterWall wall;
    const bool deterministic_test = (max_frames > 0 || screenshot_path != NULL || shape_probe);
    wall.SetHeadlessAudio(deterministic_test);
    wall.SetAsyncCovers(force_async_covers || !deterministic_test);
    LaunchContext return_ctx;
    bool returning = PlatformLauncher::ReadLaunchContext(&return_ctx) &&
                     return_ctx.mode == MODE_RETURN_MENU;
    wall.Init(canvas.Device(), initial_category, initial_page, initial_language,
              returning ? &return_ctx : NULL);
    wall.SetShapeProbe(shape_probe);
    wall.SetDiagnostics(dump_launch);
    wall.SetInputLog(input_log);
#ifndef _XBOX
    if ((test_sidebar && !wall.TestSidebar()) || (test_library && !wall.TestLibrary()))
    {
        printf("Library or sidebar test failed\n");
        wall.Shutdown();
        canvas.Shutdown();
        return 1;
    }
#endif
    if (open_guide)
        wall.OpenSettings(true);
    else if (open_settings)
        wall.OpenSettings(false);
    else if (detail_tab >= 0 && detail_tab < 4)
        wall.OpenDetails(detail_tab);

    if (auto_launch)
        wall.LaunchFocusedGame();

    printf("LiangJH360 UI started: 1280x720 (%s)\n",
           max_frames > 0 ? "self-test" : "interactive");

    DWORD last_tick = GetTickCount();
    int frames = 0, drawn = 0;
    DWORD last_draw = last_tick;
    const bool on_demand = !deterministic_test || test_idle;
    bool running = true;
    double total_frame_ms = 0.0;
    double max_frame_ms = 0.0;
    double first_ms = 0.0, startup_ms = 0.0;
    std::vector<double> samples;

#ifndef _XBOX
    int wheel_delta = 0;
#endif
    while (running)
    {
#ifndef _XBOX
        MSG msg;
        while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE))
        {
            if (msg.message == WM_QUIT)
                running = false;
            if (msg.hwnd == hwnd && (msg.message == WM_PAINT || msg.message == WM_SIZE ||
                msg.message == WM_ACTIVATE || msg.message == WM_LBUTTONDOWN || msg.message == WM_MOUSEWHEEL))
                wall.Invalidate();
            if (msg.hwnd == hwnd && msg.message == WM_LBUTTONDOWN)
            {
                RECT client;
                if (GetClientRect(hwnd, &client))
                    wall.ClickSearch((short)LOWORD(msg.lParam), (short)HIWORD(msg.lParam),
                                     client.right, client.bottom);
            }
            if (msg.hwnd == hwnd && msg.message == WM_MOUSEWHEEL)
            {
                POINT pt = msg.pt;
                RECT client;
                if (ScreenToClient(hwnd, &pt) && GetClientRect(hwnd, &client) && PtInRect(&client, pt))
                {
                    wheel_delta += (short)HIWORD(msg.wParam);
                    wall.ScrollSidebar(-wheel_delta / WHEEL_DELTA, pt.x, client.right);
                    wheel_delta %= WHEEL_DELTA;
                }
                continue;
            }
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
#endif

        DWORD frame_start = GetTickCount();
        if (precise) QueryPerformanceCounter(&frame_begin);
        DWORD now = frame_start;
        float dt = (float)(now - last_tick) / 1000.0f;
        if (dt > 0.1f) dt = 0.1f;
        if (dt <= 0.0f) dt = 0.001f;
        last_tick = now;

        if (cycle_pages && frames > 0) wall.SetPage(frames % 2);
#ifndef _XBOX
        // Cold forward sweep, immediate reversal, then dwell for async completion.
        if (sweep_pages > 1 && sweep_pages <= 100000 && sweep_hold > 0 &&
            frames > 0 && frames % sweep_hold == 0)
        {
            int step = frames / sweep_hold;
            int last = sweep_pages - 1;
            if (step <= 2 * last) wall.SetPage(step <= last ? step : 2 * last - step);
        }
#endif
        wall.Update(dt, !no_input);
        if (wall.WantsExit())
            running = false;

        const int shot_frame = (force_async_covers && max_frames > 1) ? (max_frames - 1) : 0;
        const bool capture = screenshot_path && frames == shot_frame;
        // Continue polling input and pumping audio every tick. A low-frequency
        // refresh also restores the framebuffer after a system overlay.
        const bool draw = !on_demand || wall.NeedsRedraw() || capture || now - last_draw >= 1000;
        if (draw)
        {
            canvas.BeginFrame(D3DCOLOR_XRGB(0xF7, 0xF6, 0xF2));
            wall.Render(canvas);
            canvas.EndFrame();
            last_draw = now;
            ++drawn;
        }

        if (precise) QueryPerformanceCounter(&frame_finish);
        if (shape_stats && draw)
            canvas.DumpShapeStats(frames);
        if (capture)
        {
            if (canvas.SaveScreenshot(screenshot_path))
                printf("Screenshot saved: %s\n", screenshot_path);
            else
                printf("Screenshot failed\n");
        }

        DWORD frame_end = GetTickCount();
        double frame_ms = precise
            ? 1000.0 * (frame_finish.QuadPart - frame_begin.QuadPart) / frequency.QuadPart
            : (double)(frame_end - frame_start);
        if (frames == 0) {
            first_ms = frame_ms;
            if (precise) startup_ms = 1000.0 * (frame_finish.QuadPart - init_start.QuadPart) / frequency.QuadPart;
        }
        else if (stats)
        {
            if (samples.size() < 10000) samples.push_back(frame_ms);
            total_frame_ms += frame_ms;
            if (frame_ms > max_frame_ms)
                max_frame_ms = frame_ms;
        }

        ++frames;
        if (max_frames > 0 && frames >= max_frames)
            running = false;

        // Allow for time already spent on input, drawing and presentation.
        const DWORD elapsed = frame_end - frame_start;
        if (elapsed < 16)
            Sleep(16 - elapsed);
    }

    if (stats)
    {
        double avg_ms = (frames > 1) ? (total_frame_ms / (frames - 1)) : 0.0;
        std::sort(samples.begin(), samples.end());
        const double p99 = samples.empty() ? 0 : samples[(samples.size() * 99 - 1) / 100];
        printf("[render] draws=%d skipped=%d tick_p99_ms=%.2f\n", drawn, frames - drawn, p99);
        const double p95 = samples.empty() ? 0 : samples[(samples.size() * 95 - 1) / 100];
        printf("[stats] frames=%d avg_ms=%.2f max_ms=%.2f p95_ms=%.2f first_ms=%.2f wall_startup_ms=%.2f\n",
               frames, avg_ms, max_frame_ms, p95, first_ms, startup_ms);
    }

    /* 阶段五遗漏修复：--dump-cache 解析后未消费，退出前输出封面 LRU 统计。 */
    if (dump_cache)
        wall.DumpCache();

    wall.Shutdown();
    canvas.Shutdown();

    if (shape_stats)
        canvas.DumpShapeTotals();

    return 0;
}
