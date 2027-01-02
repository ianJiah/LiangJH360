#include "poster_wall.h"

#include "core_identity.h"
#include "locale_manager.h"
#include "log_util.h"
#include "pinyin_initials.h"
#include "pixel_swizzle.h"
#include "platform_launcher.h"
#include "text_encoding.h"
#define LJH_FRONTEND_ZIP
#include "../salvia/unzip/ZipBrowser.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <utility>
#include <vector>

#ifdef _XBOX
#include <xtl.h>
#else
#include <windows.h>
#endif

#ifndef INVALID_FILE_ATTRIBUTES
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#endif

/* 基准分辨率：1280x720（设计文档 3.1）。 */
static const float kScreenW  = 1280.0f;
static const float kScreenH  = 720.0f;
static const float kSidebarW = 220.0f;
static const int kSidebarSearch = -1;
static const int kSidebarRows = 5;
static const float kSidebarInset = 16.0f;
static const float kSearchY = 24.0f;
static const float kSearchH = 56.0f;
static const float kCardW    = 232.0f;
static const float kCardH    = 272.0f;
static const float kGapX     = 28.0f;
static const float kGapY     = 32.0f;
static const float kGridX    = kSidebarW + 24.0f;
static const float kGridY    = 48.0f;

static const D3DCOLOR kColorSidebar     = D3DCOLOR_XRGB(0xEF, 0xEC, 0xE6);
static const D3DCOLOR kColorCard        = D3DCOLOR_XRGB(0xFF, 0xFF, 0xFF);
static const D3DCOLOR kColorText        = D3DCOLOR_XRGB(0x1A, 0x1A, 0x1A);
static const D3DCOLOR kColorTextMuted   = D3DCOLOR_XRGB(0x59, 0x59, 0x54);
static const D3DCOLOR kColorOverlayBg   = D3DCOLOR_XRGB(0xF7, 0xF6, 0xF2);
static const D3DCOLOR kColorFocus       = D3DCOLOR_XRGB(0x10, 0x7C, 0x10);
static const D3DCOLOR kColorFocusGlow   = D3DCOLOR_XRGB(0x22, 0xC5, 0x5E);
static const D3DCOLOR kColorXboxGuide   = D3DCOLOR_XRGB(0x44, 0x96, 0x29);
static const D3DCOLOR kColorButtonA     = D3DCOLOR_XRGB(0x10, 0x7C, 0x10);
static const D3DCOLOR kColorButtonX     = D3DCOLOR_XRGB(0x1F, 0x36, 0xE0);
static const D3DCOLOR kColorButtonY     = D3DCOLOR_XRGB(0xE0, 0xC1, 0x1F);
static const D3DCOLOR kColorButtonB     = D3DCOLOR_XRGB(0xD1, 0x28, 0x19);

/*
 * 统一平台配置表（Phase 2 新增超级任天堂 SFC）。
 * 所有侧栏展示、标题栏、目录扫描、封面路径与核心调度均从此表派生。
 */
static const SystemPlatformSpec kPlatforms[] =
{
#define LJ_PLATFORM(sys, dir, core, ext, icon, zh, en, titleZh, titleEn) \
    {sys, dir, core, icon, zh, en, titleZh, titleEn},
#include "platforms.inc"
#undef LJ_PLATFORM
};
static const int kPlatformCount = (int)(sizeof(kPlatforms) / sizeof(kPlatforms[0]));
static const int kCatRecent = kPlatformCount;
static const int kCatFavorites = kPlatformCount + 1;
static const int kCategoryCount = kPlatformCount + 2;
static const int kMaxRecentGames = 8;

namespace
{
bool EqualsIgnoreCase(const std::string& a, const std::string& b)
{
    if (a.size() != b.size())
        return false;
    for (size_t i = 0; i < a.size(); ++i)
    {
        if (tolower((unsigned char)a[i]) != tolower((unsigned char)b[i]))
            return false;
    }
    return true;
}

std::string FileNamePart(const std::string& path)
{
    size_t pos = path.find_last_of("\\/");
    return (pos == std::string::npos) ? path : path.substr(pos + 1);
}

bool SystemFromDirName(const std::string& dir, SystemKey* out_sys)
{
    for (int i = 0; i < kPlatformCount; ++i)
    {
        if (EqualsIgnoreCase(dir, kPlatforms[i].sys_dir))
        {
            if (out_sys != NULL)
                *out_sys = kPlatforms[i].sys;
            return true;
        }
    }
    return false;
}

/*
 * 计算标题视觉宽度（单位：ASCII 半角计 55，CJK/多字节全角字符计 100）。
 * 让纯英文或中英混排短名在中文界面下也能充分利用卡片水平空间。
 */
int TextVisualWidth(const char* text)
{
    if (text == NULL || text[0] == '\0')
        return 0;

    int width = 0;
    const unsigned char* p = (const unsigned char*)text;
    const bool utf8 = IsValidUtf8(text);
    while (*p != 0)
    {
        if (*p < 0x80)
        {
            width += 55;
            ++p;
        }
        else if (utf8)
        {
            ++p;
            while ((*p & 0xC0) == 0x80)
                ++p;
            width += 100;
        }
#ifdef _XBOX
        else if (*p >= 0x81 && *p <= 0xFE && p[1] >= 0x40 && p[1] <= 0xFE && p[1] != 0x7F)
        {
            p += 2;
            width += 100;
        }
#endif
        else
        {
            ++p;
            width += 100;
        }
    }
    return width;
}

/* 按视觉宽度上限截断字符串，超出时追加 "..." 并保持总视觉宽度不超过 max_units。 */
std::string TextTruncateByWidth(const std::string& text, int max_units)
{
    if (max_units <= 0 || TextVisualWidth(text.c_str()) <= max_units)
        return text;

    static const int kEllipsisUnits = 165; /* "..." = 3 * 55 */
    int prefix_budget = max_units - kEllipsisUnits;
    if (prefix_budget < 100)
        prefix_budget = max_units;

    const bool utf8 = IsValidUtf8(text.c_str());
    int accum = 0;
    size_t i = 0;
    while (i < text.size())
    {
        unsigned char c = (unsigned char)text[i];
        size_t step = 1;
        int char_units = 55;
        if (c < 0x80)
        {
            step = 1;
            char_units = 55;
        }
        else if (utf8)
        {
            step = 1;
            while (i + step < text.size() && ((unsigned char)text[i + step] & 0xC0) == 0x80)
                ++step;
            char_units = 100;
        }
#ifdef _XBOX
        else if (c >= 0x81 && c <= 0xFE && i + 1 < text.size() &&
                 (unsigned char)text[i + 1] >= 0x40 && (unsigned char)text[i + 1] <= 0xFE &&
                 (unsigned char)text[i + 1] != 0x7F)
        {
            step = 2;
            char_units = 100;
        }
#endif
        else
        {
            step = 1;
            char_units = 100;
        }

        if (accum + char_units > prefix_budget)
            break;
        accum += char_units;
        i += step;
    }

    if (i >= text.size())
        return text;
    return text.substr(0, i) + "...";
}

bool FileExists(const std::string& path)
{
    return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

const char* AspectModeLabel(int mode, int language)
{
    const bool en = (language != 0);
    switch (NormalizeAspectRatioMode(mode))
    {
    case ASPECT_MODE_3_2:  return en ? "Classic 3:2"  : "经典 3:2";
    case ASPECT_MODE_16_9: return en ? "Classic 16:9" : "经典 16:9";
    case ASPECT_MODE_FILL: return en ? "Fill Screen"  : "铺满全屏";
    case ASPECT_MODE_4_3:
    default:               return en ? "Classic 4:3"  : "经典 4:3";
    }
}

std::string ExeDirectory()
{
#ifdef _XBOX
    return "game:\\";
#else
    char exe_path[MAX_PATH];
    DWORD len = GetModuleFileNameA(NULL, exe_path, MAX_PATH);
    if (len == 0 || len >= MAX_PATH)
        return "";

    char* slash = strrchr(exe_path, '\\');
    if (slash != NULL)
        *(slash + 1) = '\0';
    return std::string(exe_path);
#endif
}

bool IsDirectory(const std::string& path)
{
    DWORD attributes = GetFileAttributesA(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES &&
           (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

std::string ResolveAssetDirectory(const std::string& exe_dir)
{
    if (IsDirectory(exe_dir + "assets"))
        return exe_dir;

#ifndef _XBOX
    char current_dir[MAX_PATH];
    DWORD length = GetCurrentDirectoryA(MAX_PATH, current_dir);
    if (length > 0 && length < MAX_PATH)
    {
        std::string working_dir(current_dir);
        if (!working_dir.empty() && working_dir[working_dir.size() - 1] != '\\')
            working_dir += "\\";
        if (IsDirectory(working_dir + "assets"))
            return working_dir;
    }
#endif

    return exe_dir;
}

void DrawCategoryIcon(D3D9Canvas& canvas, SystemKey sys, float x, float y, D3DCOLOR color,
                      float scale)
{
    float s = (scale > 0.0f) ? scale : 1.0f;
    D3DCOLOR cutout = D3DCOLOR_XRGB(0xFF, 0xFF, 0xFF);
    if (sys == SYS_NES || sys == SYS_PCE || sys == SYS_SGX)
    {
        canvas.DrawRoundedRectOutline(x + 7.0f * s, y + 6.0f * s, 58.0f * s, 42.0f * s,
                                      8.0f * s, 5.0f * s, color);
        canvas.FillRoundedRect(x + 16.0f * s, y + 14.0f * s, 40.0f * s, 5.0f * s,
                               2.0f * s, color);
        canvas.FillRoundedRect(x + 16.0f * s, y + 27.0f * s, 25.0f * s, 5.0f * s,
                               2.0f * s, color);
    }
    else if (sys == SYS_SEGA || sys == SYS_SMS || sys == SYS_SG1000)
    {
        canvas.FillRoundedRect(x + 4.0f * s, y + 13.0f * s, 64.0f * s, 35.0f * s,
                               16.0f * s, color);
        canvas.FillRoundedRect(x + 15.0f * s, y + 22.0f * s, 6.0f * s, 20.0f * s,
                               2.0f * s, cutout);
        canvas.FillRoundedRect(x + 8.0f * s, y + 29.0f * s, 20.0f * s, 6.0f * s,
                               2.0f * s, cutout);
        canvas.FillRoundedRect(x + 47.0f * s, y + 23.0f * s, 8.0f * s, 8.0f * s,
                               4.0f * s, cutout);
        canvas.FillRoundedRect(x + 57.0f * s, y + 33.0f * s, 8.0f * s, 8.0f * s,
                               4.0f * s, cutout);
    }
    else if (sys == SYS_GB || sys == SYS_GBC)
    {
        /* GB / GBC 经典竖版掌机造型。 */
        canvas.FillRoundedRect(x + 9.0f * s, y + 1.0f * s, 54.0f * s, 52.0f * s,
                               11.0f * s, color);
        canvas.FillRoundedRect(x + 18.0f * s, y + 8.0f * s, 36.0f * s, 26.0f * s,
                               4.0f * s, cutout);
        canvas.FillRoundedRect(x + 17.0f * s, y + 40.0f * s, 7.0f * s, 7.0f * s,
                               3.0f * s, cutout);
        canvas.FillRoundedRect(x + 26.0f * s, y + 42.0f * s, 15.0f * s, 4.0f * s,
                               2.0f * s, cutout);
        canvas.FillRoundedRect(x + 48.0f * s, y + 40.0f * s, 6.0f * s, 6.0f * s,
                               3.0f * s, cutout);
    }
    else if (sys == SYS_GBA || sys == SYS_GG)
    {
        /* GBA 经典横版掌机造型：左侧十字键 + 中央宽屏 + 右侧双斜键。 */
        canvas.FillRoundedRect(x + 4.0f * s, y + 12.0f * s, 64.0f * s, 30.0f * s,
                               13.0f * s, color);
        canvas.FillRoundedRect(x + 21.0f * s, y + 17.0f * s, 30.0f * s, 20.0f * s,
                               3.0f * s, cutout);
        canvas.FillRoundedRect(x + 11.5f * s, y + 20.5f * s, 4.0f * s, 13.0f * s,
                               1.5f * s, cutout);
        canvas.FillRoundedRect(x + 7.0f * s, y + 25.0f * s, 13.0f * s, 4.0f * s,
                               1.5f * s, cutout);
        canvas.FillRoundedRect(x + 54.0f * s, y + 28.0f * s, 5.5f * s, 5.5f * s,
                               2.75f * s, cutout);
        canvas.FillRoundedRect(x + 59.5f * s, y + 21.5f * s, 5.5f * s, 5.5f * s,
                               2.75f * s, cutout);
    }
    else if (sys == SYS_NGP)
    {
        /* NGP / NGPC 掌机造型：微拱机身 + 左侧标志性圆盘摇杆 + 中央屏幕 + 右侧双键。 */
        canvas.FillRoundedRect(x + 4.0f * s, y + 14.0f * s, 64.0f * s, 28.0f * s,
                               10.0f * s, color);
        canvas.FillRoundedRect(x + 18.0f * s, y + 10.0f * s, 36.0f * s, 8.0f * s,
                               4.0f * s, color);
        canvas.FillRoundedRect(x + 23.0f * s, y + 18.0f * s, 26.0f * s, 19.0f * s,
                               2.5f * s, cutout);
        canvas.FillRoundedRect(x + 8.5f * s, y + 21.5f * s, 12.0f * s, 12.0f * s,
                               6.0f * s, cutout);
        canvas.FillRoundedRect(x + 11.5f * s, y + 24.5f * s, 6.0f * s, 6.0f * s,
                               3.0f * s, color);
        canvas.FillRoundedRect(x + 52.5f * s, y + 28.0f * s, 5.5f * s, 5.5f * s,
                               2.75f * s, cutout);
        canvas.FillRoundedRect(x + 58.5f * s, y + 21.5f * s, 5.5f * s, 5.5f * s,
                               2.75f * s, cutout);
    }
    else if (sys == SYS_SNES)
    {
        /* SFC 经典“狗骨头”圆弧手柄：左侧十字键 + 右侧四键菱形排布。 */
        canvas.FillRoundedRect(x + 3.0f * s, y + 12.0f * s, 66.0f * s, 36.0f * s,
                               17.0f * s, color);
        canvas.FillRoundedRect(x + 15.0f * s, y + 21.0f * s, 5.5f * s, 18.0f * s,
                               2.0f * s, cutout);
        canvas.FillRoundedRect(x + 9.0f * s, y + 27.5f * s, 18.0f * s, 5.5f * s,
                               2.0f * s, cutout);
        canvas.FillRoundedRect(x + 49.0f * s, y + 19.0f * s, 6.5f * s, 6.5f * s,
                               3.2f * s, cutout);
        canvas.FillRoundedRect(x + 49.0f * s, y + 34.0f * s, 6.5f * s, 6.5f * s,
                               3.2f * s, cutout);
        canvas.FillRoundedRect(x + 42.0f * s, y + 26.5f * s, 6.5f * s, 6.5f * s,
                               3.2f * s, cutout);
        canvas.FillRoundedRect(x + 56.0f * s, y + 26.5f * s, 6.5f * s, 6.5f * s,
                               3.2f * s, cutout);
    }
    else if (sys == SYS_N64)
    {
        /* N64 标志性三叉戟手柄：顶部横梁 + 左/中/右三握柄 + 中央摇杆孔。 */
        canvas.FillRoundedRect(x + 5.0f * s, y + 7.0f * s, 62.0f * s, 21.0f * s,
                               10.0f * s, color);
        canvas.FillRoundedRect(x + 7.0f * s, y + 17.0f * s, 14.0f * s, 29.0f * s,
                               7.0f * s, color);
        canvas.FillRoundedRect(x + 29.0f * s, y + 19.0f * s, 14.0f * s, 32.0f * s,
                               7.0f * s, color);
        canvas.FillRoundedRect(x + 51.0f * s, y + 17.0f * s, 14.0f * s, 29.0f * s,
                               7.0f * s, color);
        canvas.FillRoundedRect(x + 12.2f * s, y + 12.0f * s, 3.6f * s, 11.0f * s,
                               1.5f * s, cutout);
        canvas.FillRoundedRect(x + 8.5f * s, y + 15.7f * s, 11.0f * s, 3.6f * s,
                               1.5f * s, cutout);
        canvas.FillRoundedRect(x + 31.5f * s, y + 23.0f * s, 9.0f * s, 9.0f * s,
                               4.5f * s, cutout);
        canvas.FillRoundedRect(x + 53.0f * s, y + 12.5f * s, 4.5f * s, 4.5f * s,
                               2.25f * s, cutout);
        canvas.FillRoundedRect(x + 59.0f * s, y + 12.5f * s, 4.5f * s, 4.5f * s,
                               2.25f * s, cutout);
        canvas.FillRoundedRect(x + 55.5f * s, y + 18.5f * s, 5.0f * s, 5.0f * s,
                               2.5f * s, cutout);
    }
    else if (sys == SYS_ARCADE || sys == SYS_FBA || sys == SYS_MAME)
    {
        /* 街机摇杆台造型：街机底座 + 摇杆杆身与圆头 + 右侧三颗街机大按键。 */
        canvas.FillRoundedRect(x + 4.0f * s, y + 24.0f * s, 64.0f * s, 26.0f * s,
                               7.0f * s, color);
        canvas.FillRoundedRect(x + 17.0f * s, y + 12.0f * s, 5.0f * s, 14.0f * s,
                               2.0f * s, color);
        canvas.FillRoundedRect(x + 13.0f * s, y + 4.0f * s, 13.0f * s, 13.0f * s,
                               6.5f * s, color);
        canvas.FillRoundedRect(x + 31.0f * s, y + 32.0f * s, 7.5f * s, 7.5f * s,
                               3.75f * s, cutout);
        canvas.FillRoundedRect(x + 42.0f * s, y + 29.0f * s, 7.5f * s, 7.5f * s,
                               3.75f * s, cutout);
        canvas.FillRoundedRect(x + 53.0f * s, y + 32.0f * s, 7.5f * s, 7.5f * s,
                               3.75f * s, cutout);
    }
    else if (sys == SYS_PSX || sys == SYS_SEGACD || sys == SYS_PCECD)
    {
        /* PS1 经典上掀盖灰白方主机造型：圆角机身 + 顶部光盘盖 + 中心轴孔。 */
        canvas.FillRoundedRect(x + 6.0f * s, y + 10.0f * s, 60.0f * s, 36.0f * s,
                               8.0f * s, color);
        canvas.FillRoundedRect(x + 21.0f * s, y + 13.0f * s, 30.0f * s, 30.0f * s,
                               15.0f * s, cutout);
        canvas.FillRoundedRect(x + 31.0f * s, y + 23.0f * s, 10.0f * s, 10.0f * s,
                               5.0f * s, color);
        canvas.FillRoundedRect(x + 11.0f * s, y + 33.0f * s, 6.0f * s, 6.0f * s,
                               3.0f * s, cutout);
    }
}

void DrawFavoriteIcon(D3D9Canvas& canvas, float x, float y, float r, D3DCOLOR color)
{
    canvas.FillRoundedRect(x-r, y-r*0.78f, r*1.1f, r*1.1f, r*0.55f, color);
    canvas.FillRoundedRect(x-r*0.1f, y-r*0.78f, r*1.1f, r*1.1f, r*0.55f, color);
    canvas.FillTriangle(x-r*0.9f, y+r*0.08f, x+r*0.9f, y+r*0.08f, x, y+r, color);
}

void DrawRecentIcon(D3D9Canvas& canvas, float x, float y, D3DCOLOR color, float scale)
{
    float s = (scale > 0.0f) ? scale : 1.0f;
    D3DCOLOR cutout = D3DCOLOR_XRGB(0xFF, 0xFF, 0xFF);
    /* 最近游玩：圆角时钟表盘 + 时分针。 */
    canvas.FillRoundedRect(x + 12.0f * s, y + 4.0f * s, 48.0f * s, 48.0f * s,
                           24.0f * s, color);
    canvas.FillRoundedRect(x + 19.0f * s, y + 11.0f * s, 34.0f * s, 34.0f * s,
                           17.0f * s, cutout);
    canvas.FillRoundedRect(x + 33.5f * s, y + 15.0f * s, 5.0f * s, 15.0f * s,
                           2.5f * s, color);
    canvas.FillRoundedRect(x + 33.5f * s, y + 26.0f * s, 14.0f * s, 5.0f * s,
                           2.5f * s, color);
}

template<class Canvas>
void DrawPixelAdventureCover(Canvas& canvas, SystemKey sys, bool jungle,
                             float x, float y, float w, float h)
{
    D3DCOLOR sky = jungle ? D3DCOLOR_XRGB(0x54, 0xB8, 0xD2) : D3DCOLOR_XRGB(0x62, 0xB7, 0xF5);
    D3DCOLOR far_hill = jungle ? D3DCOLOR_XRGB(0x30, 0x83, 0x67) : D3DCOLOR_XRGB(0x87, 0xD6, 0x7E);
    D3DCOLOR near_hill = jungle ? D3DCOLOR_XRGB(0x1D, 0x63, 0x46) : D3DCOLOR_XRGB(0x29, 0xA6, 0x59);
    D3DCOLOR brick = jungle ? D3DCOLOR_XRGB(0xE2, 0xA0, 0x43) : D3DCOLOR_XRGB(0xE9, 0x8A, 0x37);
    if (sys == SYS_SEGA || sys == SYS_SMS || sys == SYS_GG || sys == SYS_SG1000 || sys == SYS_SEGACD)
    {
        sky = D3DCOLOR_XRGB(0x42, 0x55, 0xA3);
        far_hill = D3DCOLOR_XRGB(0x50, 0x45, 0x82);
        near_hill = D3DCOLOR_XRGB(0x25, 0x35, 0x72);
        brick = D3DCOLOR_XRGB(0xD3, 0x6B, 0x3D);
    }
    else if (sys == SYS_GBA || sys == SYS_GB || sys == SYS_GBC)
    {
        sky = D3DCOLOR_XRGB(0x53, 0xAF, 0xB8);
        far_hill = D3DCOLOR_XRGB(0x68, 0x9D, 0x77);
        near_hill = D3DCOLOR_XRGB(0x36, 0x73, 0x5A);
        brick = D3DCOLOR_XRGB(0xCB, 0x9A, 0x56);
    }
    else if (sys == SYS_NGP)
    {
        /* NGP / NGPC 街机掌机青橙复古配色。 */
        sky = D3DCOLOR_XRGB(0x2F, 0x8F, 0x9D);
        far_hill = D3DCOLOR_XRGB(0x41, 0x67, 0x7A);
        near_hill = D3DCOLOR_XRGB(0x1E, 0x4A, 0x52);
        brick = D3DCOLOR_XRGB(0xE6, 0x7E, 0x45);
    }
    else if (sys == SYS_SNES)
    {
        /* SFC 黄昏紫金冒险配色：与 FC/MD/GBA 明显区分。 */
        sky = D3DCOLOR_XRGB(0x5D, 0x6E, 0xD1);
        far_hill = D3DCOLOR_XRGB(0x8C, 0x66, 0xAC);
        near_hill = D3DCOLOR_XRGB(0x38, 0x58, 0x8A);
        brick = D3DCOLOR_XRGB(0xE8, 0xB4, 0x4B);
    }
    else if (sys == SYS_N64)
    {
        /* N64 经典蓝绿金配色：呼应任天堂 64 立体时代视觉。 */
        sky = D3DCOLOR_XRGB(0x2B, 0x58, 0xB8);
        far_hill = D3DCOLOR_XRGB(0x47, 0x4B, 0x9C);
        near_hill = D3DCOLOR_XRGB(0x1E, 0x7A, 0x4C);
        brick = D3DCOLOR_XRGB(0xDE, 0x9E, 0x36);
    }
    else if (sys == SYS_ARCADE || sys == SYS_FBA || sys == SYS_MAME)
    {
        /* 街机厅霓虹夜空配色：深邃靛紫天空配霓虹红橙机台地面。 */
        sky = D3DCOLOR_XRGB(0x28, 0x20, 0x56);
        far_hill = D3DCOLOR_XRGB(0x4E, 0x3D, 0x94);
        near_hill = D3DCOLOR_XRGB(0x1D, 0x28, 0x61);
        brick = D3DCOLOR_XRGB(0xE8, 0x5B, 0x48);
    }
    else if (sys == SYS_PSX)
    {
        /* PS1 时代灰蓝科幻夜景配色：冷银青天空配深蓝山峰与青绿能量地面。 */
        sky = D3DCOLOR_XRGB(0x32, 0x42, 0x5E);
        far_hill = D3DCOLOR_XRGB(0x5B, 0x6E, 0x92);
        near_hill = D3DCOLOR_XRGB(0x26, 0x35, 0x50);
        brick = D3DCOLOR_XRGB(0x38, 0x9D, 0xBD);
    }

    canvas.FillRoundedRect(x, y, w, h, 12.0f, sky);
    canvas.FillRoundedRect(x + w * 0.68f, y + h * 0.12f, 34.0f, 34.0f, 17.0f,
                           jungle ? D3DCOLOR_XRGB(0xFF, 0xD5, 0x70) : D3DCOLOR_XRGB(0xFF, 0xE5, 0x83));

    canvas.FillRoundedRect(x + w * 0.12f, y + h * 0.23f, 45.0f, 13.0f, 6.0f,
                           D3DCOLOR_XRGB(0xEF, 0xFA, 0xFF));
    canvas.FillRoundedRect(x + w * 0.18f, y + h * 0.19f, 24.0f, 13.0f, 6.0f,
                           D3DCOLOR_XRGB(0xEF, 0xFA, 0xFF));
    canvas.FillRoundedRect(x + w * 0.57f, y + h * 0.33f, 47.0f, 11.0f, 5.0f,
                           D3DCOLOR_XRGB(0xEF, 0xFA, 0xFF));

    canvas.FillTriangle(x, y + h * 0.72f, x + w * 0.34f, y + h * 0.39f,
                        x + w * 0.68f, y + h * 0.72f, far_hill);
    canvas.FillTriangle(x + w * 0.36f, y + h * 0.73f, x + w * 0.72f, y + h * 0.43f,
                        x + w, y + h * 0.73f, far_hill);
    canvas.FillTriangle(x, y + h * 0.81f, x + w * 0.27f, y + h * 0.61f,
                        x + w * 0.58f, y + h * 0.81f, near_hill);
    canvas.FillTriangle(x + w * 0.42f, y + h * 0.82f, x + w * 0.76f, y + h * 0.58f,
                        x + w, y + h * 0.82f, near_hill);

    if (jungle)
    {
        canvas.FillRoundedRect(x + 12.0f, y + h * 0.49f, 18.0f, h * 0.32f, 8.0f,
                               D3DCOLOR_XRGB(0x75, 0x4A, 0x2D));
        canvas.FillRoundedRect(x + 4.0f, y + h * 0.45f, 48.0f, 21.0f, 10.0f,
                               D3DCOLOR_XRGB(0x19, 0x77, 0x52));
        canvas.FillRoundedRect(x + w - 42.0f, y + h * 0.52f, 18.0f, h * 0.29f, 8.0f,
                               D3DCOLOR_XRGB(0x75, 0x4A, 0x2D));
        canvas.FillRoundedRect(x + w - 55.0f, y + h * 0.47f, 51.0f, 22.0f, 10.0f,
                               D3DCOLOR_XRGB(0x19, 0x77, 0x52));
    }
    else if (sys == SYS_NES)
    {
        float platform_y = y + h * 0.76f;
        canvas.FillRoundedRect(x, platform_y, w, h * 0.24f, 0.0f, brick);
        D3DCOLOR mortar = D3DCOLOR_XRGB(0x98, 0x4D, 0x25);
        canvas.FillRoundedRect(x, platform_y + h * 0.115f, w, 2.0f, 0.0f, mortar);
        for (int brick_index = 1; brick_index < 4; ++brick_index)
        {
            float seam_x = x + brick_index * (w / 4.0f);
            canvas.FillRoundedRect(seam_x, platform_y, 2.0f, h * 0.115f, 0.0f, mortar);
            float stagger_x = x + (brick_index - 0.5f) * (w / 4.0f);
            canvas.FillRoundedRect(stagger_x, platform_y + h * 0.12f,
                                   2.0f, h * 0.12f, 0.0f, mortar);
        }
    }
    else
    {
        canvas.FillRoundedRect(x, y + h * 0.82f, w, h * 0.18f, 0.0f, brick);
        /* 掌机和世嘉占位图用遗迹与光束构成冒险场景。 */
        canvas.FillTriangle(x + w * 0.24f, y + h * 0.80f,
                            x + w * 0.31f, y + h * 0.48f,
                            x + w * 0.39f, y + h * 0.80f,
                            D3DCOLOR_XRGB(0xD9, 0xC5, 0x9A));
        canvas.FillTriangle(x + w * 0.61f, y + h * 0.80f,
                            x + w * 0.69f, y + h * 0.52f,
                            x + w * 0.77f, y + h * 0.80f,
                            D3DCOLOR_XRGB(0xD9, 0xC5, 0x9A));
    }

    float hero_x = x + w * (jungle ? 0.46f : 0.39f);
    float hero_y = y + h * 0.49f;
    D3DCOLOR shirt = jungle ? D3DCOLOR_XRGB(0xE7, 0x73, 0x34) : D3DCOLOR_XRGB(0xD9, 0x49, 0x39);
    D3DCOLOR pants = jungle ? D3DCOLOR_XRGB(0x69, 0x4B, 0x33) : D3DCOLOR_XRGB(0x24, 0x57, 0xB4);
    if (sys == SYS_GBA || sys == SYS_GB || sys == SYS_GBC)
    {
        shirt = D3DCOLOR_XRGB(0x79, 0x53, 0xA3);
        pants = D3DCOLOR_XRGB(0x48, 0x48, 0x66);
    }
    else if (sys == SYS_NGP)
    {
        shirt = D3DCOLOR_XRGB(0xE0, 0x53, 0x3C);
        pants = D3DCOLOR_XRGB(0x26, 0x44, 0x54);
    }
    else if (sys == SYS_SNES)
    {
        shirt = D3DCOLOR_XRGB(0xD8, 0xA6, 0x2E);
        pants = D3DCOLOR_XRGB(0x2D, 0x4E, 0x8F);
    }
    else if (sys == SYS_N64)
    {
        shirt = D3DCOLOR_XRGB(0x25, 0x8E, 0x55);
        pants = D3DCOLOR_XRGB(0x23, 0x45, 0x8E);
    }

    canvas.FillRoundedRect(hero_x + 8.0f, hero_y + 14.0f, 24.0f, 26.0f, 5.0f, shirt);
    canvas.FillRoundedRect(hero_x + 9.0f, hero_y + 2.0f, 24.0f, 17.0f, 8.0f,
                           D3DCOLOR_XRGB(0xF2, 0xC2, 0x8A));
    canvas.FillRoundedRect(hero_x + 8.0f, hero_y, 25.0f, 8.0f, 3.0f,
                           jungle ? D3DCOLOR_XRGB(0xE9, 0xD2, 0xA8) : D3DCOLOR_XRGB(0xE0, 0x45, 0x39));
    canvas.FillRoundedRect(hero_x + 9.0f, hero_y + 30.0f, 10.0f, 16.0f, 3.0f, pants);
    canvas.FillRoundedRect(hero_x + 23.0f, hero_y + 30.0f, 10.0f, 16.0f, 3.0f, pants);
    canvas.FillRoundedRect(hero_x + 5.0f, hero_y + 20.0f, 8.0f, 18.0f, 4.0f,
                           D3DCOLOR_XRGB(0xF2, 0xC2, 0x8A));
    canvas.FillRoundedRect(hero_x + 29.0f, hero_y + 19.0f, 10.0f, 8.0f, 4.0f,
                           D3DCOLOR_XRGB(0xF2, 0xC2, 0x8A));

    if (jungle)
    {
        for (int flower = 0; flower < 4; ++flower)
        {
            float flower_x = x + 18.0f + flower * (w / 4.2f);
            canvas.FillRoundedRect(flower_x, y + h * 0.84f, 8.0f, 8.0f, 4.0f,
                                   (flower % 2 == 0) ? D3DCOLOR_XRGB(0xF8, 0xD5, 0x57)
                                                     : D3DCOLOR_XRGB(0xED, 0x7D, 0x91));
        }
    }
}

// Rasterize the existing artwork once. A 128-square linear texture costs 64 KiB
// and keeps the pixel style when scaled up. Use the same dimensions for focus.
struct CoverRaster
{
    enum { Size = 128 };
    D3DLOCKED_RECT pixels;

    D3DCOLOR* Row(int y) {
        return (D3DCOLOR*)((unsigned char*)pixels.pBits + y * pixels.Pitch);
    }

    static int Limit(float v) {
        return v <= 0 ? 0 : v >= Size ? Size : (int)(v + 0.5f);
    }

    void FillRoundedRect(float x, float y, float w, float h, float radius, D3DCOLOR color)
    {
        const float k = Size / 216.0f;
        const float cx = (x + w * .5f) * k, cy = (y + h * .5f) * k;
        const float r = radius * k, dx = w * k * .5f - r, dy = h * k * .5f - r;
        const int right = Limit((x+w)*k), bottom = Limit((y+h)*k);
        for (int j = Limit(y*k); j < bottom; ++j) {
            D3DCOLOR* row = Row(j);
            const float b = fabsf(j + .5f - cy) - dy;
            for (int i = Limit(x*k); i < right; ++i) {
                const float a = fabsf(i + .5f - cx) - dx;
                if (a <= 0 || b <= 0 || a*a + b*b <= r*r) row[i] = color;
            }
        }
    }

    // All the mountains and pillars have a horizontal base.
    void FillTriangle(float left, float base, float topX, float topY,
                      float right, float, D3DCOLOR color)
    {
        const float k = Size / 216.0f;
        const int bottom = Limit(base*k);
        for (int j = Limit(topY*k); j < bottom; ++j) {
            const float t = (j + .5f - topY*k) / (base - topY);
            const int start = Limit(topX*k + (left-topX)*t);
            const int end = Limit(topX*k + (right-topX)*t);
            D3DCOLOR* row = Row(j);
            for (int i = start; i < end; ++i) row[i] = color;
        }
    }
};

IDirect3DTexture9* CreatePlaceholder(IDirect3DDevice9* device, SystemKey sys, bool jungle)
{
    IDirect3DTexture9* tex = NULL;
    if (!device) return NULL;
    HRESULT hr = device->CreateTexture(CoverRaster::Size, CoverRaster::Size, 1, 0,
#ifdef _XBOX
        D3DFMT_LIN_A8R8G8B8, D3DPOOL_DEFAULT,
#else
        D3DFMT_A8R8G8B8, D3DPOOL_MANAGED,
#endif
        &tex, NULL);
    if (FAILED(hr) || !tex) return NULL;
    CoverRaster raster;
    if (FAILED(tex->LockRect(0, &raster.pixels, NULL, 0))) {
        tex->Release();
        return NULL;
    }
    const bool valid = raster.pixels.pBits && raster.pixels.Pitch >= CoverRaster::Size * 4;
    if (valid) {
        memset(raster.pixels.pBits, 0, raster.pixels.Pitch * CoverRaster::Size);
        DrawPixelAdventureCover(raster, sys, jungle, 0, 0, 216, 216);
    }
    tex->UnlockRect(0);
    if (!valid) { tex->Release(); return NULL; }
    return tex;
}

float Clamp01(float v)
{
    if (v < 0.0f) return 0.0f;
    if (v > 1.0f) return 1.0f;
    return v;
}

/*
 * 从外部 PNG 资源加载 UI 图标纹理（Xbox 引导键、底部 A/Y/B 按钮等）。
 * 使用完整 mipmap 链（失败时回退单层），配合三线性过滤确保缩小绘制依然圆润丝滑。
 */
IDirect3DTexture9* LoadUiIconTexture(IDirect3DDevice9* device, const std::string& asset_dir,
                                     const char* rel_path)
{
    if (device == NULL || rel_path == NULL || rel_path[0] == '\0')
        return NULL;

    std::string path = asset_dir + rel_path;
    FILE* fp = fopen(path.c_str(), "rb");
    if (fp == NULL)
    {
        LJLog(LOG_LEVEL_WARN, "ui icon missing", "%s", path.c_str());
        return NULL;
    }

    fseek(fp, 0, SEEK_END);
    long file_size = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (file_size <= 0)
    {
        fclose(fp);
        return NULL;
    }

    std::vector<unsigned char> data((size_t)file_size);
    size_t read_len = fread(&data[0], 1, (size_t)file_size, fp);
    fclose(fp);
    if ((long)read_len != file_size)
        return NULL;

    IDirect3DTexture9* tex = NULL;
    HRESULT hr = D3DXCreateTextureFromFileInMemoryEx(
        device, &data[0], (UINT)read_len,
        D3DX_DEFAULT, D3DX_DEFAULT, 0, 0,
        D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT,
        D3DX_FILTER_TRIANGLE | D3DX_FILTER_DITHER,
        D3DX_FILTER_BOX,
        0, NULL, NULL, &tex);

    if (FAILED(hr) || tex == NULL)
    {
        tex = NULL;
        hr = D3DXCreateTextureFromFileInMemoryEx(
            device, &data[0], (UINT)read_len,
            D3DX_DEFAULT, D3DX_DEFAULT, 1, 0,
            D3DFMT_UNKNOWN, D3DPOOL_DEFAULT,
            D3DX_FILTER_TRIANGLE,
            D3DX_FILTER_TRIANGLE,
            0, NULL, NULL, &tex);
    }

    if (FAILED(hr) || tex == NULL)
    {
        LJLog(LOG_LEVEL_WARN, "ui icon load failed", "%s (hr=0x%08X)",
              path.c_str(), (unsigned int)hr);
        return NULL;
    }
    return tex;
}

/*
 * 搜索浮层 26 键 QWERTY 软键盘 + 顶部 1-0 数字行 + 大小写/退格/清空/范围功能键布局定义。
 * 索引分布（共 40 键）：
 *   Row 0 (0..9):   1 2 3 4 5 6 7 8 9 0
 *   Row 1 (10..19): q w e r t y u i o p
 *   Row 2 (20..28): a s d f g h j k l  （居中错位）
 *   Row 3 (29..37): [切大写] z x c v b n m [退格]
 *   Row 4 (38..39): [清空] [范围：...]
 */
static const int kSearchKbKeyCount = 40;
static const int kSearchKbDefaultIdx = 10; /* 默认焦点停在字母区左上角 q */
static const int kSearchKbCaseIdx = 29;
static const int kSearchKbDelIdx = 37;
static const int kSearchKbClearIdx = 38;
static const int kSearchKbScopeIdx = 39;
static const int kSearchKbRowCount = 5;
static const int kSearchKbRowStart[kSearchKbRowCount + 1] = { 0, 10, 20, 29, 38, 40 };
static const float kSearchKbX0 = 40.0f;
static const float kSearchKbW = 604.0f;

struct SearchKeyRect
{
    int   row;
    char  ch; /* 字母统一存小写，渲染和输入按 search_uppercase_ 决定大小写；功能键为 '\0' */
    float x;
    float y;
    float w;
    float h;
};

SearchKeyRect GetSearchKeyRect(int idx)
{
    static const char kRow0Chars[11] = "1234567890";
    static const char kRow1Chars[11] = "qwertyuiop";
    static const char kRow2Chars[10] = "asdfghjkl";
    static const char kRow3Chars[8]  = "zxcvbnm";
    static const float kKeyW = 55.0f;
    static const float kKeyGapX = 6.0f;
    static const float kSideKeyW = 85.5f;
    static const float kRowY[kSearchKbRowCount] = { 160.0f, 254.0f, 356.0f, 458.0f, 566.0f };
    static const float kRowH[kSearchKbRowCount] = { 76.0f, 84.0f, 84.0f, 84.0f, 74.0f };

    SearchKeyRect r;
    r.row = 0;
    r.ch = '\0';
    r.x = kSearchKbX0;
    r.y = kRowY[0];
    r.w = kKeyW;
    r.h = kRowH[0];

    if (idx < 0) idx = 0;
    if (idx >= kSearchKbKeyCount) idx = kSearchKbKeyCount - 1;

    int row = 0;
    while (row + 1 < kSearchKbRowCount && idx >= kSearchKbRowStart[row + 1])
        ++row;
    r.row = row;
    r.y = kRowY[row];
    r.h = kRowH[row];

    int col = idx - kSearchKbRowStart[row];
    int count = kSearchKbRowStart[row + 1] - kSearchKbRowStart[row];
    if (row <= 2)
    {
        float row_w = count * kKeyW + (count - 1) * kKeyGapX;
        float offset_x = (kSearchKbW - row_w) * 0.5f;
        r.x = kSearchKbX0 + offset_x + col * (kKeyW + kKeyGapX);
        r.w = kKeyW;
        if (row == 0) r.ch = kRow0Chars[col];
        else if (row == 1) r.ch = kRow1Chars[col];
        else r.ch = kRow2Chars[col];
    }
    else if (row == 3)
    {
        if (idx == kSearchKbCaseIdx)
        {
            r.x = kSearchKbX0;
            r.w = kSideKeyW;
            r.ch = '\0';
        }
        else if (idx == kSearchKbDelIdx)
        {
            r.x = kSearchKbX0 + kSearchKbW - kSideKeyW;
            r.w = kSideKeyW;
            r.ch = '\0';
        }
        else
        {
            int lcol = idx - (kSearchKbCaseIdx + 1);
            r.x = kSearchKbX0 + kSideKeyW + kKeyGapX + lcol * (kKeyW + kKeyGapX);
            r.w = kKeyW;
            r.ch = kRow3Chars[lcol];
        }
    }
    else
    {
        static const float kActW = 298.0f;
        static const float kActGap = 8.0f;
        r.x = kSearchKbX0 + col * (kActW + kActGap);
        r.w = kActW;
        r.ch = '\0';
    }
    return r;
}

int MoveSearchKbVertical(int idx, int row_delta)
{
    SearchKeyRect cur = GetSearchKeyRect(idx);
    int target_row = cur.row + row_delta;
    if (target_row < 0 || target_row >= kSearchKbRowCount)
        return idx;

    float cur_cx = cur.x + cur.w * 0.5f;
    int begin = kSearchKbRowStart[target_row];
    int end = kSearchKbRowStart[target_row + 1];
    int best = begin;
    float best_dist = 1e9f;
    for (int i = begin; i < end; ++i)
    {
        SearchKeyRect cand = GetSearchKeyRect(i);
        float cand_cx = cand.x + cand.w * 0.5f;
        float d = (cand_cx >= cur_cx) ? (cand_cx - cur_cx) : (cur_cx - cand_cx);
        if (d + 0.1f < best_dist)
        {
            best_dist = d;
            best = i;
        }
    }
    return best;
}

std::string FormatFileTimeLocal(const std::string& path, uint64_t& stamp)
{
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(path.c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return "";
    FindClose(h);
    stamp = ((uint64_t)fd.ftLastWriteTime.dwHighDateTime << 32) | fd.ftLastWriteTime.dwLowDateTime;
    FILETIME local_ft;
    SYSTEMTIME st;
    if (!FileTimeToLocalFileTime(&fd.ftLastWriteTime, &local_ft))
        return "";
    if (!FileTimeToSystemTime(&local_ft, &st))
        return "";
    if (st.wYear < 1980 || st.wYear > 2100)
        return "";
    char buf[32];
    _snprintf(buf, sizeof(buf) - 1, "%02u-%02u %02u:%02u",
              (unsigned)st.wMonth, (unsigned)st.wDay,
              (unsigned)st.wHour, (unsigned)st.wMinute);
    buf[sizeof(buf) - 1] = '\0';
    return std::string(buf);
}

} /* namespace */

PosterWall::PosterWall()
    : category_(0), page_(0), focus_(0), page_count_(1), language_(0),
      aspect_ratio_(0), scanlines_enabled_(0), shader_idx_(0),
      sidebar_sel_(0), sidebar_first_(0), settings_open_(false), settings_sel_(0),
      guide_open_(false), guide_loaded_lang_(-1),
      save_panel_(false), save_sel_(0), prev_left_(false), prev_right_(false),
      in_sidebar_(false), exit_(false), confirm_exit_(false),
      diagnostics_(false), input_log_(false), shape_probe_(false),
      ui_sound_enabled_(1), hide_empty_platforms_(1), search_open_(false), search_scope_(-1),
      search_uppercase_(false),
      search_in_results_(false), search_kb_idx_(kSearchKbDefaultIdx), search_res_idx_(0),
      headless_audio_(false), async_covers_(true), dirty_(true), rapid_pages_(false),
      last_page_tick_(0), last_cover_page_(-1), last_cover_category_(-1), prefetch_direction_(1),
      focus_scale_(1.05f), toast_timer_(0.0f),
      guide_tex_(NULL), guide_tex_attempted_(false),
      fav_tex_(NULL), fav_tex_attempted_(false),
      recent_tex_(NULL), recent_tex_attempted_(false),
      fav_badge_tex_(NULL), fav_badge_tex_attempted_(false),
      prev_accept_(false), prev_back_(false), prev_save_(false), prev_favorite_(false),
      prev_lb_(false), prev_rb_(false), prev_lt_(false), prev_rt_(false), prev_search_(false),
      prev_settings_(false),
      prev_lang_(false), prev_quit_(false),
      prev_refresh_(false), prev_up_(false), prev_down_(false)
{
#ifndef _XBOX
    memset(prev_search_keys_, 0, sizeof(prev_search_keys_));
#endif
    for (int i = 0; i < 4; ++i)
    {
        btn_tex_[i] = NULL;
        btn_tex_attempted_[i] = false;
    }
    for (int i = 0; i < 10; ++i)
    {
        save_thumbs_[i].texture = NULL;
        save_thumbs_[i].width = 0;
        save_thumbs_[i].height = 0;
        save_thumb_ok_[i] = false;
        save_slot_exists_[i] = false;
        save_slot_time_[i].clear();
    }
    for (int i = 0; i < SYS_COUNT; ++i)
    {
        platform_tex_[i] = NULL;
        platform_tex_attempted_[i] = false;
    }
    memset(placeholder_, 0, sizeof(placeholder_));
    memset(placeholder_attempted_, 0, sizeof(placeholder_attempted_));
}

void PosterWall::Init(IDirect3DDevice9* device, int category, int page,
                      int language, const LaunchContext* resume)
{
    category_ = 0;
    page_ = 0;
    focus_ = 0;
    page_count_ = 1;
    language_ = 0;
    aspect_ratio_ = 0;
    scanlines_enabled_ = 0;
    shader_id_.clear();
    shader_idx_ = 0;
    shaders_.clear();
    ui_sound_enabled_ = 1;
    hide_empty_platforms_ = 1;
    details_first_ = prev_details_ = false;
    detail_ = DetailState();
    visible_categories_.clear();
    filter_row_ = -1;
    search_open_ = false;
    search_scope_ = -1;
    search_uppercase_ = false;
    search_in_results_ = false;
    search_kb_idx_ = kSearchKbDefaultIdx;
    search_res_idx_ = 0;
    search_query_.clear();
    search_results_.clear();
    prev_lt_ = false;
    prev_rt_ = false;
    prev_search_ = false;
    prev_settings_ = false;
#ifndef _XBOX
    memset(prev_search_keys_, 0, sizeof(prev_search_keys_));
#endif
    sidebar_sel_ = 0;
    sidebar_first_ = 0;
    settings_open_ = false;
    settings_sel_ = 0;
    guide_open_ = false;
    guide_loaded_lang_ = -1;
    save_panel_ = false;
    save_sel_ = 0;
    prev_left_ = false;
    prev_right_ = false;
    in_sidebar_ = false;
    exit_ = false;
    confirm_exit_ = false;
    focus_scale_ = 1.05f;
    toast_timer_ = 0.0f;
    toast_.clear();
    recent_games_.clear();
    returning_ = false;
    prev_refresh_ = false;
    prev_up_ = false;
    prev_down_ = false;
    for (int i = 0; i < 4; ++i)
    {
        btn_tex_[i] = NULL;
        btn_tex_attempted_[i] = false;
    }
    for (int i = 0; i < 10; ++i)
    {
        save_thumbs_[i].texture = NULL;
        save_thumbs_[i].width = 0;
        save_thumbs_[i].height = 0;
        save_thumb_ok_[i] = false;
        save_slot_exists_[i] = false;
        save_slot_time_[i].clear();
    }
    for (int i = 0; i < SYS_COUNT; ++i)
    {
        platform_tex_[i] = NULL;
        platform_tex_attempted_[i] = false;
    }
    memset(placeholder_, 0, sizeof(placeholder_));
    memset(placeholder_attempted_, 0, sizeof(placeholder_attempted_));
    fav_tex_ = NULL;
    fav_tex_attempted_ = false;
    recent_tex_ = NULL;
    recent_tex_attempted_ = false;
    fav_badge_tex_ = NULL;
    fav_badge_tex_attempted_ = false;

    app_dir_ = ExeDirectory();
    last_cover_category_ = -1;
    cover_cache_.Init(device, 64);
    cover_cache_.EnableAsync(async_covers_ && device != NULL);

    asset_dir_ = ResolveAssetDirectory(app_dir_);
    state_scans_ = state_probes_ = 0;
    ResetStateIndex();
    LoadConfig();
    LoadShaderPresets();
    SyncShaderIndex();
    LoadFavorites();
    ui_audio_.Init(asset_dir_, ui_sound_enabled_ != 0, headless_audio_ || (device == NULL));
    OfflineIndex::Instance().Load(asset_dir_ + "assets\\db\\games_index.dat");
    for (int i = 0; i < SYS_COUNT; ++i)
        scanned_[i] = false;
    if (language >= 0)
        language_ = language == 0 ? 0 : 1;
    category_ = category >= 0 && category < kCategoryCount ? category : 0;
    RebuildVisibleCategories();
    if (resume && resume->magic == LJ_LAUNCH_MAGIC)
        ApplyReturnContext(*resume);
    else
        ReloadCategory(page);
}

void PosterWall::Shutdown()
{
    ui_audio_.Shutdown();
    cover_cache_.Shutdown();
    for (int i = 0; i <= SYS_COUNT; ++i) {
        if (placeholder_[i]) placeholder_[i]->Release();
        placeholder_[i] = NULL;
    }
    if (guide_tex_ != NULL)
    {
        guide_tex_->Release();
        guide_tex_ = NULL;
    }
    guide_tex_attempted_ = false;
    for (int i = 0; i < 4; ++i)
    {
        if (btn_tex_[i] != NULL)
        {
            btn_tex_[i]->Release();
            btn_tex_[i] = NULL;
        }
        btn_tex_attempted_[i] = false;
    }
    for (int i = 0; i < SYS_COUNT; ++i)
    {
        if (platform_tex_[i] != NULL)
        {
            platform_tex_[i]->Release();
            platform_tex_[i] = NULL;
        }
        platform_tex_attempted_[i] = false;
    }
    if (fav_tex_ != NULL)
    {
        fav_tex_->Release();
        fav_tex_ = NULL;
    }
    fav_tex_attempted_ = false;
    if (recent_tex_ != NULL)
    {
        recent_tex_->Release();
        recent_tex_ = NULL;
    }
    recent_tex_attempted_ = false;
    if (fav_badge_tex_ != NULL)
    {
        fav_badge_tex_->Release();
        fav_badge_tex_ = NULL;
    }
    fav_badge_tex_attempted_ = false;
    for (int i = 0; i < 10; ++i)
    {
        if (save_thumbs_[i].texture != NULL)
        {
            save_thumbs_[i].texture->Release();
            save_thumbs_[i].texture = NULL;
        }
        save_thumb_ok_[i] = false;
    }
}

void PosterWall::SetLanguage(int language)
{
    language_ = (language == 0) ? 0 : 1;
    BuildPage();
}

void PosterWall::SetCategory(int category)
{
    if (category < 0) category = 0;
    if (category >= kCategoryCount) category = kCategoryCount - 1;
    category_ = category;
    ReloadCategory();
}

void PosterWall::SetPage(int page)
{
    if (page < 0) page = 0;
    if (page >= page_count_) page = page_count_ - 1;
    if (page < 0) page = 0;
    page_ = page;
    focus_ = 0;
    BuildPage();
}

void PosterWall::OpenSettings(bool open_guide)
{
    Invalidate();
    settings_open_ = true;
    settings_sel_ = open_guide ? 5 : 0;
    guide_open_ = open_guide;
}

void PosterWall::ApplyReturnContext(const LaunchContext& ctx)
{
    if (ctx.magic != LJ_LAUNCH_MAGIC)
        return;

    ResetStateIndex();
    bool cfg_changed = false;
    int ret_aspect = NormalizeAspectRatioMode((int)ctx.aspect_ratio);
    int ret_scan = (ctx.scanlines_enabled == 1) ? 1 : 0;
    if (ret_aspect != aspect_ratio_) { aspect_ratio_ = ret_aspect; cfg_changed = true; }
    if (ctx.shader_id[0] != '\0')
    {
        char sid[sizeof(ctx.shader_id) + 1];
        memcpy(sid, ctx.shader_id, sizeof(ctx.shader_id));
        sid[sizeof(ctx.shader_id)] = '\0';
        std::string ret_shader(sid);
        if (ret_shader != shader_id_)
        {
            shader_id_ = ret_shader;
            SyncShaderIndex();
            cfg_changed = true;
        }
        int new_scan = (shader_id_ == "04-scanlines") ? 1 : 0;
        if (new_scan != scanlines_enabled_) { scanlines_enabled_ = new_scan; cfg_changed = true; }
    }
    else if (ret_scan != scanlines_enabled_)
    {
        scanlines_enabled_ = ret_scan;
        shader_id_ = (scanlines_enabled_ == 1) ? "04-scanlines" : "01-sharp-bilinear";
        SyncShaderIndex();
        cfg_changed = true;
    }
    if (cfg_changed)
        SaveConfig();

    int cat = ctx.last_category_idx;
    if (cat < 0) cat = 0;
    if (cat >= kCategoryCount) cat = kCategoryCount - 1;
    category_ = cat;
    returning_ = true;
    ReloadCategory(ctx.last_game_page, ctx.last_game_slot,
                   ctx.rom_path[sizeof(ctx.rom_path)-1] == 0 ? ctx.rom_path : NULL);
    if (!ctx.rom_path[sizeof(ctx.rom_path)-1]) RestoreZip(ctx.rom_path);

    in_sidebar_ = false;
    focus_scale_ = 1.05f;
    detail_.open = false;
    if (ctx.detail_return && ctx.detail_return <= 4 && FocusedCard().has_rom &&
        !ctx.rom_path[sizeof(ctx.rom_path)-1] &&
        PlayStats::Key("", ctx.rom_path) == PlayStats::Key("", FocusedCard().full_path))
        OpenDetails(ctx.detail_return - 1);
    ReturnSummary(ctx);
}

int PosterWall::MeasureTitleVisualWidth(const char* text)
{
    return TextVisualWidth(text);
}

std::string PosterWall::TruncateTitleByWidth(const std::string& text, int max_units)
{
    return TextTruncateByWidth(text, max_units);
}

const SystemPlatformSpec& PosterWall::Platform() const
{
    return PlatformAt(category_);
}

const SystemPlatformSpec& PosterWall::PlatformAt(int category) const
{
    if (category < 0 || category >= kPlatformCount)
        return kPlatforms[0];
    return kPlatforms[category];
}

const SystemPlatformSpec& PosterWall::PlatformForSys(SystemKey sys) const
{
    for (int i = 0; i < kPlatformCount; ++i)
    {
        if (kPlatforms[i].sys == sys)
            return kPlatforms[i];
    }
    return kPlatforms[0];
}

int PosterWall::CategoryForSys(SystemKey sys) const
{
    for (int i = 0; i < kPlatformCount; ++i)
    {
        if (kPlatforms[i].sys == sys)
            return i;
    }
    return 0;
}

bool PosterWall::IsRecentCategory() const
{
    return category_ == kCatRecent;
}

void PosterWall::RecordRecent(SystemKey sys, const std::string& full_path)
{
    if (full_path.empty())
        return;

    RecentRomEntry entry;
    entry.sys_dir = PlatformForSys(sys).sys_dir;
    entry.full_path = full_path;

    for (size_t i = 0; i < recent_games_.size(); ++i)
    {
        if (EqualsIgnoreCase(recent_games_[i].full_path, full_path))
        {
            recent_games_.erase(recent_games_.begin() + (int)i);
            break;
        }
    }
    recent_games_.insert(recent_games_.begin(), entry);
    if ((int)recent_games_.size() > kMaxRecentGames)
        recent_games_.resize((size_t)kMaxRecentGames);
}

void PosterWall::BuildRecentRoms(std::vector<RomEntry>* out_roms,
                                 std::vector<SystemKey>* out_systems)
{
    out_roms->clear();
    out_systems->clear();
    if (recent_games_.empty())
        return;

    for (size_t r = 0; r < recent_games_.size(); ++r)
    {
        SystemKey sys = SYS_NES;
        if (!SystemFromDirName(recent_games_[r].sys_dir, &sys))
            continue;

        const std::vector<RomEntry>& list = Library(sys);
        const std::string want_name = FileNamePart(recent_games_[r].full_path);
        const RomEntry* matched = NULL;
        for (size_t j = 0; j < list.size(); ++j)
        {
            if (EqualsIgnoreCase(list[j].full_path, recent_games_[r].full_path))
            {
                matched = &list[j];
                break;
            }
        }
        if (matched == NULL && !want_name.empty())
        {
            for (size_t j = 0; j < list.size(); ++j)
            {
                if (EqualsIgnoreCase(FileNamePart(list[j].full_path), want_name))
                {
                    matched = &list[j];
                    break;
                }
            }
        }
        if (matched != NULL)
        {
            out_roms->push_back(*matched);
            out_systems->push_back(sys);
        }
    }
}

const DisplayCard& PosterWall::FocusedCard() const
{
    static DisplayCard empty_card;
    if (cards_.empty())
        return empty_card;
    return cards_[focus_];
}

const char* PosterWall::T(const char* zh, const char* en) const
{
    return (language_ == 0) ? zh : en;
}

const char* PosterWall::CoreKeyForCategory(int category) const
{
    return PlatformAt(category).core_key;
}

void PosterWall::ResetStateIndex()
{
    state_index_.clear();
    std::vector<std::string>& dirs = state_dirs_;
    dirs = CoreIdentity::GetCandidateDataDirs(app_dir_);
    if (!asset_dir_.empty())
    {
        std::string asset_data = asset_dir_;
        while (!asset_data.empty() &&
               (asset_data[asset_data.size() - 1] == '\\' ||
                asset_data[asset_data.size() - 1] == '/'))
            asset_data.erase(asset_data.size() - 1);
        asset_data += "\\data";
        bool dup = false;
        for (size_t i = 0; i < dirs.size(); ++i)
        {
            if (EqualsIgnoreCase(dirs[i], asset_data)) { dup = true; break; }
        }
        if (!dup)
            dirs.push_back(asset_data);
    }

}

// Fold ASCII only. Preserve the byte representation used by the ROM scanner.
static std::string StateKey(std::string name)
{
    for (size_t i = 0; i < name.size(); ++i)
        if (name[i] >= 'A' && name[i] <= 'Z') name[i] += 'a' - 'A';
    return name;
}

std::string PosterWall::ResolveStateBase(const DisplayCard& card, bool direct) const
{
    const std::string rel = std::string("\\states\\") +
        CoreIdentity::SaveKey(PlatformForSys(card.sys).core_key, card.full_path) + "\\";
    const std::string name = card.short_name + ".state";
    const std::string key = StateKey(name);
    for (size_t d = 0; d < state_dirs_.size(); ++d)
    {
        const std::string dir = state_dirs_[d] + rel;
        const std::string base = dir + name;
        if (!direct)
        {
            std::map<std::string, StateDirectory>::iterator it = state_index_.find(dir);
            if (it == state_index_.end())
            {
                ++state_scans_;
                StateDirectory& entry = state_index_[dir];
                WIN32_FIND_DATAA fd;
                HANDLE handle = FindFirstFileA((dir + "*").c_str(), &fd);
                if (handle == INVALID_HANDLE_VALUE) {
                    const DWORD error = GetLastError();
                    entry.complete = error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND ||
                                     error == ERROR_NO_MORE_FILES ||
                                     error == ERROR_INVALID_DRIVE || error == ERROR_NOT_READY ||
                                     error == ERROR_DEV_NOT_EXIST || error == ERROR_BAD_NETPATH ||
                                     error == ERROR_BAD_PATHNAME || error == ERROR_INVALID_NAME ||
                                     error == ERROR_DEVICE_NOT_CONNECTED ||
                                     error == ERROR_UNRECOGNIZED_VOLUME ||
                                     error == ERROR_NOT_SUPPORTED;
                } else {
                    do {
                        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
                        std::string file = StateKey(fd.cFileName);
                        const size_t dot = file.rfind('.');
                        if (dot == std::string::npos) continue;
                        const std::string suffix = file.substr(dot);
                        if (suffix == ".state" || (suffix.size() == 7 && suffix.compare(0, 6, ".state") == 0 && suffix[6] >= '1' && suffix[6] <= '9'))
                            entry.names.insert(file.substr(0, dot + 6));
                    } while (FindNextFileA(handle, &fd));
                    entry.complete = GetLastError() == ERROR_NO_MORE_FILES;
                    FindClose(handle);
                }
                it = state_index_.find(dir);
            }
            if (it->second.names.count(key)) return base;
            if (it->second.complete) continue;
        }
        // Opening the panel and incomplete filesystem enumeration use real slots.
        for (int s = 0; s < 10; ++s)
        {
            char suffix[4] = "";
            if (s > 0) sprintf(suffix, "%d", s);
            ++state_probes_;
            FILE* fp = fopen((base + suffix).c_str(), "rb");
            if (fp != NULL) { fclose(fp); return base; }
        }
    }

    return std::string();
}

bool PosterWall::CardHasAnySave(const DisplayCard& card) const
{
    if (!card.has_rom || card.short_name.empty())
        return false;
    return !ResolveStateBase(card).empty();
}

// ROMs in a platform directory retain their identity when the drive changes.
static std::string FavoriteKey(const std::string& path)
{
    std::string name = FileNamePart(path);
    for (size_t i = 0; i < name.size(); ++i)
    {
        // Keep multibyte filenames intact on the Xbox filesystem.
        if ((unsigned char)name[i] >= 128) break;
        name[i] = (char)tolower((unsigned char)name[i]);
    }
    return name;
}

void PosterWall::LoadFavorites()
{
    for (int i = 0; i < SYS_COUNT; ++i)
        favorites_[i].clear();
    favorites_path_.clear();
    std::vector<std::string> dirs = CoreIdentity::GetCandidateDataDirs(app_dir_);
    for (size_t i = 0; i < dirs.size(); ++i)
    {
        std::string path = dirs[i] + "\\favorites.txt";
        FILE* fp = fopen(path.c_str(), "rb");
        if (!fp) fp = fopen((path + ".bak").c_str(), "rb");
        if (!fp) continue;
        favorites_path_ = path;
        char line[512];
        while (fgets(line, sizeof(line), fp))
        {
            line[strcspn(line, "\r\n")] = '\0';
            char* sep = strchr(line, '|');
            if (!sep || !sep[1]) continue;
            *sep = '\0';
            SystemKey sys;
            if (SystemFromDirName(line, &sys))
                favorites_[sys].insert(FavoriteKey(sep + 1));
        }
        fclose(fp);
        break;
    }
}

bool PosterWall::SaveFavorites()
{
    std::string path = favorites_path_;
    if (path.empty())
        path = CoreIdentity::ResolveWritableDataDir(app_dir_) + "\\favorites.txt";
    const std::string tmp = path + ".tmp", backup = path + ".bak";
    FILE* fp = fopen(tmp.c_str(), "wb");
    if (!fp) return false;
    bool ok = true;
    for (int i = 0; i < kPlatformCount && ok; ++i)
    {
        const std::set<std::string>& names = favorites_[kPlatforms[i].sys];
        for (std::set<std::string>::const_iterator it = names.begin(); it != names.end(); ++it)
        {
            if (fprintf(fp, "%s|%s\n", kPlatforms[i].sys_dir, it->c_str()) < 0)
            {
                ok = false;
                break;
            }
        }
    }
    if (fclose(fp) != 0 || !ok)
    {
        remove(tmp.c_str());
        return false;
    }
    FILE* old = fopen(path.c_str(), "rb");
    if (old)
    {
        fclose(old);
        remove(backup.c_str());
        if (rename(path.c_str(), backup.c_str()) != 0)
        {
            remove(tmp.c_str());
            return false;
        }
    }
    if (rename(tmp.c_str(), path.c_str()) != 0)
    {
        if (old) rename(backup.c_str(), path.c_str());
        remove(tmp.c_str());
        return false;
    }
    favorites_path_ = path;
    return true;
}

void PosterWall::ToggleFavorite()
{
    if (!FocusedCard().has_rom) return;
    DisplayCard& card = cards_[focus_];
    std::set<std::string>& names = favorites_[card.sys];
    std::string key = FavoriteKey(card.full_path);
    bool added = names.insert(key).second;
    if (!added) names.erase(key);
    toast_timer_ = 1.6f;
    if (!SaveFavorites())
    {
        if (added) names.erase(key);
        else names.insert(key);
        toast_ = T("收藏保存失败，请检查存储设备", "Could not save favorites. Check storage.");
        return;
    }
    card.favorite = added;
    toast_ = added ? T("已收藏", "Added to favorites") : T("已取消收藏", "Removed from favorites");
    if (added) ReadDetailStats(card, true);
    ui_audio_.PlaySfx(added ? UI_SFX_CONFIRM : UI_SFX_BACK);
    if (category_ == kCatFavorites)
    {
        detail_.open = false;
        int pos = page_ * 8 + focus_;
        mixed_roms_.erase(mixed_roms_.begin() + pos);
        rom_systems_.erase(rom_systems_.begin() + pos);
        if (pos > 0 && pos == (int)mixed_roms_.size()) --pos;
        page_ = pos / 8;
        focus_ = pos % 8;
        BuildPage();
    }
}

void PosterWall::BuildFavorites()
{
    mixed_roms_.clear();
    rom_systems_.clear();
    for (int i = 0; i < kPlatformCount; ++i)
    {
        SystemKey sys = kPlatforms[i].sys;
        if (favorites_[sys].empty()) continue;
        const std::vector<RomEntry>& list = Library(sys);
        for (size_t j = 0; j < list.size(); ++j)
        {
            if (!favorites_[sys].count(FavoriteKey(list[j].full_path))) continue;
            mixed_roms_.push_back(list[j]);
            rom_systems_.push_back(sys);
        }
    }
}

void PosterWall::LoadConfig()
{
    std::vector<std::string> candidates;
    std::vector<std::string> data_dirs = CoreIdentity::GetCandidateDataDirs(app_dir_);
#ifdef _XBOX
    /* 只读光盘/镜像运行时，优先读取外置 USB/HDD 中的用户持久化配置。 */
    for (size_t i = 1; i < data_dirs.size(); ++i)
        candidates.push_back(data_dirs[i] + "\\liangjh360.cfg");
#endif
    candidates.push_back(app_dir_ + "liangjh360.cfg");
    if (!asset_dir_.empty() && asset_dir_ != app_dir_)
        candidates.push_back(asset_dir_ + "liangjh360.cfg");
    for (size_t i = 0; i < data_dirs.size(); ++i)
        candidates.push_back(data_dirs[i] + "\\liangjh360.cfg");

    FILE* fp = NULL;
    for (size_t i = 0; i < candidates.size(); ++i)
    {
        fp = fopen(candidates[i].c_str(), "rb");
        if (fp != NULL)
            break;
    }
    if (fp == NULL)
        return;

    char line[512];
    while (fgets(line, sizeof(line), fp) != NULL)
    {
        char* eq = strchr(line, '=');
        if (eq == NULL) continue;
        *eq = '\0';
        std::string key(line);
        std::string val(eq + 1);
        while (!val.empty() && (val[val.size() - 1] == '\r' || val[val.size() - 1] == '\n' ||
                                val[val.size() - 1] == ' ' || val[val.size() - 1] == '\t'))
            val.erase(val.size() - 1);
        while (!key.empty() && (key[key.size() - 1] == ' ' || key[key.size() - 1] == '\t'))
            key.erase(key.size() - 1);

        if (key == "ui_language")
            language_ = (val.compare(0, 2, "en") == 0) ? 1 : 0;
        else if (key == "aspect_ratio")
            aspect_ratio_ = NormalizeAspectRatioMode(atoi(val.c_str()));
        else if (key == "scanlines_enabled")
            scanlines_enabled_ = (atoi(val.c_str()) == 1) ? 1 : 0;
        else if (key == "shader_id")
            shader_id_ = val;
        else if (key == "ui_sound_enabled")
            ui_sound_enabled_ = (atoi(val.c_str()) == 0) ? 0 : 1;
        else if (key == "hide_empty_platforms")
            hide_empty_platforms_ = (atoi(val.c_str()) == 0) ? 0 : 1;
        else if (key == "details_first")
            details_first_ = atoi(val.c_str()) == 1;
        else if (key.compare(0, 7, "recent_") == 0 && key != "recent_count")
        {
            size_t sep = val.find('|');
            if (sep != std::string::npos && sep > 0 && sep + 1 < val.size())
            {
                SystemKey sys = SYS_NES;
                std::string sys_dir = val.substr(0, sep);
                std::string path = val.substr(sep + 1);
                if (SystemFromDirName(sys_dir, &sys) &&
                    (int)recent_games_.size() < kMaxRecentGames)
                {
                    bool dup = false;
                    for (size_t k = 0; k < recent_games_.size(); ++k)
                    {
                        if (EqualsIgnoreCase(recent_games_[k].full_path, path))
                        {
                            dup = true;
                            break;
                        }
                    }
                    if (!dup)
                    {
                        RecentRomEntry item;
                        item.sys_dir = sys_dir;
                        item.full_path = path;
                        recent_games_.push_back(item);
                    }
                }
            }
        }
    }
    fclose(fp);
}

void PosterWall::SaveConfig()
{
    std::string cfg_path = app_dir_ + "liangjh360.cfg";
    FILE* fp = fopen(cfg_path.c_str(), "wb");
    if (fp == NULL)
    {
        std::string writable_dir = CoreIdentity::ResolveWritableDataDir(app_dir_);
        cfg_path = writable_dir + "\\liangjh360.cfg";
        fp = fopen(cfg_path.c_str(), "wb");
        if (fp == NULL)
        {
            LJLog(LOG_LEVEL_WARN, "cfg write failed", "%s", cfg_path.c_str());
            return;
        }
    }
    fprintf(fp, "ui_language=%s\n", (language_ == 0) ? "zh_CN" : "en_US");
    fprintf(fp, "aspect_ratio=%d\n", aspect_ratio_);
    fprintf(fp, "scanlines_enabled=%d\n", scanlines_enabled_);
    if (!shader_id_.empty())
        fprintf(fp, "shader_id=%s\n", shader_id_.c_str());
    fprintf(fp, "ui_sound_enabled=%d\n", ui_sound_enabled_);
    fprintf(fp, "hide_empty_platforms=%d\n", hide_empty_platforms_);
    fprintf(fp, "details_first=%d\n", details_first_ ? 1 : 0);
    fprintf(fp, "recent_count=%d\n", (int)recent_games_.size());
    for (size_t i = 0; i < recent_games_.size(); ++i)
    {
        fprintf(fp, "recent_%u=%s|%s\n", (unsigned int)i,
                recent_games_[i].sys_dir.c_str(),
                recent_games_[i].full_path.c_str());
    }
    fclose(fp);
}

// Only a generated ASCII
// name reaches the filesystem, never an archive-supplied path.
static const unsigned long kMemberLimit = 64UL * 1024 * 1024;

static std::string CollectionId(const std::string& archive, const std::string& member)
{
    std::string identity = FileNamePart(archive) + "|" + member;
    unsigned long hash = 2166136261UL;
    for (size_t i = 0; i < identity.size(); ++i)
        hash = (hash ^ (unsigned char)identity[i]) * 16777619UL;
    char key[24];
    sprintf(key, "zip_%08lx", hash);
    return key;
}

static bool IsCollection(SystemKey sys, const RomEntry& entry)
{
    return entry.ext == ".zip" && RomScanner::IsCollection(sys, entry.short_name + entry.ext);
}

static bool AcceptZipMember(const std::string& path, unsigned long bytes, int sys)
{
    if (!bytes || bytes > kMemberLimit || path.empty() || path[0] == '/' || path[0] == '.' ||
        path.find("/.") != std::string::npos || path.find("//") != std::string::npos ||
        path.find("__MACOSX/") == 0 || path.find(':') != std::string::npos) return false;
    size_t dot = path.rfind('.');
    if (dot == std::string::npos) return false;
    std::string ext = ArcadeFilter::Key(path.substr(dot));
    return ext != ".zip" && RomScanner::IsAcceptedExtension((SystemKey)sys, ext);
}

static RomEntry ZipGame(const RomEntry& zip, const ZipEntry& file, bool include_path)
{
    RomEntry item;
    item.ext = ArcadeFilter::Key(file.name.substr(file.name.rfind('.')));
    item.zip_member = file.fullPath;
    item.short_name = CollectionId(zip.full_path, file.fullPath);
    item.full_path = zip.full_path + "|" + item.short_name + item.ext;
    const std::string& label = include_path ? file.fullPath : file.name;
    item.display_name = SanitizeToUtf8(label.substr(0, label.rfind('.')));
    if (include_path)
        item.user_title = item.display_name + "  ·  " + (zip.user_title.empty() ? zip.display_name : zip.user_title);
    item.crc32 = 0;
    return item;
}

// A flat index is only needed by search, favorites and recent games.
static void IndexCollection(SystemKey sys, const RomEntry& zip, std::vector<RomEntry>& out)
{
    ZipBrowser browser;
    if (!browser.Open(zip.full_path)) return;
    std::vector<ZipEntry> files = browser.GetAllEntries();
    std::set<std::string> seen;
    for (size_t j = 0; j < files.size(); ++j)
    {
        const ZipEntry& file = files[j];
        if (AcceptZipMember(file.fullPath, file.uncompressedSize, sys) &&
            seen.insert(file.fullPath).second)
            out.push_back(ZipGame(zip, file, true));
    }
}

static std::string CollectionFile(const std::string& data, SystemKey sys, const RomEntry& item)
{
    return data + "\\zipcache\\" + RomScanner::SystemDirName(sys) + "\\" + item.short_name + item.ext;
}

static std::string ExtractCollection(const std::string& data, SystemKey sys, const RomEntry& item)
{
    if (item.zip_member.empty()) return "";
    std::string path = CollectionFile(data, sys, item);
    CreateDirectoryA((data + "\\zipcache").c_str(), NULL);
    CreateDirectoryA((data + "\\zipcache\\" + RomScanner::SystemDirName(sys)).c_str(), NULL);
    ZipBrowser browser;
    if (!browser.Open(item.full_path.substr(0, item.full_path.find('|'))) ||
        !browser.ExtractFile(item.zip_member, path, kMemberLimit)) return "";
    return path;
}

const std::vector<RomEntry>& PosterWall::RootLibrary(SystemKey sys)
{
    if (!scanned_[sys])
    {
        std::vector<RomEntry> entries = RomScanner::Scan(sys);
        if (ArcadeFilter::Supports(sys)) filters_[sys].Load(asset_dir_, sys, entries);
        roots_[sys].swap(entries);
        has_collections_[sys] = false;
        for (size_t i = 0; i < roots_[sys].size(); ++i)
            if (IsCollection(sys, roots_[sys][i])) { has_collections_[sys] = true; break; }
        scanned_[sys] = true;
        indexed_[sys] = false;
    }
    return roots_[sys];
}

const std::vector<RomEntry>& PosterWall::Library(SystemKey sys)
{
    const std::vector<RomEntry>& root = RootLibrary(sys);
    if (!indexed_[sys])
    {
        library_[sys].clear();

        if (has_collections_[sys])
        {
            for (size_t i = 0; i < root.size(); ++i)
            {
                if (IsCollection(sys, root[i])) IndexCollection(sys, root[i], library_[sys]);
                else library_[sys].push_back(root[i]);
            }
        }
        indexed_[sys] = true;
    }
    return has_collections_[sys] ? library_[sys] : root;
}

bool PosterWall::BrowseZip(const RomEntry& zip, const std::string& prefix, const std::string& select)
{
    SystemKey sys = Platform().sys;
    ZipBrowser browser;
    toast_timer_ = 2.5f;
    if (!browser.Open(zip.full_path))
    {
        toast_ = T("无法打开 ZIP 合集", "Cannot open ZIP collection");
        return false;
    }
    std::vector<ZipEntry> files = browser.ListDirectory(prefix, AcceptZipMember, sys);
    if (files.empty())
    {
        toast_ = T("此目录没有可运行的游戏", "No compatible games in this folder");
        return false;
    }
    std::vector<RomEntry> page;
    std::set<std::string> seen;
    size_t selected = 0;
    for (size_t i = 0; i < files.size(); ++i)
    {
        const ZipEntry& file = files[i];
        if (!seen.insert(file.fullPath).second) continue;
        if (file.fullPath == select) selected = page.size();
        if (!file.isDir) page.push_back(ZipGame(zip, file, false));
        else
        {
            RomEntry dir;
            dir.ext = "/";
            dir.zip_member = file.fullPath;
            dir.full_path = zip.full_path + "|" + file.fullPath;
            dir.display_name = SanitizeToUtf8(file.name);
            dir.crc32 = 0;
            page.push_back(dir);
        }
    }
    active_zip_ = zip;
    zip_prefix_ = prefix;
    mixed_roms_.swap(page);
    roms_ = &mixed_roms_;
    rom_systems_.clear();
    page_ = (int)(selected / 8);
    focus_ = (int)(selected % 8);
    toast_timer_ = 0;
    BuildPage();
    return true;
}

void PosterWall::LeaveZip()
{
    if (!zip_prefix_.empty())
    {
        std::string previous = zip_prefix_;
        size_t slash = previous.rfind('/', previous.size() - 2);
        std::string parent = previous.substr(0, slash == std::string::npos ? 0 : slash + 1);
        if (BrowseZip(active_zip_, parent, previous)) return;
    }
    std::string archive = active_zip_.full_path;
    ReloadCategory(0, 0, archive.c_str());
}

// On Xbox the frontend is a new process. Recover the folder from the
// stable generated filename, without passing raw ZIP paths to the runner.
void PosterWall::RestoreZip(const std::string& path)
{
    if (category_ >= kPlatformCount || path.find("\\zipcache\\") == std::string::npos) return;
    SystemKey sys = Platform().sys;
    const std::vector<RomEntry>& root = RootLibrary(sys);
    for (size_t i = 0; i < root.size(); ++i)
    {
        if (!IsCollection(sys, root[i])) continue;
        std::vector<RomEntry> members;
        IndexCollection(sys, root[i], members);
        for (size_t j = 0; j < members.size(); ++j)
        {
            const RomEntry& game = members[j];
            if (FileNamePart(path) != game.short_name + game.ext) continue;
            for (size_t d = 0; d < state_dirs_.size(); ++d)
            {
                std::string temp = CollectionFile(state_dirs_[d], sys, game);
                if (!EqualsIgnoreCase(temp, path)) continue;
                remove(temp.c_str());
                const std::string& name = game.zip_member;
                BrowseZip(root[i], name.substr(0, name.rfind('/') + 1), name);
                return;
            }
        }
    }
}

void PosterWall::RefreshLibrary()
{
    cover_cache_.Clear();
    ResetStateIndex();
    for (int i = 0; i < SYS_COUNT; ++i)
    {
        scanned_[i] = false;
        std::vector<RomEntry>().swap(library_[i]);
    }
    const std::string zip = active_zip_.full_path;
    const std::string prefix = zip_prefix_;
    std::string selected;
    if (!zip.empty() && !cards_.empty()) selected = (*roms_)[page_ * 8 + focus_].zip_member;
    ReloadCategory(page_, focus_, zip.c_str());
    if (!zip.empty() && FocusedCard().full_path == zip)
        BrowseZip((*roms_)[page_ * 8 + focus_], prefix, selected);
    RebuildVisibleCategories();
}

void PosterWall::ReloadCategory(int page, int slot, const char* path)
{
    active_zip_ = RomEntry();
    zip_prefix_.clear();
    if (category_ == kCatFavorites)
    {
        BuildFavorites();
        roms_ = &mixed_roms_;
    }
    else if (IsRecentCategory())
    {
        BuildRecentRoms(&mixed_roms_, &rom_systems_);
        roms_ = &mixed_roms_;
    }
    else
    {
        SystemKey sys = Platform().sys;
        roms_ = &RootLibrary(sys);
        if (filters_[sys].Active())
        {
            mixed_roms_.clear();
            for (size_t i = 0; i < roms_->size(); ++i)
                if (filters_[sys].Matches((*roms_)[i])) mixed_roms_.push_back((*roms_)[i]);
            roms_ = &mixed_roms_;
        }
        rom_systems_.clear();
    }
    page_ = page;
    focus_ = slot >= 0 && slot < 8 ? slot : 0;
    // Recent entries move to the front; a changed USB library can reorder too.
    if (path && *path)
    {
        for (size_t i = 0; i < roms_->size(); ++i)
        {
            const RomEntry& item = (*roms_)[i];
            bool match = EqualsIgnoreCase(item.full_path, path);
            if (!item.zip_member.empty() && FileNamePart(path) == item.short_name + item.ext)
            {
                SystemKey sys = i < rom_systems_.size() ? rom_systems_[i] : Platform().sys;
                for (size_t d = 0; d < state_dirs_.size(); ++d)
                {
                    std::string temp = CollectionFile(state_dirs_[d], sys, item);
                    if (!EqualsIgnoreCase(temp, path)) continue;
                    remove(temp.c_str());
                    match = true;
                    break;
                }
            }
            if (match)
            {
                page_ = (int)(i / 8);
                focus_ = (int)(i % 8);
                break;
            }
        }
    }
    BuildPage();
}

void PosterWall::BuildPage()
{
    const std::vector<RomEntry>& entries = *roms_;
    page_count_ = ((int)entries.size() + 7) / 8;
    if (page_count_ <= 0)
        page_count_ = 1;
    if (page_ >= page_count_)
        page_ = page_count_ - 1;
    if (page_ < 0)
        page_ = 0;

    cards_.clear();
    cards_.reserve(8);
    size_t start = (size_t)page_ * 8;
    size_t end = start + 8;
    if (end > entries.size())
        end = entries.size();

    OfflineTitle title;
    for (size_t i = start; i < end; ++i)
    {
        SystemKey card_sys = (i < rom_systems_.size()) ? rom_systems_[i] : Platform().sys;
        cards_.push_back(DisplayCard());
        DisplayCard& card = cards_.back();
        card.folder = entries[i].ext == "/" || IsCollection(card_sys, entries[i]);
        card.has_rom = !card.folder;
        card.cover_checked = false;
        card.cover_pending = false;
        card.cover.texture = NULL;
        card.cover.width = card.cover.height = 0;
        card.sys = card_sys;
        card.short_name = entries[i].short_name;
        card.display_name = entries[i].display_name.empty()
            ? entries[i].short_name : entries[i].display_name;
        card.full_path = entries[i].full_path;
        card.favorite = !card.folder && !favorites_[card_sys].empty() &&
                        favorites_[card_sys].count(FavoriteKey(card.full_path)) != 0;
        card.cover_key = std::string(PlatformForSys(card_sys).sys_dir) + "_" + card.short_name;

        if (card.folder)
        {
            card.title = entries[i].user_title.empty() ? card.display_name : entries[i].user_title;
            if (card.title.size() > 1 && card.title[0] == '@') card.title.erase(0, 1);
        }
        else if (OfflineIndex::Instance().Resolve(entries[i], &title))
        {
            card.title = (language_ == 0) ? title.title_zh : title.title_en;
            if (card.title.empty())
                card.title = (language_ == 0) ? title.title_en : title.title_zh;
        }
        /* 用户标题和内置索引都未命中时使用文件名。 */
        if (card.title.empty())
            card.title = card.display_name;

        card.has_save = CardHasAnySave(card);
    }

    if (focus_ >= (int)cards_.size())
        focus_ = cards_.empty() ? 0 : (int)cards_.size() - 1;

    SchedulePageCovers();
}

void PosterWall::RebuildVisibleCategories()
{
    visible_categories_.clear();
    if (hide_empty_platforms_ != 0)
    {
        for (int c = 0; c < kPlatformCount; ++c)
        {
            if (!RootLibrary(kPlatforms[c].sys).empty())
                visible_categories_.push_back(c);
        }
    }
    if (visible_categories_.empty())
    {
        for (int c = 0; c < kPlatformCount; ++c)
            visible_categories_.push_back(c);
    }
    visible_categories_.push_back(kCatRecent);
    visible_categories_.push_back(kCatFavorites);

    if (VisibleCategoryIndex(category_) < 0 && !visible_categories_.empty())
        category_ = visible_categories_[0];
    if (sidebar_sel_ >= 0 && sidebar_sel_ < kCategoryCount && VisibleCategoryIndex(sidebar_sel_) < 0)
        sidebar_sel_ = category_;
    int vis_count = (int)visible_categories_.size();
    int max_first = vis_count - kSidebarRows;
    if (max_first < 0) max_first = 0;
    if (sidebar_first_ > max_first) sidebar_first_ = max_first;
    if (sidebar_first_ < 0) sidebar_first_ = 0;
}

int PosterWall::VisibleCategoryIndex(int cat) const
{
    for (size_t i = 0; i < visible_categories_.size(); ++i)
    {
        if (visible_categories_[i] == cat)
            return (int)i;
    }
    return -1;
}

void PosterWall::ActivateSettingRow(int idx, int step)
{
    if (idx == 0)
    {
        ui_audio_.PlaySfx(UI_SFX_CONFIRM);
        language_ = (language_ == 0) ? 1 : 0;
        BuildPage();
        if (detail_.open) OpenDetails(detail_.tab);
        SaveConfig();
        toast_ = T("语言：简体中文", "Language: English");
        toast_timer_ = 1.6f;
    }
    else if (idx == 1)
    {
        ui_audio_.PlaySfx(UI_SFX_CONFIRM);
        aspect_ratio_ = StepAspectRatioMode(aspect_ratio_, step);
        SaveConfig();
        toast_ = std::string(T("画面比例：", "Aspect: ")) +
                 AspectModeLabel(aspect_ratio_, language_);
        toast_timer_ = 1.6f;
    }
    else if (idx == 2)
    {
        ui_audio_.PlaySfx(UI_SFX_CONFIRM);
        if (!shaders_.empty())
        {
            int n = (int)shaders_.size();
            shader_idx_ = (shader_idx_ + step) % n;
            if (shader_idx_ < 0) shader_idx_ += n;
            shader_id_ = shaders_[shader_idx_].id;
            scanlines_enabled_ = (shader_id_ == "04-scanlines") ? 1 : 0;
            SaveConfig();
            toast_ = std::string(T("画面滤镜：", "Filter: ")) + CurrentShaderLabel();
            toast_timer_ = 1.6f;
        }
    }
    else if (idx == 3)
    {
        ui_audio_.PlaySfx(UI_SFX_CONFIRM);
        ui_sound_enabled_ = (ui_sound_enabled_ == 0) ? 1 : 0;
        ui_audio_.SetEnabled(ui_sound_enabled_ != 0);
        if (ui_sound_enabled_ != 0)
            ui_audio_.PlaySfx(UI_SFX_CONFIRM);
        SaveConfig();
        toast_ = (ui_sound_enabled_ == 1)
            ? T("界面音效：开启", "UI Sound: ON")
            : T("界面音效：关闭", "UI Sound: OFF");
        toast_timer_ = 1.6f;
    }
    else if (idx == 4)
    {
        ui_audio_.PlaySfx(UI_SFX_CONFIRM);
        hide_empty_platforms_ = (hide_empty_platforms_ == 0) ? 1 : 0;
        int prev_cat = category_;
        RebuildVisibleCategories();
        if (category_ != prev_cat)
            ReloadCategory();
        SaveConfig();
        toast_ = (hide_empty_platforms_ == 1)
            ? T("隐藏空平台：开启", "Hide Empty Systems: ON")
            : T("隐藏空平台：关闭", "Hide Empty Systems: OFF");
        toast_timer_ = 1.6f;
    }
    else if (idx == 5)
    {
        ui_audio_.PlaySfx(UI_SFX_CONFIRM);
        guide_open_ = true;
    }
    else if (idx == 6)
    {
        detail_.open = false;
        ui_audio_.PlaySfx(UI_SFX_CONFIRM);
        RefreshLibrary();
        char toast_buf[96];
        _snprintf(toast_buf, sizeof(toast_buf) - 1,
                  T("已刷新：%d 个游戏", "Refreshed: %d games"), (int)roms_->size());
        toast_buf[sizeof(toast_buf) - 1] = '\0';
        toast_ = toast_buf;
        toast_timer_ = 1.6f;
    }
    else if (idx == 7)
    {
        details_first_ = !details_first_;
        SaveConfig();
        ui_audio_.PlaySfx(UI_SFX_CONFIRM);
    }
    else
    {
        ui_audio_.PlaySfx(UI_SFX_BACK);
        settings_open_ = false;
    }
}

void PosterWall::ActivateSearchKey(int key_idx)
{
    if (key_idx == kSearchKbCaseIdx)
    {
        search_uppercase_ = !search_uppercase_;
        ui_audio_.PlaySfx(UI_SFX_CONFIRM);
    }
    else if (key_idx == kSearchKbDelIdx)
    {
        if (!search_query_.empty())
        {
            search_query_.erase(search_query_.size() - 1);
            RebuildSearchResults();
            ui_audio_.PlaySfx(UI_SFX_BACK);
        }
    }
    else if (key_idx == kSearchKbClearIdx)
    {
        if (!search_query_.empty())
        {
            search_query_.clear();
            RebuildSearchResults();
            ui_audio_.PlaySfx(UI_SFX_BACK);
        }
    }
    else if (key_idx == kSearchKbScopeIdx)
    {
        StepSearchScope(1);
        ui_audio_.PlaySfx(UI_SFX_CONFIRM);
    }
    else
    {
        char ch = GetSearchKeyRect(key_idx).ch;
        if (ch >= 'a' && ch <= 'z' && search_uppercase_)
            ch = (char)(ch - 'a' + 'A');
        if (ch != '\0' && search_query_.size() < 24)
        {
            search_query_.push_back(ch);
            RebuildSearchResults();
            ui_audio_.PlaySfx(UI_SFX_CONFIRM);
        }
    }
}

void PosterWall::StepCategory(int delta)
{
    const int vis_count = (int)visible_categories_.size();
    if (vis_count <= 0) return;

    if (in_sidebar_)
    {
        // 侧栏只移动光标和可见窗口，按 A 后才加载。搜索和设置不参与翻页。
        int cur_pos = VisibleCategoryIndex(sidebar_sel_);
        int next_pos = cur_pos + delta * kSidebarRows;
        if (sidebar_sel_ == kSidebarSearch) next_pos = 0;
        if (sidebar_sel_ == kCategoryCount) next_pos = vis_count - 1;
        if (next_pos < 0) next_pos = 0;
        if (next_pos >= vis_count) next_pos = vis_count - 1;
        int next_cat = visible_categories_[next_pos];
        if (next_cat == sidebar_sel_) return;
        if (cur_pos >= 0) sidebar_first_ += next_pos - cur_pos;
        sidebar_sel_ = next_cat;
        if (sidebar_first_ < 0) sidebar_first_ = 0;
        int max_first = vis_count - kSidebarRows;
        if (max_first < 0) max_first = 0;
        if (sidebar_first_ > max_first)
            sidebar_first_ = max_first;
        ui_audio_.PlaySfx(UI_SFX_MOVE);
        return;
    }

    int cur_pos = VisibleCategoryIndex(category_);
    if (cur_pos < 0) cur_pos = 0;
    int next_pos = (cur_pos + delta) % vis_count;
    if (next_pos < 0) next_pos += vis_count;
    int next_cat = visible_categories_[next_pos];
    ui_audio_.PlaySfx(UI_SFX_MOVE);
    sidebar_sel_ = next_cat;
    SetCategory(next_cat);
}

#ifndef _XBOX
void PosterWall::ClickSearch(int x, int y, int width, int height)
{
    if (width <= 0 || height <= 0 || shape_probe_)
        return;
    float px = x * kScreenW / width;
    float py = y * kScreenH / height;

    if (confirm_exit_)
    {
        float wx = (kScreenW - 560.0f) * 0.5f;
        float wy = (kScreenH - 240.0f) * 0.5f;
        if (px >= wx + 86.0f && px <= wx + 266.0f && py >= wy + 150.0f && py <= wy + 206.0f)
        {
            ui_audio_.PlaySfx(UI_SFX_CONFIRM);
            exit_ = true;
        }
        else if ((px >= wx + 294.0f && px <= wx + 474.0f && py >= wy + 150.0f && py <= wy + 206.0f) ||
                 px < wx || px > wx + 560.0f || py < wy || py > wy + 240.0f)
        {
            ui_audio_.PlaySfx(UI_SFX_BACK);
            confirm_exit_ = false;
        }
        return;
    }

    if (settings_open_)
    {
        if (guide_open_)
        {
            ui_audio_.PlaySfx(UI_SFX_BACK);
            guide_open_ = false;
            return;
        }
        float panel_w = 680.0f;
        float panel_x = (kScreenW - panel_w) * 0.5f;
        for (int i = 0; i < 9; ++i)
        {
            float item_y = 92.0f + i * 54.0f;
            float item_h = 48.0f;
            if (px >= panel_x && px <= panel_x + panel_w && py >= item_y && py <= item_y + item_h)
            {
                settings_sel_ = i;
                ActivateSettingRow(i, 1);
                return;
            }
        }
        return;
    }

    if (detail_.open) { ClickDetails((int)px, (int)py); return; }
    if (save_panel_)
    {
        const float card_w = 300.0f, card_h = 330.0f, gap = 40.0f;
        const float start_x = (kScreenW - (3.0f * card_w + 2.0f * gap)) * 0.5f;
        const float card_y = 176.0f;
        const int first = save_sel_ / 3 * 3;
        for (int i = first; i < first + 3 && i < 10; ++i)
        {
            float cx = start_x + (i - first) * (card_w + gap);
            if (px >= cx && px <= cx + card_w && py >= card_y && py <= card_y + card_h)
            {
                if (save_sel_ == i)
                {
                    ui_audio_.PlaySfx(UI_SFX_CONFIRM);
                    save_panel_ = false;
                    TriggerLaunch((uint8_t)save_sel_);
                }
                else
                {
                    save_sel_ = i;
                    ui_audio_.PlaySfx(UI_SFX_MOVE);
                }
                return;
            }
        }
        /* 点击 10 槽圆点指示条直接跳槽 */
        if (py >= 522.0f && py <= 562.0f)
        {
            float total_dot_w = 9.0f * 26.0f + 26.0f;
            float dx0 = (kScreenW - total_dot_w) * 0.5f;
            for (int i = 0; i < 10; ++i)
            {
                float dcx = dx0 + i * 26.0f + 13.0f;
                if (px >= dcx - 13.0f && px <= dcx + 13.0f)
                {
                    save_sel_ = i;
                    ui_audio_.PlaySfx(UI_SFX_MOVE);
                    return;
                }
            }
        }
        return;
    }

    if (search_open_)
    {
        if (px >= 656.0f && px <= 1240.0f && py >= 18.0f && py <= 68.0f)
        {
            ui_audio_.PlaySfx(UI_SFX_CONFIRM);
            StepSearchScope(1);
            return;
        }
        for (int i = 0; i < kSearchKbKeyCount; ++i)
        {
            SearchKeyRect kr = GetSearchKeyRect(i);
            if (px >= kr.x && px <= kr.x + kr.w && py >= kr.y && py <= kr.y + kr.h)
            {
                search_in_results_ = false;
                search_kb_idx_ = i;
                ActivateSearchKey(i);
                return;
            }
        }
        const float res_x = 664.0f, res_y = 78.0f, res_w = 576.0f;
        if (!search_results_.empty() && px >= res_x + 16.0f && px <= res_x + res_w - 16.0f)
        {
            const int visible = 7;
            const int total = (int)search_results_.size();
            int start = 0;
            if (search_res_idx_ >= visible) start = search_res_idx_ - visible + 1;
            if (start > total - visible) start = total - visible;
            if (start < 0) start = 0;
            for (int r = 0; r < visible && (start + r) < total; ++r)
            {
                float iy = res_y + 56.0f + r * 68.0f;
                if (py >= iy && py <= iy + 58.0f)
                {
                    int idx = start + r;
                    if (search_in_results_ && search_res_idx_ == idx)
                    {
                        const SearchMatch chosen = search_results_[idx];
                        LocateSearchMatch(chosen);
                    }
                    else
                    {
                        search_in_results_ = true;
                        search_res_idx_ = idx;
                        ui_audio_.PlaySfx(UI_SFX_MOVE);
                    }
                    return;
                }
            }
        }
        return;
    }

    if (filter_row_ >= 0)
        return;

    /* 侧栏搜索按钮 */
    if (px >= kSidebarInset && px < kSidebarW - kSidebarInset &&
        py >= kSearchY && py < kSearchY + kSearchH)
    {
        in_sidebar_ = true;
        sidebar_sel_ = kSidebarSearch;
        ui_audio_.PlaySfx(UI_SFX_CONFIRM);
        OpenSearchOverlay();
        return;
    }

    /* 侧栏底部设置图标 */
    const float xb_size = 62.0f;
    float xb_x = (kSidebarW - xb_size) * 0.5f;
    if (px >= xb_x - 8.0f && px <= xb_x + xb_size + 8.0f && py >= 630.0f && py <= 706.0f)
    {
        in_sidebar_ = true;
        sidebar_sel_ = kCategoryCount;
        ui_audio_.PlaySfx(UI_SFX_CONFIRM);
        OpenSettings();
        return;
    }

    /* 侧栏机种列表 */
    const float top_y = kSearchY + kSearchH + 32.0f;
    const float item_h = 76.0f;
    const float item_step = 100.0f;
    const int vis_count = (int)visible_categories_.size();
    if (px >= kSidebarInset && px <= kSidebarW - kSidebarInset && py >= top_y)
    {
        for (int r = 0; r < kSidebarRows && (sidebar_first_ + r) < vis_count; ++r)
        {
            float iy = top_y + r * item_step;
            if (py >= iy && py <= iy + item_h)
            {
                int cat = visible_categories_[sidebar_first_ + r];
                category_ = cat;
                sidebar_sel_ = cat;
                page_ = 0;
                focus_ = 0;
                in_sidebar_ = false;
                ui_audio_.PlaySfx(UI_SFX_CONFIRM);
                ReloadCategory();
                return;
            }
        }
    }

    /* 卡片点击：首次点击选中，再次点击启动/打开 */
    for (int i = 0; i < (int)cards_.size(); ++i)
    {
        int col = i % 4;
        int row = i / 4;
        float cx = kGridX + col * (kCardW + kGapX);
        float cy = kGridY + row * (kCardH + kGapY);
        if (px >= cx && px <= cx + kCardW && py >= cy && py <= cy + kCardH)
        {
            if (!in_sidebar_ && focus_ == i)
            {
                SelectGame();
            }
            else
            {
                in_sidebar_ = false;
                focus_ = i;
                ui_audio_.PlaySfx(UI_SFX_MOVE);
            }
            return;
        }
    }
}

void PosterWall::ScrollSidebar(int steps, int client_x, int client_width)
{
    if (!steps || client_x < 0 || client_x * kScreenW >= client_width * kSidebarW ||
        filter_row_ >= 0 || search_open_ || settings_open_ || detail_.open || save_panel_ || confirm_exit_ || shape_probe_)
        return;
    const int vis_count = (int)visible_categories_.size();
    int from_cat = in_sidebar_ ? sidebar_sel_ : category_;
    int from_pos = (from_cat == kSidebarSearch) ? -1
        : (from_cat == kCategoryCount ? vis_count : VisibleCategoryIndex(from_cat));
    if (from_pos < -1) from_pos = 0;
    int next_pos = from_pos + steps;
    if (next_pos < -1) next_pos = -1;
    if (next_pos > vis_count) next_pos = vis_count;
    if (next_pos == from_pos) return;
    in_sidebar_ = true;
    sidebar_sel_ = (next_pos < 0) ? kSidebarSearch
        : (next_pos >= vis_count ? kCategoryCount : visible_categories_[next_pos]);
    ui_audio_.PlaySfx(UI_SFX_MOVE);
}
#endif

void PosterWall::MoveFocus(int dx, int dy)
{
    if (in_sidebar_)
    {
        /* 侧栏采用"选择 + A 确认"模式，防止长辈误触连跳分类。 */
        const int vis_count = (int)visible_categories_.size();
        if (dy < 0)
        {
            if (sidebar_sel_ == kSidebarSearch)
                sidebar_sel_ = kCategoryCount;
            else if (sidebar_sel_ == kCategoryCount)
                sidebar_sel_ = (vis_count > 0) ? visible_categories_[vis_count - 1] : kSidebarSearch;
            else
            {
                int pos = VisibleCategoryIndex(sidebar_sel_);
                sidebar_sel_ = (pos > 0) ? visible_categories_[pos - 1] : kSidebarSearch;
            }
        }
        else if (dy > 0)
        {
            if (sidebar_sel_ == kCategoryCount)
                sidebar_sel_ = kSidebarSearch;
            else if (sidebar_sel_ == kSidebarSearch)
                sidebar_sel_ = (vis_count > 0) ? visible_categories_[0] : kCategoryCount;
            else
            {
                int pos = VisibleCategoryIndex(sidebar_sel_);
                sidebar_sel_ = (pos >= 0 && pos + 1 < vis_count) ? visible_categories_[pos + 1] : kCategoryCount;
            }
        }
        else if (dx > 0 && sidebar_sel_ < kCategoryCount)
        {
            in_sidebar_ = false;
        }
        return;
    }

    int col = focus_ % 4;
    int row = focus_ / 4;
    int valid = (int)cards_.size();

    if (dx < 0)
    {
        if (col == 0 || cards_.empty())
        {
            in_sidebar_ = true;
            sidebar_sel_ = category_;
        }
        else if (focus_ > 0)
            focus_ -= 1;
    }
    else if (cards_.empty())
        return;
    else if (dx > 0)
    {
        if (col < 3 && focus_ + 1 < valid)
            focus_ += 1;
        else if (page_ + 1 < page_count_)
        {
            page_ += 1;
            BuildPage();
            focus_ = 0;
        }
    }
    else if (dy < 0)
    {
        if (row == 0)
        {
            if (page_ > 0)
            {
                page_ -= 1;
                BuildPage();
                focus_ = (int)cards_.size() - 1;
            }
        }
        else if (focus_ >= 4)
        {
            focus_ -= 4;
        }
    }
    else if (dy > 0)
    {
        if (row == 1)
        {
            if (page_ + 1 < page_count_)
            {
                page_ += 1;
                BuildPage();
                focus_ = 0;
            }
        }
        else if (focus_ + 4 < valid)
        {
            focus_ += 4;
        }
    }

    if (focus_ >= (int)cards_.size())
        focus_ = (int)cards_.size() - 1;
    if (focus_ < 0)
        focus_ = 0;
}

#ifndef _XBOX
bool PosterWall::KeyDown(int virtual_key) const
{
    return (GetAsyncKeyState(virtual_key) & 0x8000) != 0;
}
#endif

void PosterWall::Update(float delta_seconds, bool poll_input)
{
    /* Ease-out 焦点缩放缓动：普通卡片 1.0，焦点卡片 1.05，起步利落、落位柔和。 */
    const float previous_scale = focus_scale_;
    float target_scale = in_sidebar_ ? 1.0f : 1.05f;
    float alpha = delta_seconds * 16.0f;
    if (alpha > 1.0f) alpha = 1.0f;
    if (alpha < 0.0f) alpha = 0.0f;
    focus_scale_ += (target_scale - focus_scale_) * alpha;
    float diff = target_scale - focus_scale_;
    if (diff < 0.0f) diff = -diff;
    if (diff < 0.0005f)
        focus_scale_ = target_scale;

    if (previous_scale != focus_scale_) Invalidate();
    if (toast_timer_ > 0.0f)
    {
        toast_timer_ -= delta_seconds;
        if (toast_timer_ < 0.30f) Invalidate();
    }

    ui_audio_.Update();
    if (poll_input) PollInput();
    UpdateCovers();
}

void PosterWall::PollInput()
{
    bool connected = false;
    InputSnapshot in = gamepad_.Poll(&connected);
#ifndef _XBOX
    if (detail_.open && !settings_open_) {
        in.lt = in.lt || KeyDown('Z');
        in.rt = in.rt || KeyDown('C');
    }
#endif
    HandleInput(in, connected, (unsigned long)GetTickCount());
}

void PosterWall::HandleInput(const InputSnapshot& in, bool connected, unsigned long now)
{
    bool accept_edge = in.accept && !prev_accept_;
    bool back_edge = in.back && !prev_back_;
    bool favorite_edge = in.favorite && !prev_favorite_;
    prev_favorite_ = in.favorite;
    bool save_edge = in.save && !prev_save_;
    bool lb_edge = in.lb && !prev_lb_;
    bool rb_edge = in.rb && !prev_rb_;
    bool lt_edge = in.lt && !prev_lt_;
    bool rt_edge = in.rt && !prev_rt_;
    bool search_edge = in.search && !prev_search_;
    bool settings_edge = in.settings && !prev_settings_;
    bool lang_edge = in.lang && !prev_lang_;
    bool quit_edge = in.quit && !prev_quit_;
    bool detail_edge = in.details && !prev_details_;
    prev_details_ = in.details;
    bool up_edge = in.up && !prev_up_;
    bool down_edge = in.down && !prev_down_;
    bool left_edge = in.left && !prev_left_;
    bool right_edge = in.right && !prev_right_;
    /* LB+RB 组合键刷新当前分类；单键仍用于切换分类。 */
    bool combo_refresh = in.lb && in.rb;
    bool refresh_edge = combo_refresh && !prev_refresh_;

    if (detail_edge || accept_edge || back_edge || favorite_edge || save_edge || lb_edge || rb_edge ||
        lt_edge || rt_edge || search_edge || settings_edge || lang_edge || quit_edge ||
        up_edge || down_edge || left_edge || right_edge || refresh_edge)
        Invalidate();

    prev_accept_ = in.accept;
    prev_back_ = in.back;
    prev_save_ = in.save;
    prev_lb_ = in.lb;
    prev_rb_ = in.rb;
    prev_lt_ = in.lt;
    prev_rt_ = in.rt;
    prev_search_ = in.search;
    prev_settings_ = in.settings;
    prev_lang_ = in.lang;
    prev_quit_ = in.quit;
    prev_refresh_ = combo_refresh;
    prev_up_ = in.up;
    prev_down_ = in.down;
    prev_left_ = in.left;
    prev_right_ = in.right;

    // The button used to leave the core may still be held on the first frame.
    // Sample it once so only a new press can start another game.
    if (returning_)
    {
        returning_ = false;
        return;
    }

    if (confirm_exit_)
    {
        if (accept_edge)
        {
            ui_audio_.PlaySfx(UI_SFX_CONFIRM);
            exit_ = true;
        }
        else if (back_edge || quit_edge)
        {
            ui_audio_.PlaySfx(UI_SFX_BACK);
            confirm_exit_ = false;
        }
        return;
    }

    if (settings_open_)
    {
        /* 速查卡子页：按 B 或 A 返回设置页，输入绝不穿透到海报墙。 */
        if (guide_open_)
        {
            if (back_edge || accept_edge)
            {
                ui_audio_.PlaySfx(UI_SFX_BACK);
                guide_open_ = false;
            }
            return;
        }

        /* 管理员设置页：输入不穿透到底层海报墙。 */
        if (back_edge)
        {
            ui_audio_.PlaySfx(UI_SFX_BACK);
            settings_open_ = false;
        }
        else if (accept_edge || ((left_edge || right_edge) && (settings_sel_ <= 4 || settings_sel_ == 7)))
        {
            ActivateSettingRow(settings_sel_, left_edge ? -1 : 1);
        }
        else if (up_edge && settings_sel_ > 0)
        {
            settings_sel_ -= 1;
            ui_audio_.PlaySfx(UI_SFX_MOVE);
        }
        else if (down_edge && settings_sel_ < 8)
        {
            settings_sel_ += 1;
            ui_audio_.PlaySfx(UI_SFX_MOVE);
        }
        return;
    }

    if (detail_.open)
    {
        if (back_edge || quit_edge || detail_edge) DetailAction(DT_BACK);
        else if (settings_edge) OpenSettings();
        else if (accept_edge) DetailAction(DT_PLAY);
        else if (favorite_edge) DetailAction(DT_FAV);
        else if (save_edge) DetailAction(DT_QUICK);
        else if (search_edge) DetailAction(DT_NEW_GAME);
        else if (lb_edge || rb_edge) DetailAction(lb_edge ? DT_PREV_TAB : DT_NEXT_TAB);
        else if (lt_edge || rt_edge) DetailAction(lt_edge ? DT_PREV_PAGE : DT_NEXT_PAGE);
        else if (left_edge || right_edge) DetailAction(left_edge ? DT_SLOT_LEFT : DT_SLOT_RIGHT);
        return;
    }
    if (save_panel_)
    {
        /* Y 键存档预览面板：左右选槽，A 读取该槽位（空槽则正常开机），B/Y 关闭。 */
        if (back_edge || save_edge)
        {
            ui_audio_.PlaySfx(UI_SFX_BACK);
            save_panel_ = false;
        }
        else if (accept_edge)
        {
            uint8_t slot = save_slot_exists_[save_sel_] ? (uint8_t)save_sel_ : (uint8_t)0xFF;
            save_panel_ = false;
            TriggerLaunch(slot);
        }
        else if (lb_edge || rb_edge)
        {
            save_sel_ = ((save_sel_ / 3 + (lb_edge ? 3 : 1)) % 4) * 3;
        }
        else if (left_edge && save_sel_ > 0)
        {
            save_sel_ -= 1;
            ui_audio_.PlaySfx(UI_SFX_MOVE);
        }
        else if (right_edge && save_sel_ < 9)
        {
            save_sel_ += 1;
            ui_audio_.PlaySfx(UI_SFX_MOVE);
        }
        return;
    }

    if (search_open_)
    {
        /* PC 端在搜索浮层打开时支持物理键盘直接输入 A-Z / 0-9 / Backspace，
           并屏蔽 WASD / B / X / Y / F 等字母键的菜单快捷键避免打字误触发。 */
        bool pc_typed = false;
#ifndef _XBOX
        const bool pc_upper = search_uppercase_ ^ KeyDown(VK_SHIFT) ^ ((GetKeyState(VK_CAPITAL) & 1) != 0);
        for (int k = 0; k < 26; ++k)
        {
            bool down = KeyDown('A' + k);
            if (down && !prev_search_keys_[k])
            {
                if (search_query_.size() < 24)
                {
                    search_query_.push_back((char)((pc_upper ? 'A' : 'a') + k));
                    RebuildSearchResults();
                    ui_audio_.PlaySfx(UI_SFX_CONFIRM);
                }
                pc_typed = true;
            }
            prev_search_keys_[k] = down;
        }
        for (int k = 0; k < 10; ++k)
        {
            bool down = KeyDown('0' + k);
            if (down && !prev_search_keys_[26 + k])
            {
                if (search_query_.size() < 24)
                {
                    search_query_.push_back((char)('0' + k));
                    RebuildSearchResults();
                    ui_audio_.PlaySfx(UI_SFX_CONFIRM);
                }
                pc_typed = true;
            }
            prev_search_keys_[26 + k] = down;
        }
        {
            bool bs = KeyDown(VK_BACK);
            if (bs && !prev_search_keys_[36])
            {
                if (!search_query_.empty())
                {
                    search_query_.erase(search_query_.size() - 1);
                    RebuildSearchResults();
                    ui_audio_.PlaySfx(UI_SFX_BACK);
                }
                pc_typed = true;
            }
            prev_search_keys_[36] = bs;
        }
        if (pc_typed)
            return;
        /* PC 上无手柄时屏蔽字母键映射的方向/动作，只保留方向键/回车/Esc。 */
        if (!connected)
        {
            if (KeyDown('W') || KeyDown('S') || KeyDown('A') || KeyDown('D'))
            {
                up_edge = KeyDown(VK_UP) && !prev_up_;
                down_edge = KeyDown(VK_DOWN) && !prev_down_;
                left_edge = KeyDown(VK_LEFT) && !prev_left_;
                right_edge = KeyDown(VK_RIGHT) && !prev_right_;
            }
            if (KeyDown('B')) back_edge = false;
            if (KeyDown('X')) favorite_edge = false;
            if (KeyDown('Y')) save_edge = false;
            if (KeyDown('Q')) lb_edge = false;
            if (KeyDown('E')) rb_edge = false;
        }
#endif
        if (quit_edge || (back_edge && !search_in_results_))
        {
            ui_audio_.PlaySfx(UI_SFX_BACK);
            search_open_ = false;
            return;
        }
        if (back_edge && search_in_results_)
        {
            ui_audio_.PlaySfx(UI_SFX_BACK);
            search_in_results_ = false;
            return;
        }
        if (save_edge || rt_edge) /* Y / RT：向后循环切换全平台与各有游戏的平台 */
        {
            ui_audio_.PlaySfx(UI_SFX_CONFIRM);
            StepSearchScope(1);
            return;
        }
        if (lt_edge) /* LT：向前循环切换搜索平台范围 */
        {
            ui_audio_.PlaySfx(UI_SFX_CONFIRM);
            StepSearchScope(-1);
            return;
        }
        if (favorite_edge && !search_in_results_) /* X：快速退格 */
        {
            if (!search_query_.empty())
            {
                search_query_.erase(search_query_.size() - 1);
                RebuildSearchResults();
                ui_audio_.PlaySfx(UI_SFX_BACK);
            }
            return;
        }
        if (search_in_results_)
        {
            const int n = (int)search_results_.size();
            if (n <= 0)
            {
                search_in_results_ = false;
                return;
            }
            if (left_edge)
            {
                ui_audio_.PlaySfx(UI_SFX_MOVE);
                search_in_results_ = false;
            }
            else if (up_edge && search_res_idx_ > 0)
            {
                search_res_idx_ -= 1;
                ui_audio_.PlaySfx(UI_SFX_MOVE);
            }
            else if (down_edge && search_res_idx_ + 1 < n)
            {
                search_res_idx_ += 1;
                ui_audio_.PlaySfx(UI_SFX_MOVE);
            }
            else if (lb_edge)
            {
                search_res_idx_ -= 7;
                if (search_res_idx_ < 0) search_res_idx_ = 0;
                ui_audio_.PlaySfx(UI_SFX_MOVE);
            }
            else if (rb_edge)
            {
                search_res_idx_ += 7;
                if (search_res_idx_ >= n) search_res_idx_ = n - 1;
                ui_audio_.PlaySfx(UI_SFX_MOVE);
            }
            else if (accept_edge)
            {
                const SearchMatch chosen = search_results_[search_res_idx_];
                LocateSearchMatch(chosen);
            }
            return;
        }

        /* 左侧 1-0 + 26 键 QWERTY 软键盘（0..35）+ 底排 3 个操作键（36=退格, 37=清空, 38=范围）。 */
        if (rb_edge && !search_results_.empty())
        {
            ui_audio_.PlaySfx(UI_SFX_MOVE);
            search_in_results_ = true;
            return;
        }
        if (left_edge)
        {
            SearchKeyRect cur = GetSearchKeyRect(search_kb_idx_);
            if (search_kb_idx_ > kSearchKbRowStart[cur.row])
            {
                search_kb_idx_ -= 1;
                ui_audio_.PlaySfx(UI_SFX_MOVE);
            }
        }
        else if (right_edge)
        {
            SearchKeyRect cur = GetSearchKeyRect(search_kb_idx_);
            if (search_kb_idx_ + 1 < kSearchKbRowStart[cur.row + 1])
            {
                search_kb_idx_ += 1;
                ui_audio_.PlaySfx(UI_SFX_MOVE);
            }
            else if (!search_results_.empty())
            {
                search_in_results_ = true;
                ui_audio_.PlaySfx(UI_SFX_MOVE);
            }
        }
        else if (up_edge)
        {
            int next = MoveSearchKbVertical(search_kb_idx_, -1);
            if (next != search_kb_idx_)
            {
                search_kb_idx_ = next;
                ui_audio_.PlaySfx(UI_SFX_MOVE);
            }
        }
        else if (down_edge)
        {
            int next = MoveSearchKbVertical(search_kb_idx_, 1);
            if (next != search_kb_idx_)
            {
                search_kb_idx_ = next;
                ui_audio_.PlaySfx(UI_SFX_MOVE);
            }
        }
        else if (accept_edge)
        {
            ActivateSearchKey(search_kb_idx_);
        }
        return;
    }

    if (quit_edge)
    {
        exit_ = true;
        return;
    }

    if (filter_row_ >= 0)
    {
        if (accept_edge)
        {
            category_ = sidebar_sel_;
            filters_[Platform().sys].fields = draft_;
            filter_row_ = -1;
            ReloadCategory();
            in_sidebar_ = roms_->empty();
        }
        else if (back_edge || quit_edge) filter_row_ = -1;
        else if (favorite_edge) { draft_.resetFilters(); draft_.onlyParents = false; }
        else
        {
            int dx = in.left ? -1 : (in.right ? 1 : 0);
            int dy = dx ? 0 : (in.up ? -1 : (in.down ? 1 : 0));
            DirEvent event = dir_repeater_.Update(dx, dy, connected ? DIR_GAMEPAD : DIR_KEYBOARD, now);
            if (!event.active) return;
            Invalidate();
            filter_row_ = (filter_row_ + event.dy + 4) % 4;
            if (event.dx && filter_row_ == 3) draft_.onlyParents = !draft_.onlyParents;
            else if (event.dx)
            {
                int* positions[] = { &draft_.posManufacturer, &draft_.posYear, &draft_.posSystem };
                int counts[] = { (int)draft_.manufacturers.size(), (int)draft_.years.size(), (int)draft_.systems.size() };
                int& pos = *positions[filter_row_];
                int total = counts[filter_row_] + 1;
                pos = (pos + 1 + event.dx + total) % total - 1;
            }
        }
        return;
    }
    if (favorite_edge && in_sidebar_ && sidebar_sel_ >= 0 && sidebar_sel_ < kPlatformCount &&
        ArcadeFilter::Supports(kPlatforms[sidebar_sel_].sys))
    {
        SystemKey sys = kPlatforms[sidebar_sel_].sys;
        Library(sys);
        if (filters_[sys].metadata.empty())
        {
            toast_ = T("未匹配街机资料，请检查 ROM 短名和索引", "No arcade metadata. Check ROM names and index.");
            toast_timer_ = 3.0f;
            return;
        }
        draft_ = filters_[sys].fields;
        filter_row_ = 0;
        dir_repeater_.Reset();
        return;
    }
    if (settings_edge)
    {
        ui_audio_.PlaySfx(UI_SFX_CONFIRM);
        OpenSettings();
        return;
    }

    if (search_edge)
    {
        ui_audio_.PlaySfx(UI_SFX_CONFIRM);
        OpenSearchOverlay();
        return;
    }

    if (!in_sidebar_ && (lt_edge || rt_edge) && page_count_ > 1)
    {
        int step = (page_count_ >= 6) ? 5 : 1;
        int target_page = page_ + (rt_edge ? step : -step);
        if (target_page < 0) target_page = 0;
        if (target_page >= page_count_) target_page = page_count_ - 1;
        if (target_page != page_)
        {
            page_ = target_page;
            focus_ = 0;
            BuildPage();
            ui_audio_.PlaySfx(UI_SFX_MOVE);
            char pbuf[48];
            _snprintf(pbuf, sizeof(pbuf) - 1, T("第 %d / %d 页", "Page %d / %d"),
                      page_ + 1, page_count_);
            pbuf[sizeof(pbuf) - 1] = '\0';
            toast_ = pbuf;
            toast_timer_ = 1.0f;
        }
        return;
    }

    if (lang_edge)
    {
        ui_audio_.PlaySfx(UI_SFX_CONFIRM);
        language_ = (language_ == 0) ? 1 : 0;
        BuildPage();
        SaveConfig();
        toast_ = T("语言：简体中文", "Language: English");
        toast_timer_ = 1.6f;
    }

    int dx = in.left ? -1 : (in.right ? 1 : 0);
    int dy = dx ? 0 : (in.up ? -1 : (in.down ? 1 : 0));
    DirSource source = connected ? DIR_GAMEPAD : DIR_KEYBOARD;
    // 肩键优先。重新计时并消费仍按住的方向，避免翻页后立即多走一步。
    const bool jump_sidebar = in_sidebar_ && (lt_edge || rt_edge);
    if (lb_edge || rb_edge || jump_sidebar)
        dir_repeater_.Reset();
    DirEvent ev = dir_repeater_.Update(dx, dy, source, now);
    if (ev.active) Invalidate();

    if (refresh_edge)
    {
        ui_audio_.PlaySfx(UI_SFX_CONFIRM);
        RefreshLibrary();
        char toast_buf[96];
        _snprintf(toast_buf, sizeof(toast_buf) - 1,
                  T("已刷新：%d 个游戏", "Refreshed: %d games"), (int)roms_->size());
        toast_buf[sizeof(toast_buf) - 1] = '\0';
        toast_ = toast_buf;
        toast_timer_ = 1.6f;
        return;
    }
    if (lb_edge || rb_edge)
    {
        StepCategory(lb_edge ? -1 : 1);
        return;
    }
    if (jump_sidebar)
    {
        const int target = lt_edge ? kSidebarSearch : kCategoryCount;
        if (sidebar_sel_ != target)
        {
            sidebar_sel_ = target;
            ui_audio_.PlaySfx(UI_SFX_MOVE);
        }
        return;
    }

    if (ev.active)
    {
        if (input_log_)
            printf("[input-log] t=%lu dx=%d dy=%d source=%d\n",
                   ev.time_ms, ev.dx, ev.dy, (int)ev.source);
        int prev_focus = focus_;
        int prev_page = page_;
        int prev_sidebar_sel = sidebar_sel_;
        bool prev_in_sidebar = in_sidebar_;
        MoveFocus(ev.dx, ev.dy);
        if (focus_ != prev_focus || page_ != prev_page ||
            sidebar_sel_ != prev_sidebar_sel || in_sidebar_ != prev_in_sidebar)
            ui_audio_.PlaySfx(UI_SFX_MOVE);
    }

    if (in_sidebar_)
    {
        if (accept_edge)
        {
            ui_audio_.PlaySfx(UI_SFX_CONFIRM);
            if (sidebar_sel_ == kSidebarSearch)
            {
                OpenSearchOverlay();
            }
            else if (sidebar_sel_ < kCategoryCount)
            {
                /* A 确认：切换到侧栏光标所选分类并进入卡片区。 */
                category_ = sidebar_sel_;
                page_ = 0;
                focus_ = 0;
                in_sidebar_ = false;
                ReloadCategory();
            }
            else
            {
                /* Xbox 入口：打开管理员设置页。 */
                OpenSettings();
            }
        }
        else if (back_edge)
        {
            ui_audio_.PlaySfx(UI_SFX_BACK);
            confirm_exit_ = true;
            toast_timer_ = 0.0f;
        }
    }
    else
    {
        if (detail_edge)
            OpenDetails();
        else if (accept_edge)
            SelectGame();
        else if (favorite_edge)
            ToggleFavorite();
        else if (save_edge)
        {
            if (FocusedCard().has_rom)
                ui_audio_.PlaySfx(UI_SFX_CONFIRM);
            OpenSavePanel();
        }
        else if (back_edge)
        {
            ui_audio_.PlaySfx(UI_SFX_BACK);
            if (!active_zip_.full_path.empty()) { LeaveZip(); return; }
            in_sidebar_ = true;
            sidebar_sel_ = category_;
        }
    }
}

#ifndef _XBOX
bool PosterWall::TestLibrary()
{
    int sms_category = 0;
    while (sms_category < kPlatformCount && kPlatforms[sms_category].sys != SYS_SMS) ++sms_category;
    SetCategory(sms_category);
    if (roms_->size() != 1 || !FocusedCard().folder || indexed_[SYS_SMS]) return false;
    InputSnapshot idle, a, b, x, y;
    a.accept = b.back = x.favorite = y.save = true;
    HandleInput(a, true, 10);
    if (roms_->size() != 2 || !FocusedCard().folder || indexed_[SYS_SMS]) return false;
    HandleInput(x, true, 20);
    HandleInput(y, true, 30);
    if (save_panel_ || !favorites_[SYS_SMS].empty()) return false;
    focus_ = 1;
    HandleInput(a, true, 40);
    if (zip_prefix_ != "b/" || !FocusedCard().folder) return false;
    HandleInput(idle, true, 41);
    HandleInput(a, true, 42);
    if (zip_prefix_ != "b/sub/" || !FocusedCard().has_rom || FocusedCard().title != "same") return false;
    const std::string chosen = FocusedCard().full_path;
    InputSnapshot info, rb, rt, left;
    info.details = rb.rb = rt.rt = left.left = true;
    HandleInput(info,true,43);
    if (!detail_.open || detail_.tab || detail_.latest!=-1) return false;
    HandleInput(rb,true,44);
    HandleInput(y,true,45);
    if (detail_.tab!=1 || detail_.filter!=1) return false;
    HandleInput(rb,true,46);
    HandleInput(left,true,47);
    if (detail_.tab!=2 || save_sel_!=9) return false;
    HandleInput(rt,true,48);
    if (save_sel_) return false;
    HandleInput(b,true,49);
    if (detail_.open || FocusedCard().full_path!=chosen) return false;
    HandleInput(idle,true,49);
    RefreshLibrary();
    if (FocusedCard().full_path != chosen || indexed_[SYS_SMS]) return false;
    HandleInput(b, true, 50);
    if (zip_prefix_ != "b/" || !FocusedCard().folder) return false;
    HandleInput(idle, true, 51);
    HandleInput(b, true, 52);
    if (!zip_prefix_.empty() || focus_ != 1 || !FocusedCard().folder) return false;
    HandleInput(idle, true, 60);
    HandleInput(b, true, 70);
    if (!active_zip_.full_path.empty() || in_sidebar_ || !FocusedCard().folder) return false;
    HandleInput(idle, true, 80);
    const std::vector<RomEntry>& sms = Library(SYS_SMS);
    if (sms.size() != 2 || sms[0].short_name == sms[1].short_name) return false;
    for (size_t i = 0; i < sms.size(); ++i)
    {
        const RomEntry& item = sms[i];
        std::string file = ExtractCollection(CoreIdentity::ResolveWritableDataDir(app_dir_), SYS_SMS, item);
        if (file.empty()) return false;
        FILE* fp = fopen(file.c_str(), "rb");
        if (!fp) return false;
        int value = fgetc(fp);
        fclose(fp);
        if (item.full_path == chosen)
        {
            LaunchContext ctx;
            LaunchContext_Init(&ctx);
            ctx.last_category_idx = sms_category;
            if (file.size() >= sizeof(ctx.rom_path)) return false;
            strcpy(ctx.rom_path, file.c_str());
            ApplyReturnContext(ctx);
            if (zip_prefix_ != "b/sub/" || FocusedCard().full_path != chosen || FileExists(file)) return false;
            HandleInput(idle, true, 90);
            ToggleFavorite();
            if (favorites_[SYS_SMS].size() != 1) return false;
            SetCategory(kCatFavorites);
            if (FocusedCard().full_path != chosen) return false;
            ToggleFavorite();
            SetCategory(sms_category);
        }
        else remove(file.c_str());
        if (value != (item.full_path == chosen ? 0x18 : item.zip_member[0])) return false;
    }
    search_query_ = "SAME";
    search_scope_ = sms_category;
    RebuildSearchResults();
    if (search_results_.size() != 2 || search_results_[0].full_path == search_results_[1].full_path) return false;
    /* 搜索结果按 A 定位到 ZIP 合集子目录内的具体游戏（不直接启动），且立即可按 X 收藏。 */
    {
        int chosen_idx = -1;
        for (size_t i = 0; i < search_results_.size(); ++i)
        {
            if (search_results_[i].full_path == chosen) { chosen_idx = (int)i; break; }
        }
        if (chosen_idx < 0) return false;
        SetCategory(kCatFavorites);
        search_open_ = true;
        search_in_results_ = true;
        search_res_idx_ = chosen_idx;
        HandleInput(idle, true, 92);
        HandleInput(a, true, 94);
        if (search_open_ || in_sidebar_ || category_ != sms_category ||
            zip_prefix_ != "b/sub/" || FocusedCard().full_path != chosen)
            return false;
        HandleInput(idle, true, 96);
        HandleInput(x, true, 98);
        if (favorites_[SYS_SMS].size() != 1 || !FocusedCard().favorite) return false;
        HandleInput(idle, true, 99);
        HandleInput(x, true, 100);
        if (!favorites_[SYS_SMS].empty()) return false;
    }
    search_scope_ = -1;
    search_query_.clear();
    int gg_category = 0;
    while (gg_category < kPlatformCount && kPlatforms[gg_category].sys != SYS_GG) ++gg_category;
    SetCategory(gg_category);
    if (!FocusedCard().folder || !Library(SYS_GG).empty()) return false;
    TriggerLaunch();
    if (!active_zip_.full_path.empty() || toast_timer_ <= 0) return false;
    SetCategory(sms_category);
    TriggerLaunch();
    focus_ = 1;
    TriggerLaunch();
    if (zip_prefix_ != "b/" || !FocusedCard().folder) return false;
    TriggerLaunch();
    if (FocusedCard().full_path != chosen) return false;
    char test[2] = {0};
    if (GetEnvironmentVariableA("LIANGJH_LIBRARY_TEST", test, sizeof(test)) == 1 && test[0] == '1')
    {
        TriggerLaunch();
        if (!returning_ || FocusedCard().full_path != chosen || !FileExists("core-test.txt")) return false;
        HandleInput(idle, true, 100);
        SetCategory(kCatRecent);
        if (FocusedCard().full_path != chosen) return false;
    }
    const SystemKey extra[] = { SYS_PCE, SYS_SGX, SYS_NGP, SYS_N64 };
    for (int n = 0; n < 4; ++n)
    {
        const std::vector<RomEntry>& root = RootLibrary(extra[n]);
        if (root.size() != 1 || !IsCollection(extra[n], root[0]) || Library(extra[n]).size() != 1) return false;
    }
    if (Library(SYS_SEGACD).size() != 1 || Library(SYS_PCECD).size() != 1) return false;
    for (int c = 0; c < kPlatformCount; ++c)
    {
        SystemKey sys = kPlatforms[c].sys;
        if (!ArcadeFilter::Supports(sys)) continue;
        if (Library(sys).size() != 3) return false;
        in_sidebar_ = true;
        sidebar_sel_ = c;
        InputSnapshot idle, x, down, right, a;
        x.favorite = down.down = right.right = a.accept = true;
        HandleInput(idle, true, 0);
        HandleInput(x, true, 10);
        if (filter_row_ != 0) return false;
        for (int i = 0; i < 4; ++i)
        {
            HandleInput(idle, true, 20 + i*50);
            HandleInput(right, true, 30 + i*50);
            if (i != 3) HandleInput(down, true, 40 + i*50);
        }
        if (!draft_.onlyParents || draft_.shouldInclude()) return false;
        HandleInput(a, true, 250);
        if (roms_->size() != 1 || (*roms_)[0].short_name != "sf2") return false;
        /* 街机筛选隐藏子集时，全平台搜索子集 sf2j 按 A 应自动清筛并定位到 sf2j。 */
        search_open_ = true;
        search_scope_ = -1;
        search_query_ = "sf2j";
        RebuildSearchResults();
        int sf2j_idx = -1;
        for (size_t m = 0; m < search_results_.size(); ++m)
        {
            if (search_results_[m].sys == sys && search_results_[m].short_name == "sf2j")
            {
                sf2j_idx = (int)m;
                break;
            }
        }
        if (sf2j_idx < 0) return false;
        search_in_results_ = true;
        search_res_idx_ = sf2j_idx;
        HandleInput(idle, true, 252);
        HandleInput(a, true, 254);
        if (search_open_ || in_sidebar_ || category_ != c ||
            filters_[sys].Active() || FocusedCard().short_name != "sf2j")
            return false;
        search_query_.clear();
        in_sidebar_ = true;
        HandleInput(x, true, 260);
        HandleInput(idle, true, 270);
        HandleInput(x, true, 280);
        HandleInput(a, true, 290);
        if (roms_->size() != 3) return false;
    }
    SetCategory(sms_category);
    TriggerLaunch();
    return FocusedCard().folder && roms_->size() == 2;
}

bool PosterWall::TestSidebar()
{
    // 全平台模式验证完整 21 项侧栏滚动与边界行为。
    hide_empty_platforms_ = 0;
    RebuildVisibleCategories();
    // Exercise the same input edges and repeat timing as a physical controller.
    InputSnapshot idle, left, up, down, lb, rb, confirm;
    left.left = up.up = down.down = lb.lb = rb.rb = confirm.accept = true;
    HandleInput(idle, true, 0);
    HandleInput(left, true, 10);
    HandleInput(rb, true, 20);
    if (!in_sidebar_ || sidebar_sel_ != kSidebarRows || category_ != 0) return false;
    HandleInput(down, true, 30);
    if (sidebar_sel_ != kSidebarRows + 1) return false;
    InputSnapshot held = lb;
    held.down = true;
    HandleInput(held, true, 400);
    HandleInput(down, true, 410);
    if (!in_sidebar_ || sidebar_sel_ != 1) return false;
    HandleInput(up, true, 420);
    HandleInput(lb, true, 430);
    if (sidebar_sel_ != 0) return false;
    HandleInput(rb, true, 440);
    HandleInput(up, true, 450);
    InputSnapshot refresh = lb;
    refresh.rb = true;
    HandleInput(refresh, true, 460);
    if (!in_sidebar_ || sidebar_sel_ != kSidebarRows - 1 || category_ != 0) return false;
    HandleInput(confirm, true, 470);
    if (in_sidebar_ || category_ != kSidebarRows - 1) return false;
    HandleInput(rb, true, 480);
    if (in_sidebar_ || category_ != kSidebarRows) return false;
    HandleInput(left, true, 490);
    if (!in_sidebar_ || sidebar_sel_ != category_) return false;
    InputSnapshot settings, cancel, lt, rt;
    settings.settings = cancel.back = lt.lt = rt.rt = true;
    HandleInput(settings, true, 500);
    if (!settings_open_) return false;
    HandleInput(cancel, true, 510);
    if (settings_open_ || !in_sidebar_ || sidebar_sel_ != category_) return false;
    HandleInput(rt, true, 520);
    if (sidebar_sel_ != kCategoryCount || settings_open_) return false;
    HandleInput(down, true, 530);
    if (sidebar_sel_ != kSidebarSearch) return false;
    HandleInput(up, true, 540);
    if (sidebar_sel_ != kCategoryCount) return false;
    HandleInput(confirm, true, 550);
    if (!settings_open_) return false;
    HandleInput(cancel, true, 560);
    HandleInput(lt, true, 570);
    if (sidebar_sel_ != kSidebarSearch || search_open_) return false;
    InputSnapshot right;
    right.right = true;
    HandleInput(right, true, 580);
    HandleInput(settings, false, 590);
    if (!settings_open_ || in_sidebar_) return false;
    HandleInput(cancel, false, 600);
    if (settings_open_ || in_sidebar_ || category_ != kSidebarRows) return false;
    HandleInput(left, true, 610);
    HandleInput(rt, true, 620);
    return in_sidebar_ && sidebar_sel_ == kCategoryCount;
}
#endif

void PosterWall::TriggerLaunch(uint8_t auto_load_slot)
{
    const DisplayCard& card = FocusedCard();
    if (!card.folder && !card.has_rom) return;
    const RomEntry& entry = (*roms_)[page_ * 8 + focus_];
    if (card.folder)
    {
        bool opened = entry.ext == "/" ? BrowseZip(active_zip_, entry.zip_member, "")
                                        : BrowseZip(entry, "", "");
        ui_audio_.PlaySfx(opened ? UI_SFX_CONFIRM : UI_SFX_BACK);
        return;
    }
    LaunchRom(card.sys, card.full_path, auto_load_slot, entry.zip_member.empty() ? NULL : &entry);
}

void PosterWall::LaunchRom(SystemKey launch_sys, const std::string& launch_path,
                           uint8_t auto_load_slot, const RomEntry* member)
{
    const bool bios = launch_sys == SYS_PSX && launch_path == "@bios-only";
    std::string resolved = launch_path;
    std::string cache_root;
    const size_t marker = launch_path.find('|');
    if (marker != std::string::npos)
    {
        if (!member)
        {
            const std::vector<RomEntry>& list = Library(launch_sys);
            size_t i = 0;
            while (i < list.size() && list[i].full_path != launch_path) ++i;
            if (i == list.size() || list[i].zip_member.empty()) return;
            member = &list[i];
        }
        cache_root = CoreIdentity::ResolveWritableDataDir(app_dir_);
        resolved = CollectionFile(cache_root, launch_sys, *member);
    }
    FILE* rom_file = bios ? NULL : fopen(launch_path.substr(0, marker).c_str(), "rb");
    if (!bios && !rom_file)
    {
        ui_audio_.PlaySfx(UI_SFX_BACK);
        toast_ = T("启动失败：ROM 不存在", "Launch failed: ROM missing");
        toast_timer_ = 2.0f;
        LJLog(LOG_LEVEL_ERROR, "rom missing", "%s", launch_path.c_str());
        return;
    }

    if (rom_file) fclose(rom_file);
    const char* core_name = PlatformForSys(launch_sys).core_key;

    LaunchContext ctx;
    LaunchContext_Init(&ctx);
    if (resolved.size() >= sizeof(ctx.rom_path))
    {
        toast_ = T("游戏路径太长，请缩短文件名", "Game path too long. Shorten the name.");
        toast_timer_ = 3.0f;
        return;
    }
    ctx.mode = MODE_LAUNCH_GAME;
    strncpy(ctx.rom_path, resolved.c_str(), sizeof(ctx.rom_path) - 1);
    ctx.rom_path[sizeof(ctx.rom_path) - 1] = '\0';
    strncpy(ctx.lang_code, (language_ == 0) ? "zh_CN" : "en_US", sizeof(ctx.lang_code) - 1);
    ctx.lang_code[sizeof(ctx.lang_code) - 1] = '\0';
    ctx.aspect_ratio = (uint8_t)NormalizeAspectRatioMode(aspect_ratio_);
    ctx.scanlines_enabled = (scanlines_enabled_ == 1) ? 1 : 0;
    if (!shader_id_.empty())
    {
        strncpy(ctx.shader_id, shader_id_.c_str(), sizeof(ctx.shader_id) - 1);
        ctx.shader_id[sizeof(ctx.shader_id) - 1] = '\0';
    }
    ctx.auto_load_slot = auto_load_slot;
    if (!bios)
        strncpy(ctx.stats_platform, PlatformForSys(launch_sys).sys_dir, sizeof(ctx.stats_platform)-1);
    if (detail_.open) ctx.detail_return = (uint8_t)(detail_.tab + 1);
    ctx.last_category_idx = category_;
    ctx.last_game_page = page_;
    ctx.last_game_slot = focus_;

    std::string core_path;
#ifdef _XBOX
    core_path = std::string("game:\\") + core_name + ".xex";
#else
    core_path = app_dir_ + core_name + ".exe";
#endif
    FILE* core_file = fopen(core_path.c_str(), "rb");
    if (!core_file)
    {
        ui_audio_.PlaySfx(UI_SFX_BACK);
        toast_ = T("启动失败：核心不存在", "Launch failed: core missing");
        toast_timer_ = 2.0f;
        LJLog(LOG_LEVEL_ERROR, "core missing", "%s", core_path.c_str());
        return;
    }
    fclose(core_file);
    if (member && ExtractCollection(cache_root, launch_sys, *member) != resolved)
    {
        toast_ = T("合集解压失败，请检查文件和可用空间", "Could not extract game. Check ZIP and free space.");
        toast_timer_ = 3.0f;
        return;
    }

    if (ui_sound_enabled_ != 0 && !headless_audio_)
    {
        ui_audio_.PlaySfx(UI_SFX_CONFIRM);
    }
    ui_audio_.Pause(true);

    /* 在启动核心前停掉待执行的封面预取并持久化最近游玩记录，确保双端切换稳定。 */
    cover_cache_.CancelPendingAsync();
    if (!bios) RecordRecent(launch_sys, launch_path);
    SaveConfig();

    bool ok = PlatformLauncher::LaunchGame(core_path.c_str(), ctx, true);
    if (marker != std::string::npos) remove(resolved.c_str());
#ifdef _XBOX
    if (!ok)
        ui_audio_.Pause(false);
#else
    ui_audio_.Pause(false);
#endif
    if (diagnostics_)
        printf("[dump-launch] core=%s rom=%s lang=%s ok=%d\n",
               core_path.c_str(), launch_path.c_str(),
               (language_ == 0) ? "zh_CN" : "en_US", ok ? 1 : 0);

#ifndef _XBOX
    if (ok)
    {
        /* Windows 端 wait_exit：阻塞等待期间输入无响应，连按回车不会重复启动（多实例修复）。
         * 核心退出后读回跳上下文，恢复海报墙焦点（对应 Xbox 端 XGetLaunchData 闭环）。 */
        LaunchContext return_ctx;
        if (PlatformLauncher::ReadLaunchContext(&return_ctx) &&
            return_ctx.mode == MODE_RETURN_MENU)
        {
            toast_ = T("已从游戏返回", "Returned from game");
            toast_timer_ = 2.0f;
            ApplyReturnContext(return_ctx);
        }
        else
        {
            SchedulePageCovers();
            // Closing the Windows core window can persist stats without a return context.
            if (detail_.open) OpenDetails(detail_.tab);
            toast_ = T("游戏已退出", "Game exited");
            toast_timer_ = 2.0f;
        }
        return;
    }
#else
    if (ok)
    {
        /* Xbox：XLaunchNewImage 成功后本进程即被系统替换，无需后续 UI 状态。 */
        return;
    }
#endif

    SchedulePageCovers();
    toast_ = T("启动失败", "Launch FAILED");
    toast_timer_ = 2.0f;
}

void PosterWall::LaunchFocusedGame()
{
    TriggerLaunch();
}

void PosterWall::DumpRoms()
{
    for (int c = 0; c < kPlatformCount; ++c)
    {
        const SystemPlatformSpec& spec = kPlatforms[c];
        const std::vector<RomEntry>& roms = Library(spec.sys);
        for (size_t i = 0; i < roms.size(); ++i)
        {
            OfflineTitle title;
            bool hit = OfflineIndex::Instance().Resolve(roms[i], &title);
            printf("SYSTEM=%s PATH=%s SHORT=%s CRC=%08lX HIT=%d TITLE_ZH=%s TITLE_EN=%s\n",
                   spec.sys_dir, roms[i].full_path.c_str(), roms[i].short_name.c_str(),
                   roms[i].crc32, hit ? 1 : 0,
                   hit ? title.title_zh.c_str() : "",
                   hit ? title.title_en.c_str() : "");
        }
    }
}

void PosterWall::DumpCache()
{
    unsigned placeholders = 0, saves = 0;
    for (int i = 0; i <= SYS_COUNT; ++i) if (placeholder_[i]) ++placeholders;
    for (size_t i = 0; i < cards_.size(); ++i) if (cards_[i].has_save) ++saves;
    printf("[wall] placeholders=%u scans=%u probes=%u saves=%u\n",
           placeholders, state_scans_, state_probes_, saves);
    CacheStats stats = cover_cache_.Stats();
    unsigned bound = 0, pending = 0;
    for (size_t i = 0; i < cards_.size(); ++i)
    {
        if (cards_[i].cover.texture) ++bound;
        if (cards_[i].cover_pending) ++pending;
    }
    printf("[covers] async=%d bound=%u pending=%u ready_peak=%u uploads_peak=%u "
           "stale=%u retries=%u budget_stops=%u pump_max_ms=%.3f\n",
           cover_cache_.IsAsyncEnabled() ? 1 : 0, bound, pending, stats.peak_ready,
           stats.peak_uploads, stats.stale, stats.fallbacks, stats.budget_stops, stats.peak_pump_ms);
    printf("[dump-cache] entries=%d hit=%ld miss=%ld created=%ld released=%ld\n",
           stats.entries, stats.hit, stats.miss, stats.created, stats.released);
}

void PosterWall::RenderHeader(D3D9Canvas& canvas)
{
    const SystemPlatformSpec& spec = Platform();
    const char* header_title = category_ == kCatFavorites ? T("我的收藏", "Favorites") : IsRecentCategory()
        ? T("最近游玩", "Recently Played")
        : T(spec.header_zh, spec.header_en);

    std::string heading(header_title);
    if (!active_zip_.full_path.empty())
    {
        std::string label = active_zip_.user_title.empty() ? active_zip_.display_name : active_zip_.user_title;
        heading = std::string(spec.name_en) + "   /   " + label;
        if (!zip_prefix_.empty()) heading += "   /   " + SanitizeToUtf8(zip_prefix_.substr(0, zip_prefix_.size()-1));
        heading = TextTruncateByWidth(heading, 2640);
    }
    if (category_ < kPlatformCount && filters_[spec.sys].Active())
    {
        const GameDataFields& f = filters_[spec.sys].fields;
        std::string summary;
        if (f.posManufacturer >= 0 && f.posManufacturer < (int)f.manufacturers.size())
            summary += (summary.empty() ? "" : " / ") + f.manufacturers[f.posManufacturer];
        if (f.posYear >= 0 && f.posYear < (int)f.years.size())
            summary += (summary.empty() ? "" : " / ") + f.years[f.posYear];
        if (f.posSystem >= 0 && f.posSystem < (int)f.systems.size())
            summary += (summary.empty() ? "" : " / ") + f.systems[f.posSystem];
        if (f.onlyParents)
            summary += (summary.empty() ? "" : " / ") + std::string(T("仅父集", "Parents"));
        if (summary.empty())
            summary = T("已筛选", "Filtered");
        heading += "   ·   " + summary;
        heading = TextTruncateByWidth(heading, 2640);
    }
    RECT left_rect = { (LONG)kGridX, 9, (LONG)(kScreenW - 360.0f), 39 };
    canvas.DrawText(24, heading.c_str(), left_rect, kColorText,
                    DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    char right_buf[96];
    _snprintf(right_buf, sizeof(right_buf) - 1,
              (!active_zip_.full_path.empty() || (category_ < kPlatformCount && has_collections_[spec.sys])) ? T("共 %d 项  ·  第 %d/%d 页", "%d Items  ·  Page %d/%d") :
              T("共 %d 款  ·  第 %d/%d 页", "%d Games  ·  Page %d/%d"),
              (int)roms_->size(), page_ + 1, page_count_);
    right_buf[sizeof(right_buf) - 1] = '\0';
    RECT right_rect = { (LONG)(kScreenW - 420.0f), 9, (LONG)(kScreenW - 28.0f), 39 };
    canvas.DrawText(20, right_buf, right_rect, kColorTextMuted,
                    DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
}

void PosterWall::RenderSidebar(D3D9Canvas& canvas)
{
    canvas.FillRoundedRect(0.0f, 0.0f, kSidebarW, kScreenH, 0.0f, kColorSidebar);
    canvas.FillRoundedRect(kSidebarW - 1.0f, 0.0f, 1.0f, kScreenH, 0.0f,
                           D3DCOLOR_XRGB(0xE5, 0xE2, 0xDC));

    /* 高亮对象：清晰区分“当前已打开分类（白底 + 左侧绿条）”与“侧栏光标焦点（绿描边 + 柔光）”。
     * 侧栏最多显示 5 行，超出部分通过右侧 scrollbar 滚动展示；底部设置入口不参与滚动。 */
    int highlight = in_sidebar_ ? sidebar_sel_ : category_;
    const int vis_count = (int)visible_categories_.size();
    const int rows = kSidebarRows;
    const float top_y = kSearchY + kSearchH + 32.0f;
    const float item_h = 76.0f;
    const float item_gap = 24.0f;
    const float item_step = item_h + item_gap;
    const float list_h = rows * item_h + (rows - 1) * item_gap;
    const float pill_x = kSidebarInset;
    const float pill_w = kSidebarW - pill_x * 2.0f; /* 188x76 (2.47:1)，侧栏内左右对称居中 */

    const bool searching = (in_sidebar_ && sidebar_sel_ == kSidebarSearch);
    const D3DCOLOR ink = searching ? kColorCard : kColorFocus;
    canvas.FillRoundedRect(pill_x, kSearchY, pill_w, kSearchH, 28.0f,
                           searching ? kColorFocus : kColorCard);
    if (!searching)
        canvas.DrawRoundedRectOutline(pill_x, kSearchY, pill_w, kSearchH, 28.0f,
                                      1.5f, D3DCOLOR_XRGB(0xB6, 0xC9, 0xB4));
    const float cx = pill_x + 30.0f, cy = kSearchY + 25.0f;
    canvas.DrawRoundedRectOutline(cx - 9, cy - 9, 18, 18, 9, 3, ink);
    canvas.FillTriangle(cx + 5, cy + 8, cx + 8, cy + 5, cx + 16, cy + 13, ink);
    canvas.FillTriangle(cx + 5, cy + 8, cx + 16, cy + 13, cx + 13, cy + 16, ink);
    RECT search_rect = { (LONG)(pill_x + 54), (LONG)kSearchY,
                         (LONG)(pill_x + pill_w - 8), (LONG)(kSearchY + kSearchH) };
    canvas.DrawText(24, T("搜索游戏", "Search"), search_rect,
                    searching ? kColorCard : kColorText, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    int anchor = 0;
    if (searching) anchor = 0;
    else if (highlight >= kCategoryCount) anchor = vis_count > 0 ? vis_count - 1 : 0;
    else
    {
        anchor = VisibleCategoryIndex(highlight);
        if (anchor < 0) anchor = 0;
    }
    if (anchor < sidebar_first_) sidebar_first_ = anchor;
    if (anchor >= sidebar_first_ + rows) sidebar_first_ = anchor - rows + 1;
    int max_first = vis_count - rows;
    if (max_first < 0) max_first = 0;
    if (sidebar_first_ > max_first) sidebar_first_ = max_first;
    if (sidebar_first_ < 0) sidebar_first_ = 0;

    if (vis_count > rows)
    {
        /* 仅在焦点进入侧栏时显示无底轨的极细悬浮进度指示条，平时完全隐藏以保持界面纯粹一致。 */
        if (in_sidebar_)
        {
            const float thumb_x = kSidebarW - 9.0f;
            const float thumb_w = 3.0f;
            const float thumb_r = 1.5f;
            float ratio = (float)rows / (float)vis_count;
            float thumb_h = list_h * ratio;
            if (thumb_h < 32.0f) thumb_h = 32.0f;
            float progress = (max_first > 0) ? ((float)sidebar_first_ / (float)max_first) : 0.0f;
            float thumb_y = top_y + (list_h - thumb_h) * progress;
            canvas.FillRoundedRect(thumb_x, thumb_y, thumb_w, thumb_h, thumb_r,
                                   D3DCOLOR_ARGB(105, 0x30, 0x36, 0x32));
        }

        /* 上下可滚动提示三角箭头（居中于胶囊列上方/下方，保持简洁方向提示）。 */
        const float arrow_cx = pill_x + pill_w * 0.5f;
        const float arrow_hw = 6.0f;
        const float arrow_h = 6.5f;
        D3DCOLOR arrow_color = in_sidebar_ ? D3DCOLOR_ARGB(145, 0x30, 0x36, 0x32)
                                           : D3DCOLOR_ARGB(90, 0x55, 0x58, 0x55);
        if (sidebar_first_ > 0)
        {
            float ay = top_y - 16.0f;
            canvas.FillTriangle(arrow_cx, ay - arrow_h,
                                arrow_cx - arrow_hw, ay,
                                arrow_cx + arrow_hw, ay, arrow_color);
        }
        if (sidebar_first_ < max_first)
        {
            float ay = top_y + list_h + 16.0f;
            canvas.FillTriangle(arrow_cx - arrow_hw, ay,
                                arrow_cx + arrow_hw, ay,
                                arrow_cx, ay + arrow_h, arrow_color);
        }
    }

    const float icon_scale = 0.50f;
    const float icon_y_off = (item_h - 54.0f * icon_scale) * 0.5f;

    for (int v = sidebar_first_; v < vis_count && v < sidebar_first_ + rows; ++v)
    {
        const int i = visible_categories_[v];
        float item_y = top_y + (v - sidebar_first_) * item_step;
        bool focused = (in_sidebar_ && i == sidebar_sel_);
        bool active = (i == category_);
        bool elevated = focused || active;

        if (elevated)
        {
            /* 柔和投影 + 纯白胶囊：激活或焦点分类。 */
            canvas.FillSoftShadowRect(pill_x + 1.0f, item_y + 3.0f, pill_w - 2.0f, item_h - 2.0f,
                                      16.0f, 5.0f, D3DCOLOR_ARGB(24, 0, 0, 0));
            canvas.FillRoundedRect(pill_x, item_y, pill_w, item_h, 16.0f, kColorCard);
        }
        else
        {
            /* 未选中：淡白横条卡片，与暖米色背景形成层次。 */
            canvas.FillRoundedRect(pill_x, item_y, pill_w, item_h, 16.0f,
                                   D3DCOLOR_ARGB(70, 0xFF, 0xFF, 0xFF));
        }

        if (focused)
        {
            /* 焦点态：与海报墙卡片/设置页统一的 Xbox 绿外发光 + 绿色描边。 */
            canvas.DrawGlowRoundedRect(pill_x - 1.5f, item_y - 1.5f, pill_w + 3.0f, item_h + 3.0f,
                                       17.5f, 0.0f, D3DCOLOR_ARGB(120, 0x22, 0xC5, 0x5E), 3, 2.0f);
            canvas.DrawRoundedRectOutline(pill_x - 1.5f, item_y - 1.5f, pill_w + 3.0f, item_h + 3.0f,
                                          17.5f, 3.0f, kColorFocus);
        }
        else if (active)
        {
            /* 激活态（焦点在卡片区或浏览其他侧栏项时）：左侧克制的绿色状态指示条。 */
            canvas.FillRoundedRect(pill_x + 4.0f, item_y + 20.0f, 4.0f, item_h - 40.0f, 2.0f,
                                   in_sidebar_ ? D3DCOLOR_ARGB(140, 0x10, 0x7C, 0x10) : kColorFocus);
        }

        D3DCOLOR icon_color = elevated ? D3DCOLOR_XRGB(0x24, 0x2A, 0x24)
                                       : D3DCOLOR_XRGB(0x55, 0x58, 0x55);
        const char* label = NULL;
        if (i < kPlatformCount)
        {
            const SystemPlatformSpec& spec = kPlatforms[i];
            const int sys_idx = (int)spec.sys;
            const float icon_size = 40.0f;
            const float icon_x = pill_x + 16.0f;
            const float icon_y = item_y + (item_h - icon_size) * 0.5f;
            if (sys_idx >= 0 && sys_idx < SYS_COUNT &&
                platform_tex_[sys_idx] == NULL && !platform_tex_attempted_[sys_idx])
            {
                platform_tex_attempted_[sys_idx] = true;
                if (*spec.icon_path) platform_tex_[sys_idx] = LoadUiIconTexture(canvas.Device(), asset_dir_, spec.icon_path);
            }
            if (sys_idx >= 0 && sys_idx < SYS_COUNT && platform_tex_[sys_idx] != NULL)
            {
                D3DCOLOR tint = elevated ? D3DCOLOR_ARGB(0xFF, 0xFF, 0xFF, 0xFF)
                                         : D3DCOLOR_ARGB(0xC8, 0xFF, 0xFF, 0xFF);
                canvas.DrawTexture(platform_tex_[sys_idx], icon_x, icon_y,
                                   icon_size, icon_size, tint);
            }
            else
            {
                DrawCategoryIcon(canvas, spec.sys, 16.0f, item_y + icon_y_off, icon_color, icon_scale);
            }
            label = T(spec.name_zh, spec.name_en);
        }
        else if (i == kCatFavorites)
        {
            const float icon_size = 40.0f;
            const float icon_x = pill_x + 16.0f;
            const float icon_y = item_y + (item_h - icon_size) * 0.5f;
            if (fav_tex_ == NULL && !fav_tex_attempted_)
            {
                fav_tex_attempted_ = true;
                fav_tex_ = LoadUiIconTexture(canvas.Device(), asset_dir_,
                                             "assets\\ui\\icon_favorites.png");
            }
            if (fav_tex_ != NULL)
            {
                D3DCOLOR tint = elevated ? D3DCOLOR_ARGB(0xFF, 0xFF, 0xFF, 0xFF)
                                         : D3DCOLOR_ARGB(0xC8, 0xFF, 0xFF, 0xFF);
                canvas.DrawTexture(fav_tex_, icon_x, icon_y, icon_size, icon_size, tint);
            }
            else
            {
                DrawFavoriteIcon(canvas, 32.0f, item_y + item_h * 0.5f, 13.0f, icon_color);
            }
            label = T("收藏", "Favs");
        }
        else
        {
            const float icon_size = 40.0f;
            const float icon_x = pill_x + 16.0f;
            const float icon_y = item_y + (item_h - icon_size) * 0.5f;
            if (recent_tex_ == NULL && !recent_tex_attempted_)
            {
                recent_tex_attempted_ = true;
                recent_tex_ = LoadUiIconTexture(canvas.Device(), asset_dir_,
                                                "assets\\ui\\icon_recent.png");
            }
            if (recent_tex_ != NULL)
            {
                D3DCOLOR tint = elevated ? D3DCOLOR_ARGB(0xFF, 0xFF, 0xFF, 0xFF)
                                         : D3DCOLOR_ARGB(0xC8, 0xFF, 0xFF, 0xFF);
                canvas.DrawTexture(recent_tex_, icon_x, icon_y, icon_size, icon_size, tint);
            }
            else
            {
                DrawRecentIcon(canvas, 14.0f, item_y + icon_y_off, icon_color, icon_scale);
            }
            label = T("最近", "Recent");
        }

        RECT name_rect = { (LONG)(pill_x + 60.0f), (LONG)item_y, (LONG)(pill_x + pill_w - 10.0f), (LONG)(item_y + item_h) };
        canvas.DrawText(22, label, name_rect,
                        focused ? kColorFocus : kColorText, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    /* 底部 Xbox 360 西瓜键入口：打开管理员设置（设计文档 3.2 隐藏高级设置）。 */
    const float xb_size = 62.0f;
    float xb_x = (kSidebarW - xb_size) * 0.5f;
    float xb_y = 637.0f;
    bool xb_selected = in_sidebar_ && sidebar_sel_ == kCategoryCount;
    if (xb_selected)
    {
        canvas.FillRoundedRect(xb_x - 6.0f, xb_y - 6.0f, xb_size + 12.0f, xb_size + 12.0f,
                               (xb_size + 12.0f) * 0.5f, kColorCard);
        canvas.DrawGlowRoundedRect(xb_x - 5.0f, xb_y - 5.0f, xb_size + 10.0f, xb_size + 10.0f,
                                   (xb_size + 10.0f) * 0.5f, 3.0f, kColorXboxGuide, 2, 4.0f);
    }
    if (guide_tex_ == NULL && !guide_tex_attempted_)
    {
        guide_tex_attempted_ = true;
        guide_tex_ = LoadUiIconTexture(canvas.Device(), asset_dir_,
                                       "assets\\ui\\xbox_settings_icon.png");
    }
    if (guide_tex_ != NULL)
    {
        canvas.DrawTexture(guide_tex_, xb_x, xb_y, xb_size, xb_size,
                           D3DCOLOR_ARGB(0xFF, 0xFF, 0xFF, 0xFF));
    }
    else
    {
        canvas.FillRoundedRect(xb_x + 3.0f, xb_y + 3.0f, xb_size - 6.0f, xb_size - 6.0f,
                               (xb_size - 6.0f) * 0.5f, kColorXboxGuide);
        RECT xb_rect = { (LONG)xb_x, (LONG)xb_y, (LONG)(xb_x + xb_size), (LONG)(xb_y + xb_size) };
        canvas.DrawText(28, "X", xb_rect, D3DCOLOR_XRGB(0xFF, 0xFF, 0xFF),
                        DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
}

void PosterWall::RenderCards(D3D9Canvas& canvas)
{
    if (cards_.empty())
    {
        RECT empty_rect = { (LONG)kGridX, (LONG)(kGridY + 170.0f), 1264, (LONG)(kGridY + 260.0f) };
        const char* empty_msg = category_ == kCatFavorites
            ? T("暂无收藏，选中游戏后按 X 收藏", "Select a game and press X to add it to favorites")
            : IsRecentCategory()
            ? T("暂无最近游玩记录", "No recently played games")
            : T("该分类暂无游戏", "No games in this category");
        canvas.DrawText(34, empty_msg, empty_rect,
                        kColorTextMuted, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        return;
    }

    for (int i = 0; i < (int)cards_.size(); ++i)
    {
        int col = i % 4;
        int row = i / 4;
        bool focused = (!in_sidebar_ && i == focus_);

        float scale = focused ? focus_scale_ : 1.0f;
        float w = kCardW * scale;
        float h = kCardH * scale;
        float cx = kGridX + col * (kCardW + kGapX) + kCardW * 0.5f;
        float cy = kGridY + row * (kCardH + kGapY) + kCardH * 0.5f;
        float x = cx - w * 0.5f;
        float y = cy - h * 0.5f;

        DisplayCard& card = cards_[i];

        /* 柔和的连续渐隐投影，让卡片从暖白背景中自然浮起且无阶梯边缘。 */
        canvas.FillSoftShadowRect(x + 2.0f, y + 6.0f, w - 4.0f, h - 4.0f,
                                  16.0f, 11.0f, D3DCOLOR_ARGB(34, 0, 0, 0));
        /* 卡片主体 */
        canvas.FillRoundedRect(x, y, w, h, 16.0f, kColorCard);

        float pad = 8.0f;
        float cover_w = w - pad * 2.0f;
        /* 封面统一正方形 1:1（256x256 资源规格），底部为游戏名条。 */
        float cover_h = cover_w;

        // Interactive mode binds uploads in UpdateCovers. Only deterministic
        // tests or a failed worker startup use the synchronous fallback.
        if (!card.cover_checked && !card.short_name.empty())
        {
            card.cover_checked = true;
            const std::string base = CoverBase(card.sys, card.short_name);
            cover_cache_.GetInfo(card.cover_key, base + ".dds", base + ".png", &card.cover);
        }
        const TextureInfo& info = card.cover;
        bool has_cover = info.texture != NULL;
        /* 方向 A：封面严格按 <short_name>.png/.dds 约定匹配。v2 的共享特判兜底
         * （super_mario/donkey_kong_3）已随资产 ASCII 化移除，旧名文件不存在。 */
        if (has_cover)
        {
            canvas.DrawTexture(info.texture, x + pad, y + pad, cover_w, cover_h,
                               D3DCOLOR_ARGB(255, 255, 255, 255));
        }
        else if (card.folder)
        {
            const bool archive = card.short_name.size() != 0;
            const float ox = x + pad, oy = y + pad;
            const float u = cover_w / 240.0f;
            const D3DCOLOR back = archive ? D3DCOLOR_XRGB(26,97,82) : D3DCOLOR_XRGB(173,98,28);
            const D3DCOLOR front = archive ? D3DCOLOR_XRGB(40,147,114) : D3DCOLOR_XRGB(230,156,56);
            canvas.FillRoundedRect(ox, oy, cover_w, cover_h, 9, archive ?
                D3DCOLOR_XRGB(222,239,231) : D3DCOLOR_XRGB(249,237,211));
            canvas.FillRoundedRect(ox+44*u, oy+61*u, 68*u, 34*u, 10*u, back);
            canvas.FillRoundedRect(ox+44*u, oy+76*u, 152*u, 103*u, 11*u, back);
            canvas.FillRoundedRect(ox+55*u, oy+85*u, 130*u, 56*u, 6*u, kColorCard);
            canvas.FillRoundedRect(ox+41*u, oy+96*u, 158*u, 86*u, 11*u, front);
            if (archive)
            {
                for (int tooth = 0; tooth < 6; ++tooth)
                    canvas.FillRoundedRect(ox+(111+8*(tooth%2))*u, oy+(96+6*tooth)*u, 10*u, 5*u, u, kColorCard);
                canvas.DrawRoundedRectOutline(ox+110*u, oy+134*u, 20*u, 25*u, 5*u, 4*u, kColorCard);
            }
        }
        else
        {
            /* 资源缺失时绘制有场景层次的复古插画，部分卡片切换丛林配色丰富视觉。 */
            const bool jungle_style = (card.sys == SYS_NES && ((i + page_) % 3 == 1));
            int key = jungle_style ? SYS_COUNT : card.sys;
            if (key == SYS_GB || key == SYS_GBC) key = SYS_GBA;
            if (key == SYS_FBA || key == SYS_MAME) key = SYS_ARCADE;
            if (!placeholder_attempted_[key]) {
                placeholder_attempted_[key] = true;
                placeholder_[key] = CreatePlaceholder(canvas.Device(), card.sys, jungle_style);
            }
            if (placeholder_[key])
                canvas.DrawTexture(placeholder_[key], x + pad, y + pad, cover_w, cover_h, 0xFFFFFFFF);
            else
                DrawPixelAdventureCover(canvas, card.sys, jungle_style,
                                        x + pad, y + pad, cover_w, cover_h);
        }
        /* 用白色抗锯齿圆角遮罩柔化封面四角，与卡片外圆角（16 - 8 ≈ 8~9px）保持同心过渡。 */
        canvas.DrawRoundedCornerCutout(x + pad, y + pad, cover_w, cover_h, 9.0f, kColorCard);

        if (card.folder)
        {
            const char* badge = card.short_name.empty() ? T("文件夹", "Folder") : T("合集", "ZIP");
            canvas.FillRoundedRect(x+pad+10, y+pad+10, 78, 32, 16, D3DCOLOR_ARGB(220,30,44,40));
            RECT tag = { (LONG)(x+pad+10), (LONG)(y+pad+10), (LONG)(x+pad+88), (LONG)(y+pad+42) };
            canvas.DrawText(20, badge, tag, kColorCard, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        if (card.favorite)
        {
            float cx = x + pad + 20.0f, cy = y + pad + 20.0f;
            canvas.FillRoundedRect(cx-14, cy-14, 28, 28, 14, kColorCard);
            if (fav_badge_tex_ == NULL && !fav_badge_tex_attempted_)
            {
                fav_badge_tex_attempted_ = true;
                fav_badge_tex_ = LoadUiIconTexture(canvas.Device(), asset_dir_,
                                                   "assets\\ui\\icon_fav_badge.png");
            }
            if (fav_badge_tex_ != NULL)
            {
                canvas.DrawTexture(fav_badge_tex_, cx - 10.0f, cy - 10.0f, 20.0f, 20.0f,
                                   D3DCOLOR_ARGB(0xFF, 0xFF, 0xFF, 0xFF));
            }
            else
            {
                DrawFavoriteIcon(canvas, cx, cy, 9.0f, D3DCOLOR_XRGB(0xCF, 0x39, 0x45));
            }
        }
        if (card.has_save)
        {
            float badge_w = 58.0f;
            float badge_h = 26.0f;
            float badge_x = x + w - pad - badge_w - 6.0f;
            float badge_y = y + pad + 6.0f;
            canvas.FillRoundedRect(badge_x, badge_y, badge_w, badge_h, 13.0f,
                                   D3DCOLOR_ARGB(225, 0x10, 0x7C, 0x10));
            RECT badge_rect = { (LONG)badge_x, (LONG)badge_y,
                                (LONG)(badge_x + badge_w), (LONG)(badge_y + badge_h) };
            canvas.DrawText(20, T("存档", "SAV"), badge_rect, D3DCOLOR_XRGB(0xFF, 0xFF, 0xFF),
                            DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }

        /* 白色游戏名条：按视觉宽度自适应字号（ASCII=55，CJK=100，预算 935），
         * 确保英文短名在中文界面下同样舒展显示，避免被误按全角字符数过早截断。 */
        std::string title_text = card.title;
        int visual_w = TextVisualWidth(title_text.c_str());
        int title_size = 34;
        if (visual_w > 935)
        {
            title_size = 20;
            title_text = TextTruncateByWidth(title_text, 935);
        }
        else if (visual_w > 750)
        {
            title_size = 22;
        }
        else if (visual_w > 550)
        {
            title_size = 26;
        }

        RECT title_rect = { (LONG)(x + pad), (LONG)(y + h - 44.0f),
                            (LONG)(x + w - pad), (LONG)(y + h - 4.0f) };
        canvas.DrawText(title_size, title_text.c_str(), title_rect,
                        kColorText, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        if (focused)
        {
            canvas.DrawGlowRoundedRect(x - 2.0f, y - 2.0f, w + 4.0f, h + 4.0f, 18.0f,
                                       0.0f, D3DCOLOR_ARGB(150, 0x22, 0xC5, 0x5E), 4, 2.5f);
            canvas.DrawRoundedRectOutline(x - 2.0f, y - 2.0f, w + 4.0f, h + 4.0f, 18.0f,
                                          3.5f, kColorFocus);
        }
    }
}

void PosterWall::RenderHints(D3D9Canvas& canvas)
{
    const bool en_ui = (language_ != 0);
    const bool folder = !in_sidebar_ && FocusedCard().folder;
    float panel_w = (in_sidebar_ || folder) ? 340.0f : (en_ui ? 490.0f : 550.0f);
    float panel_h = 64.0f;
    float panel_x = kScreenW - 24.0f - panel_w;
    float panel_y = kScreenH - 14.0f - panel_h;

    canvas.FillRoundedRect(panel_x + 2.0f, panel_y + 4.0f, panel_w, panel_h, 30.0f,
                           D3DCOLOR_ARGB(20, 0, 0, 0));
    canvas.FillRoundedRect(panel_x, panel_y, panel_w, panel_h, 30.0f, kColorCard);

    static const char* kBtnPaths[4] = {
        "assets\\ui\\btn_a.png",
        "assets\\ui\\btn_x.png",
        "assets\\ui\\btn_y.png",
        "assets\\ui\\btn_b.png"
    };
    struct Hint { float cx; int tex_idx; D3DCOLOR color; const char* key; const char* zh; const char* en; float label_w; };
    Hint hints[4];
    hints[0].cx = panel_x + (en_ui ? 39.0f : 40.0f);   hints[0].tex_idx = 0; hints[0].color = kColorButtonA; hints[0].key = "A";
    hints[0].zh = "开始游戏"; hints[0].en = "Start"; hints[0].label_w = en_ui ? 64.0f : 104.0f;
    hints[1].cx = panel_x + (en_ui ? 162.0f : 211.0f); hints[1].tex_idx = 1; hints[1].color = kColorButtonX; hints[1].key = "X";
    hints[1].zh = "收藏";     hints[1].en = "Fav";   hints[1].label_w = en_ui ? 48.0f : 64.0f;
    hints[2].cx = panel_x + (en_ui ? 267.0f : 334.0f); hints[2].tex_idx = 2; hints[2].color = kColorButtonY; hints[2].key = "Y";
    hints[2].zh = "读档";     hints[2].en = "Load";  hints[2].label_w = 64.0f;
    hints[3].cx = panel_x + (en_ui ? 388.0f : 457.0f); hints[3].tex_idx = 3; hints[3].color = kColorButtonB; hints[3].key = "B";
    hints[3].zh = "返回";     hints[3].en = "Back";  hints[3].label_w = 64.0f;
    int hint_count = 4;
    if (details_first_) { hints[0].zh = "游戏详情"; hints[0].en = "Info"; }
    if (in_sidebar_)
    {
        hints[0].cx = panel_x + 34.0f;
        hints[0].zh = "确认"; hints[0].en = "Select"; hints[0].label_w = 112.0f;
        hints[1] = hints[3];
        hints[1].cx = panel_x + 192.0f;
        hints[1].zh = "退出"; hints[1].en = "Exit";   hints[1].label_w = 68.0f;
        hint_count = 2;
    }

    if (folder)
    {
        hints[0].zh = "打开"; hints[0].en = "Open";
        hints[1] = hints[3]; hints[1].cx = panel_x + 194.0f;
        hint_count = 2;
    }
    for (int i = 0; i < hint_count; ++i)
    {
        float key_size = 38.0f;
        float key_y = panel_y + (panel_h - key_size) * 0.5f;
        int tid = hints[i].tex_idx;
        if (btn_tex_[tid] == NULL && !btn_tex_attempted_[tid])
        {
            btn_tex_attempted_[tid] = true;
            btn_tex_[tid] = LoadUiIconTexture(canvas.Device(), asset_dir_, kBtnPaths[tid]);
        }
        if (btn_tex_[tid] != NULL)
        {
            canvas.DrawTexture(btn_tex_[tid], hints[i].cx - key_size * 0.5f, key_y,
                               key_size, key_size, D3DCOLOR_ARGB(0xFF, 0xFF, 0xFF, 0xFF));
        }
        else
        {
            canvas.FillRoundedRect(hints[i].cx - key_size * 0.5f, key_y,
                                   key_size, key_size, key_size * 0.5f, hints[i].color);
            RECT key_rect = { (LONG)(hints[i].cx - key_size * 0.5f), (LONG)key_y,
                              (LONG)(hints[i].cx + key_size * 0.5f), (LONG)(key_y + key_size) };
            canvas.DrawText(20, hints[i].key, key_rect, D3DCOLOR_XRGB(0xFF, 0xFF, 0xFF),
                            DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }

        RECT label_rect = { (LONG)(hints[i].cx + 24.0f), (LONG)panel_y + 8,
                            (LONG)(hints[i].cx + 24.0f + hints[i].label_w), (LONG)(panel_y + panel_h - 8.0f) };
        canvas.DrawText(24, T(hints[i].zh, hints[i].en), label_rect, kColorText,
                        DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    }

    const char* status_text = in_sidebar_
        ? T("LB/RB 翻页  LT 搜索  Back 设置  LB+RB 刷新",
            "LB/RB Page  LT Search  Back Settings  LB+RB Refresh")
        : T("LB/RB 分类  LT/RT 翻页  Start 搜索  R3/I 详情",
            "LB/RB Sys  LT/RT Pg  Start Search  R3/I Info");
    if (in_sidebar_ && sidebar_sel_ >= 0 && sidebar_sel_ < kPlatformCount && ArcadeFilter::Supports(kPlatforms[sidebar_sel_].sys))
        status_text = T("X 街机筛选  A 进入  LB/RB 翻页  Back 设置", "X Filters  A Open  LB/RB Page  Back Settings");
    if (!in_sidebar_ && !active_zip_.full_path.empty())
        status_text = T("B 返回上级  LT/RT 翻页  Start 搜索  R3/I 详情", "B Up  LT/RT Page  Start Search  R3/I Info");
    RECT status_rect = { (LONG)kGridX, 656, (LONG)(panel_x - 16.0f), 700 };
    canvas.DrawText(19, status_text, status_rect, kColorTextMuted,
                    DT_LEFT | DT_VCENTER | DT_SINGLELINE);
}

void PosterWall::RenderToast(D3D9Canvas& canvas)
{
    if (toast_timer_ <= 0.0f || toast_.empty())
        return;

    /* 末尾 0.30s 平滑淡出，避免提示条生硬闪灭。 */
    float fade = (toast_timer_ < 0.30f) ? (toast_timer_ / 0.30f) : 1.0f;
    if (fade < 0.0f) fade = 0.0f;
    if (fade > 1.0f) fade = 1.0f;
    int bg_a = (int)(228.0f * fade);
    int fg_a = (int)(255.0f * fade);
    int sh_a = (int)(36.0f * fade);

    float w = 560.0f;
    float h = 48.0f;
    float x = (kScreenW - w) * 0.5f;
    float y = 560.0f;
    canvas.FillSoftShadowRect(x + 2.0f, y + 4.0f, w - 4.0f, h - 2.0f,
                              24.0f, 8.0f, D3DCOLOR_ARGB(sh_a, 0, 0, 0));
    canvas.FillRoundedRect(x, y, w, h, 24.0f, D3DCOLOR_ARGB(bg_a, 26, 26, 26));

    RECT rect = { (LONG)(x + 12.0f), (LONG)(y + 6.0f), (LONG)(x + w - 12.0f), (LONG)(y + h - 6.0f) };
    canvas.DrawText(24, toast_.c_str(), rect, D3DCOLOR_ARGB(fg_a, 0xFF, 0xFF, 0xFF),
                    DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

void PosterWall::OpenSavePanel()
{
    const DisplayCard& card = FocusedCard();
    if (!card.has_rom)
        return;

    save_panel_ = true;
    LoadSaveSlots();
}

void PosterWall::LoadSaveSlots()
{
    const DisplayCard& card = FocusedCard();
    detail_.latest = -1;
    save_sel_ = 0;
    for (int i = 0; i < 10; ++i)
    {
        if (save_thumbs_[i].texture != NULL)
        {
            save_thumbs_[i].texture->Release();
            save_thumbs_[i].texture = NULL;
        }
        save_thumb_ok_[i] = false;
        save_slot_exists_[i] = false;
        save_slot_time_[i].clear();
    }

    /* 按当前聚焦游戏精确定位 data\states\<core>\<short_name>.state{,1,2} 与缩略图 */
    state_index_.clear();
    std::string state_base = ResolveStateBase(card, true);
    cards_[focus_].has_save = !state_base.empty();
    if (state_base.empty())
        return;
    uint64_t newest = 0;
    for (int i = 0; i < 10; ++i)
    {
        char suffix[4] = "";
        if (i > 0) sprintf(suffix, "%d", i);
        std::string state_path = state_base + suffix;
        std::string thumb_path = state_path + ".png";

        FILE* fp = fopen(state_path.c_str(), "rb");
        if (fp != NULL)
        {
            fclose(fp);
            save_slot_exists_[i] = true;
            uint64_t stamp = 0;
            save_slot_time_[i] = FormatFileTimeLocal(state_path, stamp);
            if (detail_.latest < 0 || stamp > newest) {
                detail_.latest = i;
                newest = stamp;
            }
        }

        if (!save_slot_exists_[i])
            continue;
        int out_w = 0, out_h = 0;
        save_thumbs_[i].texture =
            cover_cache_.LoadTextureFile(thumb_path, &out_w, &out_h);
        save_thumb_ok_[i] = (save_thumbs_[i].texture != NULL);
    }

    if (detail_.latest >= 0)
        save_sel_ = detail_.latest;
}

void PosterWall::RenderSavePanel(D3D9Canvas& canvas)
{
    if (!save_panel_)
        return;

    canvas.FillRoundedRect(0.0f, 0.0f, kScreenW, kScreenH, 0.0f, kColorOverlayBg);

    const DisplayCard& card = FocusedCard();
    std::string header = std::string(T("存档预览 · ", "Save Slots · ")) + card.title;
    header = TextTruncateByWidth(header, 1900);
    RECT title_rect = { 80, 40, 860, 102 };
    canvas.DrawText(32, header.c_str(), title_rect, kColorText,
                    DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    int saved_count = 0;
    for (int i = 0; i < 10; ++i)
        if (save_slot_exists_[i]) ++saved_count;
    const int first = save_sel_ / 3 * 3;
    const int last = (first + 3 < 10) ? (first + 3) : 10;
    char page_buf[96];
    _snprintf(page_buf, sizeof(page_buf) - 1,
              T("槽位 %d–%d / 10  ·  已有 %d 个存档", "Slots %d–%d / 10  ·  %d Saved"),
              first + 1, last, saved_count);
    page_buf[sizeof(page_buf) - 1] = '\0';
    RECT page_rect = { 840, 44, 1200, 98 };
    canvas.DrawText(22, page_buf, page_rect, kColorTextMuted,
                    DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

    const int card_w = 300;
    const int card_h = 330;
    const int gap = 40;
    const int total_w = 3 * card_w + 2 * gap;
    const int start_x = (1280 - total_w) / 2;
    const int card_y = 176;

    for (int i = first; i < first + 3 && i < 10; ++i)
    {
        int x = start_x + (i - first) * (card_w + gap);
        bool sel = (i == save_sel_);

        canvas.FillSoftShadowRect((float)x + 2.0f, (float)card_y + 5.0f, (float)card_w - 4.0f,
                                  (float)card_h - 4.0f, 16.0f, 10.0f, D3DCOLOR_ARGB(28, 0, 0, 0));
        canvas.FillRoundedRect((float)x, (float)card_y, (float)card_w, (float)card_h,
                               16.0f, kColorCard);
        if (sel)
        {
            canvas.DrawGlowRoundedRect((float)x - 2.0f, (float)card_y - 2.0f,
                                       (float)card_w + 4.0f, (float)card_h + 4.0f,
                                       18.0f, 4.0f, kColorFocusGlow, 4, 2.0f);
            canvas.DrawRoundedRectOutline((float)x - 2.0f, (float)card_y - 2.0f,
                                          (float)card_w + 4.0f, (float)card_h + 4.0f,
                                          18.0f, 4.0f, kColorFocus);
        }

        int tx = x + 12;
        int ty = card_y + 12;
        int tw = card_w - 24;
        int th = card_h - 102;
        if (save_thumb_ok_[i])
        {
            canvas.DrawTexture(save_thumbs_[i].texture, (float)tx, (float)ty,
                               (float)tw, (float)th,
                               D3DCOLOR_ARGB(255, 255, 255, 255));
        }
        else
        {
            canvas.FillRoundedRect((float)tx, (float)ty, (float)tw, (float)th,
                                   8.0f, D3DCOLOR_XRGB(0xE6, 0xE3, 0xDC));
            RECT no_rect = { tx, ty, tx + tw, ty + th };
            canvas.DrawText(22, save_slot_exists_[i]
                                ? T("已有存档（无图）", "Saved (No Preview)")
                                : T("空槽位", "Empty Slot"),
                            no_rect, kColorTextMuted,
                            DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }

        char slot_label[32];
        sprintf(slot_label, "%s %d", T("槽位", "SLOT"), i + 1);
        RECT slot_rect = { x, card_y + card_h - 82, x + card_w, card_y + card_h - 44 };
        canvas.DrawText(24, slot_label, slot_rect, kColorText,
                        DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        std::string stat_str;
        if (save_slot_exists_[i])
        {
            stat_str = T("已有进度", "Has Save");
            if (!save_slot_time_[i].empty())
                stat_str += " · " + save_slot_time_[i];
        }
        else
        {
            stat_str = T("空白", "Empty");
        }
        RECT stat_rect = { x + 8, card_y + card_h - 44, x + card_w - 8, card_y + card_h - 12 };
        canvas.DrawText(19, stat_str.c_str(), stat_rect,
                        save_slot_exists_[i] ? kColorFocus : kColorTextMuted,
                        DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    /* 10 槽总览圆点指示条：绿点表示有存档，长胶囊表示当前聚焦槽位。 */
    const float dot_step = 26.0f;
    const float dot_bar_w = 9.0f * dot_step + 26.0f;
    const float dot_x0 = (kScreenW - dot_bar_w) * 0.5f;
    const float dot_cy = 542.0f;
    for (int i = 0; i < 10; ++i)
    {
        float cx = dot_x0 + i * dot_step + 13.0f;
        bool sel = (i == save_sel_);
        float dw = sel ? 22.0f : 10.0f;
        float dh = 10.0f;
        D3DCOLOR dc = sel
            ? kColorFocus
            : (save_slot_exists_[i] ? D3DCOLOR_XRGB(0x52, 0xA8, 0x52) : D3DCOLOR_XRGB(0xCC, 0xC8, 0xBE));
        canvas.FillRoundedRect(cx - dw * 0.5f, dot_cy - dh * 0.5f, dw, dh, 5.0f, dc);
    }

    const char* hint_str = save_slot_exists_[save_sel_]
        ? T("左右选槽    LB/RB 翻页    A 读取此存档    B 返回", "Left/Right Slot    LB/RB Page    A Load Save    B Back")
        : T("左右选槽    LB/RB 翻页    A 从头开始游戏    B 返回", "Left/Right Slot    LB/RB Page    A Start New Game    B Back");
    RECT hint_rect = { 160, 588, 1120, 642 };
    canvas.DrawText(22, hint_str, hint_rect,
                    kColorTextMuted, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

void PosterWall::RenderExitConfirm(D3D9Canvas& canvas)
{
    if (!confirm_exit_)
        return;

    canvas.FillRoundedRect(0.0f, 0.0f, kScreenW, kScreenH, 0.0f, D3DCOLOR_ARGB(135, 0, 0, 0));

    float w = 560.0f;
    float h = 240.0f;
    float x = (kScreenW - w) * 0.5f;
    float y = (kScreenH - h) * 0.5f;
    canvas.FillSoftShadowRect(x + 2.0f, y + 8.0f, w - 4.0f, h - 4.0f,
                              28.0f, 14.0f, D3DCOLOR_ARGB(48, 0, 0, 0));
    canvas.FillRoundedRect(x, y, w, h, 28.0f, kColorCard);

    RECT title_rect = { (LONG)x, (LONG)(y + 38.0f), (LONG)(x + w), (LONG)(y + 102.0f) };
    canvas.DrawText(34, T("退出 LiangJH360？", "Exit LiangJH360?"), title_rect,
                    kColorText, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    canvas.FillRoundedRect(x + 86.0f, y + 150.0f, 180.0f, 56.0f, 28.0f, kColorButtonA);
    RECT ok_rect = { (LONG)(x + 86.0f), (LONG)(y + 150.0f), (LONG)(x + 266.0f), (LONG)(y + 206.0f) };
    canvas.DrawText(22, T("A 确认退出", "A Exit"), ok_rect, D3DCOLOR_XRGB(0xFF, 0xFF, 0xFF),
                    DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    canvas.FillRoundedRect(x + 294.0f, y + 150.0f, 180.0f, 56.0f, 28.0f, D3DCOLOR_XRGB(0xEF, 0xEC, 0xE6));
    canvas.DrawRoundedRectOutline(x + 294.0f, y + 150.0f, 180.0f, 56.0f, 28.0f, 1.5f,
                                  D3DCOLOR_XRGB(0xD0, 0xCC, 0xC2));
    RECT cancel_rect = { (LONG)(x + 294.0f), (LONG)(y + 150.0f), (LONG)(x + 474.0f), (LONG)(y + 206.0f) };
    canvas.DrawText(22, T("B 取消", "B Cancel"), cancel_rect, kColorText,
                    DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

void PosterWall::EnsureGuideLocaleLoaded()
{
    if (guide_loaded_lang_ == language_)
        return;
    std::string sep;
    if (!asset_dir_.empty())
    {
        char last = asset_dir_[asset_dir_.size() - 1];
        if (last != '\\' && last != '/')
            sep = "\\";
    }
    std::string ini_path = asset_dir_ + sep + "assets\\i18n\\" +
                           ((language_ == 0) ? "zh.ini" : "en.ini");
    LocaleManager::Instance().Load(ini_path);
    LocaleManager::Instance().SetLanguage((language_ == 0) ? "zh_CN" : "en_US");
    guide_loaded_lang_ = language_;
}

const char* PosterWall::GuideText(const char* key, const char* fallback_zh,
                                  const char* fallback_en) const
{
    static std::string cache;
    std::string val = LocaleManager::Instance().Get(key);
    if (!val.empty() && val[0] != '[')
    {
        cache = val;
        return cache.c_str();
    }
    return (language_ == 0) ? fallback_zh : fallback_en;
}

void PosterWall::DrawGuideBadge(D3D9Canvas& canvas, float x, float y, float w, float h,
                                const char* label, D3DCOLOR bg_color, D3DCOLOR fg_color)
{
    canvas.FillRoundedRect(x, y, w, h, h * 0.35f, bg_color);
    canvas.DrawRoundedRectOutline(x, y, w, h, h * 0.35f, 1.5f,
                                  D3DCOLOR_XRGB(0xC6, 0xC2, 0xB8));
    RECT rc = { (LONG)x, (LONG)y, (LONG)(x + w), (LONG)(y + h) };
    canvas.DrawText(20, label, rc, fg_color, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

void PosterWall::DrawGuideBtnIcon(D3D9Canvas& canvas, int btn_idx, float x, float y,
                                  float size, const char* fallback_label,
                                  D3DCOLOR fallback_color)
{
    static const char* kGuideBtnPaths[4] = {
        "assets\\ui\\btn_a.png",
        "assets\\ui\\btn_x.png",
        "assets\\ui\\btn_y.png",
        "assets\\ui\\btn_b.png"
    };
    if (btn_idx >= 0 && btn_idx < 4)
    {
        if (btn_tex_[btn_idx] == NULL && !btn_tex_attempted_[btn_idx])
        {
            btn_tex_attempted_[btn_idx] = true;
            btn_tex_[btn_idx] = LoadUiIconTexture(canvas.Device(), asset_dir_,
                                                  kGuideBtnPaths[btn_idx]);
        }
        if (btn_tex_[btn_idx] != NULL)
        {
            canvas.DrawTexture(btn_tex_[btn_idx], x, y, size, size,
                               D3DCOLOR_ARGB(0xFF, 0xFF, 0xFF, 0xFF));
            return;
        }
    }
    canvas.FillRoundedRect(x, y, size, size, size * 0.5f, fallback_color);
    RECT rc = { (LONG)x, (LONG)y, (LONG)(x + size), (LONG)(y + size) };
    canvas.DrawText(20, fallback_label, rc, D3DCOLOR_XRGB(0xFF, 0xFF, 0xFF),
                    DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

void PosterWall::RenderControllerGuide(D3D9Canvas& canvas)
{
    EnsureGuideLocaleLoaded();

    canvas.FillRoundedRect(0.0f, 0.0f, kScreenW, kScreenH, 0.0f, kColorOverlayBg);

    std::string title_str = GuideText("guide.title", "手柄与组合键速查", "Controller & Shortcut Guide");
    RECT title_rect = { 80, 28, 1200, 92 };
    canvas.DrawText(34, title_str.c_str(), title_rect, kColorText,
                    DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    const float panel_x = 110.0f;
    const float panel_y = 104.0f;
    const float panel_w = 1060.0f;
    const float panel_h = 532.0f;
    canvas.FillSoftShadowRect(panel_x + 2.0f, panel_y + 5.0f, panel_w - 4.0f, panel_h - 4.0f,
                              22.0f, 10.0f, D3DCOLOR_ARGB(26, 0, 0, 0));
    canvas.FillRoundedRect(panel_x, panel_y, panel_w, panel_h, 22.0f, kColorCard);

    static const char* kDescKeys[6] = {
        "guide.row0.desc", "guide.row1.desc", "guide.row2.desc",
        "guide.row3.desc", "guide.row4.desc", "guide.row5.desc"
    };
    static const char* kFallbackZh[6] = {
        "呼出 / 关闭游戏内悬浮菜单",
        "海报墙切换分类 / 金手指快速翻页",
        "刷新游戏库与外置盘收藏",
        "收藏游戏 / 预览并读取 10 槽存档",
        "街机快捷投币（右摇杆按下）",
        "退出当前游戏返回海报墙"
    };
    static const char* kFallbackEn[6] = {
        "Open / close in-game overlay menu",
        "Switch system / page cheat list",
        "Refresh library & external favorites",
        "Favorite / preview & load 10 save slots",
        "Arcade quick coin (press right stick)",
        "Exit game back to poster wall"
    };

    const D3DCOLOR badge_bg = D3DCOLOR_XRGB(0x2E, 0x33, 0x2F);
    const D3DCOLOR badge_fg = D3DCOLOR_XRGB(0xFF, 0xFF, 0xFF);
    const float icon_sz = 44.0f;

    for (int i = 0; i < 6; ++i)
    {
        float rx = panel_x + 28.0f;
        float ry = panel_y + 22.0f + i * 82.0f;
        float rw = panel_w - 56.0f;
        float rh = 72.0f;
        D3DCOLOR row_bg = (i % 2 == 0)
            ? D3DCOLOR_XRGB(0xF6, 0xF5, 0xF0)
            : D3DCOLOR_XRGB(0xEF, 0xEC, 0xE6);
        canvas.FillRoundedRect(rx, ry, rw, rh, 14.0f, row_bg);

        float cy = ry + rh * 0.5f;
        float bx = rx + 26.0f;
        float by = cy - 20.0f;
        float iy = cy - icon_sz * 0.5f;
        RECT op_rc;

        if (i == 0) /* Back + Y */
        {
            DrawGuideBadge(canvas, bx, by, 76.0f, 40.0f, "Back", badge_bg, badge_fg);
            op_rc.left = (LONG)(bx + 76.0f); op_rc.top = (LONG)ry;
            op_rc.right = (LONG)(bx + 114.0f); op_rc.bottom = (LONG)(ry + rh);
            canvas.DrawText(24, "+", op_rc, kColorTextMuted, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            DrawGuideBtnIcon(canvas, 2, bx + 116.0f, iy, icon_sz, "Y", kColorButtonY);
        }
        else if (i == 1) /* LB / RB */
        {
            DrawGuideBadge(canvas, bx, by, 68.0f, 40.0f, "LB", badge_bg, badge_fg);
            op_rc.left = (LONG)(bx + 68.0f); op_rc.top = (LONG)ry;
            op_rc.right = (LONG)(bx + 104.0f); op_rc.bottom = (LONG)(ry + rh);
            canvas.DrawText(24, "/", op_rc, kColorTextMuted, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            DrawGuideBadge(canvas, bx + 104.0f, by, 68.0f, 40.0f, "RB", badge_bg, badge_fg);
        }
        else if (i == 2) /* LB + RB */
        {
            DrawGuideBadge(canvas, bx, by, 68.0f, 40.0f, "LB", badge_bg, badge_fg);
            op_rc.left = (LONG)(bx + 68.0f); op_rc.top = (LONG)ry;
            op_rc.right = (LONG)(bx + 104.0f); op_rc.bottom = (LONG)(ry + rh);
            canvas.DrawText(24, "+", op_rc, kColorTextMuted, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            DrawGuideBadge(canvas, bx + 104.0f, by, 68.0f, 40.0f, "RB", badge_bg, badge_fg);
        }
        else if (i == 3) /* X / Y */
        {
            DrawGuideBtnIcon(canvas, 1, bx + 12.0f, iy, icon_sz, "X", kColorButtonX);
            op_rc.left = (LONG)(bx + 56.0f); op_rc.top = (LONG)ry;
            op_rc.right = (LONG)(bx + 94.0f); op_rc.bottom = (LONG)(ry + rh);
            canvas.DrawText(24, "/", op_rc, kColorTextMuted, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            DrawGuideBtnIcon(canvas, 2, bx + 96.0f, iy, icon_sz, "Y", kColorButtonY);
        }
        else if (i == 4) /* R3 */
        {
            DrawGuideBadge(canvas, bx + 38.0f, by, 76.0f, 40.0f, "R3", kColorFocus, badge_fg);
        }
        else /* Back + Start */
        {
            DrawGuideBadge(canvas, bx, by, 76.0f, 40.0f, "Back", badge_bg, badge_fg);
            op_rc.left = (LONG)(bx + 76.0f); op_rc.top = (LONG)ry;
            op_rc.right = (LONG)(bx + 114.0f); op_rc.bottom = (LONG)(ry + rh);
            canvas.DrawText(24, "+", op_rc, kColorTextMuted, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            DrawGuideBadge(canvas, bx + 114.0f, by, 82.0f, 40.0f, "Start", badge_bg, badge_fg);
        }

        std::string desc = GuideText(kDescKeys[i], kFallbackZh[i], kFallbackEn[i]);
        RECT desc_rc = { (LONG)(rx + 256.0f), (LONG)ry, (LONG)(rx + rw - 24.0f), (LONG)(ry + rh) };
        canvas.DrawText(26, desc.c_str(), desc_rc, kColorText,
                        DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    }

    std::string hint_str = GuideText("guide.hint", "B / A 返回", "B / A Back");
    RECT hint_rect = { 320, 648, 960, 698 };
    canvas.DrawText(24, hint_str.c_str(), hint_rect, kColorTextMuted,
                    DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

void PosterWall::RenderSettings(D3D9Canvas& canvas)
{
    if (!settings_open_)
        return;

    if (guide_open_)
    {
        RenderControllerGuide(canvas);
        return;
    }

    EnsureGuideLocaleLoaded();

    /* 全屏不透明浅色面板：消除底图透影，控制层与内容层界限利落清晰。 */
    canvas.FillRoundedRect(0.0f, 0.0f, kScreenW, kScreenH, 0.0f, kColorOverlayBg);

    RECT title_rect = { 80, 26, 1200, 84 };
    canvas.DrawText(34, T("设置", "Settings"), title_rect, kColorText,
                    DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    std::string guide_item = GuideText("guide.settings.item", "手柄速查", "Controller Guide");
    const char* item_texts[9];
    item_texts[0] = T("界面语言", "Language");
    item_texts[1] = T("默认画面比例", "Default Aspect Ratio");
    item_texts[2] = T("画面滤镜", "Video Filter");
    item_texts[3] = T("界面音效", "UI Sound");
    item_texts[4] = T("隐藏空平台", "Hide Empty Systems");
    item_texts[5] = guide_item.c_str();
    item_texts[6] = T("刷新游戏列表", "Refresh game list");
    item_texts[7] = T("游戏启动方式", "Game Launch");
    item_texts[8] = detail_.open ? T("返回游戏详情", "Back to details") : T("返回海报墙", "Back to poster wall");

    std::string lang_val = std::string("< ") + ((language_ == 0) ? "简体中文" : "English") + " >";
    std::string aspect_val = std::string("< ") + AspectModeLabel(aspect_ratio_, language_) + " >";
    std::string filter_val = std::string("< ") + CurrentShaderLabel() + " >";
    const char* item_values[9];
    item_values[0] = lang_val.c_str();
    item_values[1] = aspect_val.c_str();
    item_values[2] = filter_val.c_str();
    item_values[3] = (ui_sound_enabled_ == 1) ? T("开启", "ON") : T("关闭", "OFF");
    item_values[4] = (hide_empty_platforms_ == 1) ? T("开启", "ON") : T("关闭", "OFF");
    item_values[5] = T("A 查看", "A View");
    item_values[6] = T("A 确认", "A OK");
    item_values[7] = details_first_ ? T("先看详情", "Details First") : T("直接启动", "Direct Launch");
    item_values[8] = T("A 确认", "A OK");

    float panel_w = 680.0f;
    float panel_x = (kScreenW - panel_w) * 0.5f;
    for (int i = 0; i < 9; ++i)
    {
        float item_y = 92.0f + i * 54.0f;
        float item_h = 48.0f;
        bool sel = (i == settings_sel_);

        canvas.FillSoftShadowRect(panel_x + 2.0f, item_y + 4.0f, panel_w - 4.0f, item_h - 2.0f,
                                  14.0f, 6.0f, D3DCOLOR_ARGB(20, 0, 0, 0));
        canvas.FillRoundedRect(panel_x, item_y, panel_w, item_h, 14.0f, kColorCard);
        if (sel)
        {
            canvas.DrawGlowRoundedRect(panel_x - 2.0f, item_y - 2.0f, panel_w + 4.0f, item_h + 4.0f,
                                       16.0f, 4.0f, kColorFocusGlow, 4, 2.0f);
            canvas.DrawRoundedRectOutline(panel_x - 2.0f, item_y - 2.0f, panel_w + 4.0f, item_h + 4.0f,
                                          16.0f, 3.5f, kColorFocus);
        }

        RECT text_rect = { (LONG)(panel_x + 28.0f), (LONG)item_y,
                           (LONG)(panel_x + panel_w - 240.0f), (LONG)(item_y + item_h) };
        canvas.DrawText(23, item_texts[i], text_rect, kColorText,
                        DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        RECT value_rect = { (LONG)(panel_x + panel_w - 250.0f), (LONG)item_y,
                            (LONG)(panel_x + panel_w - 28.0f), (LONG)(item_y + item_h) };
        canvas.DrawText(21, item_values[i], value_rect,
                        (i <= 5 && sel) ? kColorFocus : kColorTextMuted,
                        DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }

    RECT hint_rect = { 260, 588, 1020, 634 };
    canvas.DrawText(22, T("上下选择    左右/A 切换或确认    B 返回", "Up/Down Select    Left/Right/A Toggle    B Back"),
                    hint_rect, kColorTextMuted, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    RECT ver_rect = { 80, 648, 1200, 692 };
    canvas.DrawText(20, "LiangJH360 v2.3.2", ver_rect, kColorTextMuted,
                    DT_LEFT | DT_VCENTER | DT_SINGLELINE);
}

void PosterWall::RenderShapeProbe(D3D9Canvas& canvas)
{
    RECT title_rect = { 20, 12, 700, 52 };
    canvas.DrawText(34, "Shape Probe / 形状探针", title_rect, kColorText,
                    DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    /* 左上角：红色直角三角（验证 X 不镜像、Y 不翻转）。 */
    canvas.FillTriangle(30.0f, 70.0f, 170.0f, 70.0f, 30.0f, 190.0f,
                        D3DCOLOR_ARGB(255, 255, 0, 0));

    /* 右下角：蓝色直角方块（radius=0）。 */
    canvas.FillRoundedRect(1080.0f, 560.0f, 160.0f, 130.0f, 0.0f,
                           D3DCOLOR_ARGB(255, 0, 0, 255));

    /* 上排：radius 0/12/16/28/48 纯色填充。 */
    const float radii[5] = { 0.0f, 12.0f, 16.0f, 28.0f, 48.0f };
    const D3DCOLOR fill_colors[5] =
    {
        D3DCOLOR_ARGB(255, 220, 60, 60),
        D3DCOLOR_ARGB(255, 60, 160, 220),
        D3DCOLOR_ARGB(255, 60, 200, 120),
        D3DCOLOR_ARGB(255, 230, 170, 40),
        D3DCOLOR_ARGB(255, 150, 80, 220)
    };
    for (int i = 0; i < 5; ++i)
    {
        float x = 30.0f + i * 170.0f;
        canvas.FillRoundedRect(x, 210.0f, 150.0f, 100.0f, radii[i], fill_colors[i]);

        char label[32];
        _snprintf(label, sizeof(label) - 1, "r=%.0f", radii[i]);
        label[sizeof(label) - 1] = '\0';
        RECT label_rect = { (LONG)x, 314, (LONG)(x + 150.0f), 340 };
        canvas.DrawText(20, label, label_rect, kColorText, DT_CENTER | DT_TOP | DT_SINGLELINE);
    }

    /* 中排：alpha 128 与 alpha 42 叠加块。 */
    canvas.FillRoundedRect(30.0f, 360.0f, 300.0f, 90.0f, 16.0f,
                           D3DCOLOR_ARGB(255, 40, 90, 200));
    canvas.FillRoundedRect(50.0f, 380.0f, 300.0f, 90.0f, 16.0f,
                           D3DCOLOR_ARGB(128, 240, 240, 240));
    canvas.FillRoundedRect(350.0f, 360.0f, 300.0f, 90.0f, 16.0f,
                           D3DCOLOR_ARGB(255, 40, 90, 200));
    canvas.FillRoundedRect(370.0f, 380.0f, 300.0f, 90.0f, 16.0f,
                           D3DCOLOR_ARGB(42, 240, 240, 240));

    /* 下排：thickness 1/2/4 × radius 8/16/28 描边。 */
    const float thicknesses[3] = { 1.0f, 2.0f, 4.0f };
    const float thin_radii[3] = { 8.0f, 16.0f, 28.0f };
    for (int t = 0; t < 3; ++t)
    {
        for (int r = 0; r < 3; ++r)
        {
            float x = 30.0f + (t * 3 + r) * 130.0f;
            canvas.FillRoundedRect(x, 480.0f, 110.0f, 70.0f, 10.0f,
                                   D3DCOLOR_ARGB(255, 250, 250, 250));
            canvas.DrawRoundedRectOutline(x, 480.0f, 110.0f, 70.0f, thin_radii[r],
                                          thicknesses[t], kColorFocus);
        }
    }

    /* 右侧：glow_layers 1/3/6 对比。 */
    canvas.FillRoundedRect(30.0f, 580.0f, 120.0f, 80.0f, 16.0f, kColorCard);
    canvas.DrawGlowRoundedRect(30.0f, 580.0f, 120.0f, 80.0f, 16.0f, 4.0f,
                               kColorFocusGlow, 1, 3.0f);
    canvas.FillRoundedRect(180.0f, 580.0f, 120.0f, 80.0f, 16.0f, kColorCard);
    canvas.DrawGlowRoundedRect(180.0f, 580.0f, 120.0f, 80.0f, 16.0f, 4.0f,
                               kColorFocusGlow, 3, 3.0f);
    canvas.FillRoundedRect(330.0f, 580.0f, 120.0f, 80.0f, 16.0f, kColorCard);
    canvas.DrawGlowRoundedRect(330.0f, 580.0f, 120.0f, 80.0f, 16.0f, 4.0f,
                               kColorFocusGlow, 6, 3.0f);

    /* 交替带：形状 -> 文字 -> 形状 -> 形状。 */
    canvas.FillRoundedRect(520.0f, 580.0f, 160.0f, 80.0f, 16.0f,
                           D3DCOLOR_ARGB(255, 80, 160, 80));
    RECT text_rect = { 520, 580, 680, 660 };
    canvas.DrawText(24, "TEXT/文字", text_rect, D3DCOLOR_ARGB(255, 255, 255, 255),
                    DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    canvas.FillRoundedRect(700.0f, 580.0f, 160.0f, 80.0f, 16.0f,
                           D3DCOLOR_ARGB(255, 160, 80, 160));
    canvas.FillRoundedRect(880.0f, 580.0f, 160.0f, 80.0f, 16.0f,
                           D3DCOLOR_ARGB(255, 80, 80, 160));
}

void PosterWall::LoadShaderPresets()
{
    shaders_.clear();

    struct KnownName { const char* id; const char* zh; const char* en; };
    static const KnownName kKnown[] = {
        { "00-nearest",        "最近邻 (原始)", "Nearest" },
        { "01-sharp-bilinear", "锐利双线性",    "Sharp Bilinear" },
        { "02-bilinear",       "双线性平滑",    "Bilinear" },
        { "03-lcd-grid",       "LCD 点阵",      "LCD3X" },
        { "04-scanlines",      "怀旧扫描线",    "Scanlines" },
        { "05-crt-geom",       "CRT 曲面",      "CRT Geom" },
        { "06-crt-lottes",     "CRT Lottes",    "CRT Lottes" },
        { "07-crt-easymode",   "CRT EasyMode",  "CRT EasyMode" },
        { "08-hq2x",           "HQ2x",          "HQ2x" },
        { "09-hq3x",           "HQ3x",          "HQ3x" },
        { "10-hq4x",           "HQ4x",          "HQ4x" },
        { "11-xbr-lv2-fast",   "xBR Fast",      "xBR Fast" },
        { "12-5xbr-hyllian",   "5xBR Hyllian",  "5xBR Hyllian" },
        { "13-super-2xsai",    "Super 2xSaI",   "Super 2xSaI" },
        { "14-2xsai",          "2xSaI",         "2xSaI" },
        { "15-super-eagle",    "Super Eagle",   "Super Eagle" },
        { "16-scale2x",        "Scale2x / EPX", "Scale2x / EPX" }
    };
    const size_t known_count = sizeof(kKnown) / sizeof(kKnown[0]);

    std::string dir = asset_dir_ + "assets\\shaders\\";
    std::string pattern = dir + "*.hlslp";
    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA(pattern.c_str(), &fd);
    if (hFind != INVALID_HANDLE_VALUE)
    {
        do
        {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
                continue;
            std::string fname(fd.cFileName);
            if (fname.size() <= 6)
                continue;
            std::string ext = fname.substr(fname.size() - 6);
            for (size_t i = 0; i < ext.size(); ++i)
                ext[i] = (char)tolower((unsigned char)ext[i]);
            if (ext != ".hlslp")
                continue;

            ShaderPresetItem item;
            item.id = fname.substr(0, fname.size() - 6);

            bool matched = false;
            for (size_t k = 0; k < known_count; ++k)
            {
                if (item.id == kKnown[k].id)
                {
                    item.label_zh = kKnown[k].zh;
                    item.label_en = kKnown[k].en;
                    matched = true;
                    break;
                }
            }
            if (!matched)
            {
                std::string label;
                FILE* fp = fopen((dir + fname).c_str(), "rb");
                if (fp != NULL)
                {
                    char line[256];
                    while (fgets(line, sizeof(line), fp) != NULL)
                    {
                        if (strncmp(line, "salvia_label", 12) == 0 && line[12] != '_')
                        {
                            char* eq = strchr(line, '=');
                            if (eq != NULL)
                            {
                                label = eq + 1;
                                while (!label.empty() && (label[0] == ' ' || label[0] == '\t' || label[0] == '"'))
                                    label.erase(0, 1);
                                while (!label.empty() && (label[label.size() - 1] == '\r' || label[label.size() - 1] == '\n' ||
                                                          label[label.size() - 1] == ' ' || label[label.size() - 1] == '"'))
                                    label.erase(label.size() - 1);
                            }
                            break;
                        }
                    }
                    fclose(fp);
                }
                if (label.empty()) label = item.id;
                item.label_zh = label;
                item.label_en = label;
            }
            shaders_.push_back(item);
        } while (FindNextFileA(hFind, &fd));
        FindClose(hFind);
    }

    if (shaders_.empty())
    {
        for (size_t k = 0; k < 5; ++k)
        {
            ShaderPresetItem item;
            item.id = kKnown[k].id;
            item.label_zh = kKnown[k].zh;
            item.label_en = kKnown[k].en;
            shaders_.push_back(item);
        }
    }
    std::sort(shaders_.begin(), shaders_.end());
}

void PosterWall::SyncShaderIndex()
{
    if (shaders_.empty())
    {
        shader_idx_ = 0;
        return;
    }
    std::string wanted = shader_id_;
    if (wanted.empty())
        wanted = (scanlines_enabled_ == 1) ? "04-scanlines" : "01-sharp-bilinear";

    int found = -1;
    for (size_t i = 0; i < shaders_.size(); ++i)
    {
        if (shaders_[i].id == wanted)
        {
            found = (int)i;
            break;
        }
    }
    if (found < 0)
    {
        for (size_t i = 0; i < shaders_.size(); ++i)
        {
            if (shaders_[i].id == "01-sharp-bilinear")
            {
                found = (int)i;
                break;
            }
        }
    }
    if (found < 0) found = 0;
    shader_idx_ = found;
    shader_id_ = shaders_[shader_idx_].id;
    scanlines_enabled_ = (shader_id_ == "04-scanlines") ? 1 : 0;
}

const char* PosterWall::CurrentShaderLabel() const
{
    if (shader_idx_ >= 0 && shader_idx_ < (int)shaders_.size())
        return (language_ == 0) ? shaders_[shader_idx_].label_zh.c_str()
                                : shaders_[shader_idx_].label_en.c_str();
    return (language_ == 0) ? "锐利双线性" : "Sharp Bilinear";
}

void PosterWall::OpenSearchOverlay()
{
    search_open_ = true;
    search_in_results_ = false;
    search_uppercase_ = false;
    search_kb_idx_ = kSearchKbDefaultIdx;
    search_res_idx_ = 0;
    /* 默认搜索全平台，避免停留在红白机等单平台时漏搜其他机种游戏。 */
    search_scope_ = -1;
#ifndef _XBOX
    memset(prev_search_keys_, 0, sizeof(prev_search_keys_));
    /* 吃掉刚按下的 'F'，避免打开搜索框瞬间自动打入一个 F。 */
    prev_search_keys_['F' - 'A'] = KeyDown('F');
#endif
    RebuildSearchResults();
}

void PosterWall::StepSearchScope(int delta)
{
    std::vector<int> scopes;
    scopes.push_back(-1); /* 全平台 */
    for (int c = 0; c < kPlatformCount; ++c)
    {
        if (!Library(kPlatforms[c].sys).empty())
            scopes.push_back(c);
    }

    int cur_pos = 0;
    for (size_t i = 0; i < scopes.size(); ++i)
    {
        if (scopes[i] == search_scope_)
        {
            cur_pos = (int)i;
            break;
        }
    }

    const int n = (int)scopes.size();
    if (n > 0)
    {
        int next_pos = (cur_pos + delta) % n;
        if (next_pos < 0) next_pos += n;
        search_scope_ = scopes[next_pos];
    }
    else
    {
        search_scope_ = -1;
    }

    RebuildSearchResults();
}

void PosterWall::RebuildSearchResults()
{
    Invalidate();
    search_results_.clear();
    search_res_idx_ = 0;

    int start_sys = 0;
    int end_sys = kPlatformCount;
    if (search_scope_ >= 0 && search_scope_ < kPlatformCount)
    {
        start_sys = search_scope_;
        end_sys = search_scope_ + 1;
    }

    for (int c = start_sys; c < end_sys; ++c)
    {
        const SystemKey sys = kPlatforms[c].sys;
        const std::vector<RomEntry>& lib = Library(sys);
        for (size_t i = 0; i < lib.size(); ++i)
        {
            const RomEntry& rom = lib[i];
            if (search_scope_ >= 0 && !filters_[sys].Matches(rom)) continue;
            OfflineTitle ot;
            std::string title = rom.display_name;
            if (OfflineIndex::Instance().Resolve(rom, &ot))
            {
                if (language_ == 0 && !ot.title_zh.empty()) title = ot.title_zh;
                else if (language_ != 0 && !ot.title_en.empty()) title = ot.title_en;
                else if (!ot.title_zh.empty()) title = ot.title_zh;
                else if (!ot.title_en.empty()) title = ot.title_en;
            }
            else if (!rom.user_title.empty())
            {
                title = rom.user_title;
                ot.title_zh = rom.user_title;
            }

            const bool has_user_title = !rom.user_title.empty();
            const int score = LiangJHPinyin::ScoreRomMatch(
                title, ot.title_zh, ot.title_en, rom.short_name, has_user_title, search_query_);
            if (score > 0)
            {
                SearchMatch m;
                m.sys = sys;
                m.full_path = rom.full_path;
                m.zip_member = rom.zip_member;
                m.short_name = rom.short_name;
                m.title = title;
                m.score = score;
                search_results_.push_back(m);
            }
        }
    }

    /* 按相关度降序稳定排序：确保开头/全拼命中优先于中间命中或标签命中。 */
    if (!search_query_.empty() && search_results_.size() > 1)
    {
        std::stable_sort(search_results_.begin(), search_results_.end(), CompareSearchMatch);
    }
    if (search_results_.empty())
        search_in_results_ = false;
}

void PosterWall::LocateSearchMatch(const SearchMatch& chosen)
{
    const int target_cat = CategoryForSys(chosen.sys);
    bool cleared_filter = false;

    /* 若目标平台启用了街机筛选且该游戏被过滤隐藏，则自动重置筛选以确保能准确定位。 */
    if (ArcadeFilter::Supports(chosen.sys) && filters_[chosen.sys].Active())
    {
        const std::vector<RomEntry>& root = RootLibrary(chosen.sys);
        for (size_t i = 0; i < root.size(); ++i)
        {
            if (EqualsIgnoreCase(root[i].full_path, chosen.full_path))
            {
                if (!filters_[chosen.sys].Matches(root[i]))
                {
                    filters_[chosen.sys].fields.resetFilters();
                    filters_[chosen.sys].fields.onlyParents = false;
                    cleared_filter = true;
                }
                break;
            }
        }
    }

    search_open_ = false;
    search_in_results_ = false;
    category_ = target_cat;
    sidebar_sel_ = target_cat;
    in_sidebar_ = false;
    focus_scale_ = 1.0f;
    if (VisibleCategoryIndex(target_cat) < 0)
        RebuildVisibleCategories();

    bool located = false;
    if (!chosen.zip_member.empty())
    {
        /* ZIP 合集内的游戏：展开到成员所在的子目录并精准选中该卡片，方便直接收藏或启动。 */
        const size_t sep = chosen.full_path.find('|');
        const std::string archive_path =
            (sep == std::string::npos) ? chosen.full_path : chosen.full_path.substr(0, sep);
        ReloadCategory(0, 0, archive_path.c_str());

        const std::vector<RomEntry>& root = RootLibrary(chosen.sys);
        for (size_t i = 0; i < root.size(); ++i)
        {
            if (EqualsIgnoreCase(root[i].full_path, archive_path))
            {
                const size_t slash = chosen.zip_member.rfind('/');
                const std::string prefix =
                    (slash == std::string::npos) ? std::string() : chosen.zip_member.substr(0, slash + 1);
                located = BrowseZip(root[i], prefix, chosen.zip_member);
                break;
            }
        }
    }
    else
    {
        ReloadCategory(0, 0, chosen.full_path.c_str());
        located = !cards_.empty() && EqualsIgnoreCase(FocusedCard().full_path, chosen.full_path);
    }

    ui_audio_.PlaySfx(UI_SFX_CONFIRM);
    if (located)
    {
        const std::string shown_name = chosen.title.empty() ? FocusedCard().title : chosen.title;
        const std::string msg = cleared_filter
            ? (std::string(T("已清除筛选并定位：", "Filter cleared, located: ")) + shown_name)
            : (std::string(T("已定位：", "Located: ")) + shown_name);
        toast_ = TextTruncateByWidth(msg, 2100);
        toast_timer_ = 2.0f;
    }
}

void PosterWall::RenderSearchOverlay(D3D9Canvas& canvas)
{
    if (!search_open_)
        return;

    /* 暖白不透明全屏面板：避免底图透影干扰，视觉清爽聚焦。 */
    canvas.FillRoundedRect(0.0f, 0.0f, kScreenW, kScreenH, 0.0f, kColorOverlayBg);

    RECT title_rc = { 40, 22, 644, 68 };
    canvas.DrawText(32, T("搜索游戏（拼音 / 首字母 / 英文）", "Search Games (Pinyin / A-Z)"),
                    title_rc, kColorText, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    const bool scope_all = (search_scope_ < 0 || search_scope_ >= kPlatformCount);
    const char* scope_name = scope_all
        ? T("全平台", "All Systems")
        : T(PlatformAt(search_scope_).name_zh, PlatformAt(search_scope_).name_en);
    std::string scope_label = std::string(T("范围：", "Scope: ")) +
                              scope_name +
                              T(" (Y/LT/RT 切换)", " (Y/LT/RT)");
    RECT scope_rc = { 656, 24, 1240, 66 };
    canvas.DrawText(22, scope_label.c_str(), scope_rc, kColorFocus,
                    DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

    /* 搜索输入框 */
    const float box_x = kSearchKbX0;
    const float box_y = 78.0f;
    const float box_w = kSearchKbW;
    const float box_h = 60.0f;
    canvas.FillRoundedRect(box_x, box_y, box_w, box_h, 14.0f, kColorCard);
    canvas.DrawRoundedRectOutline(box_x, box_y, box_w, box_h, 14.0f, 2.5f,
                                  !search_in_results_ ? kColorFocus : D3DCOLOR_XRGB(0xD0, 0xCC, 0xC2));
    std::string shown_q = search_query_.empty()
        ? T("例：hun / hdl 搜魂斗罗 / nuzhi", "e.g. hun / hdl / mario")
        : (search_query_ + "_");
    RECT q_rc = { (LONG)(box_x + 18.0f), (LONG)box_y, (LONG)(box_x + box_w - 18.0f), (LONG)(box_y + box_h) };
    canvas.DrawText(24, shown_q.c_str(), q_rc,
                    search_query_.empty() ? kColorTextMuted : kColorText,
                    DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    /* 左侧 1-0 数字行 + 26 键 QWERTY（含切大写/退格）+ 底排清空/范围 */
    std::string scope_btn_label = scope_all
        ? std::string(T("范围：全平台", "Scope: All Systems"))
        : (std::string(T("范围：", "Scope: ")) + scope_name);

    for (int i = 0; i < kSearchKbKeyCount; ++i)
    {
        SearchKeyRect kr_geo = GetSearchKeyRect(i);
        const bool sel = (!search_in_results_ && search_kb_idx_ == i);
        const bool is_func = (kr_geo.ch == '\0');
        const bool is_case_active = (i == kSearchKbCaseIdx && search_uppercase_);

        D3DCOLOR bg = kColorCard;
        D3DCOLOR border = D3DCOLOR_XRGB(0xDC, 0xD8, 0xCF);
        float border_w = 1.5f;
        D3DCOLOR fg = kColorText;

        if (sel)
        {
            bg = kColorFocus;
            fg = D3DCOLOR_XRGB(0xFF, 0xFF, 0xFF);
        }
        else if (is_case_active)
        {
            bg = D3DCOLOR_XRGB(0xE8, 0xF5, 0xE8);
            border = kColorFocus;
            border_w = 2.0f;
            fg = kColorFocus;
        }
        else if (kr_geo.row == 0 || is_func)
        {
            bg = D3DCOLOR_XRGB(0xF1, 0xEE, 0xE7);
        }

        const float radius = (kr_geo.row == 4) ? 12.0f : 11.0f;
        canvas.FillRoundedRect(kr_geo.x, kr_geo.y, kr_geo.w, kr_geo.h, radius, bg);
        if (!sel)
            canvas.DrawRoundedRectOutline(kr_geo.x, kr_geo.y, kr_geo.w, kr_geo.h, radius, border_w, border);

        RECT kr = { (LONG)kr_geo.x, (LONG)kr_geo.y,
                    (LONG)(kr_geo.x + kr_geo.w), (LONG)(kr_geo.y + kr_geo.h) };
        if (!is_func)
        {
            char disp = kr_geo.ch;
            if (disp >= 'a' && disp <= 'z' && search_uppercase_)
                disp = (char)(disp - 'a' + 'A');
            char ch[2] = { disp, '\0' };
            canvas.DrawText(kr_geo.row == 0 ? 24 : 26, ch, kr, fg,
                            DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        else if (i == kSearchKbCaseIdx)
        {
            const char* label = search_uppercase_ ? T("切小写", "abc") : T("切大写", "ABC");
            canvas.DrawText(20, label, kr, fg, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        else if (i == kSearchKbDelIdx)
        {
            canvas.DrawText(20, T("退格", "Del"), kr, fg, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        else if (i == kSearchKbClearIdx)
        {
            canvas.DrawText(22, T("清空", "Clear"), kr, fg, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        else if (i == kSearchKbScopeIdx)
        {
            canvas.DrawText(22, scope_btn_label.c_str(), kr, fg, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
    }

    /* 右侧实时匹配结果列表 */
    const float res_x = 664.0f;
    const float res_y = 78.0f;
    const float res_w = 576.0f;
    const float res_h = 562.0f;
    canvas.FillRoundedRect(res_x, res_y, res_w, res_h, 16.0f, kColorCard);
    canvas.DrawRoundedRectOutline(res_x, res_y, res_w, res_h, 16.0f, 2.0f,
                                  search_in_results_ ? kColorFocus : D3DCOLOR_XRGB(0xDC, 0xD8, 0xCF));

    char count_buf[64];
    _snprintf(count_buf, sizeof(count_buf) - 1,
              T("匹配结果：共 %d 款", "Matches: %d"), (int)search_results_.size());
    count_buf[sizeof(count_buf) - 1] = '\0';
    RECT cnt_rc = { (LONG)(res_x + 20.0f), (LONG)(res_y + 12.0f),
                    (LONG)(res_x + res_w - 20.0f), (LONG)(res_y + 48.0f) };
    canvas.DrawText(22, count_buf, cnt_rc, kColorTextMuted, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    if (search_results_.empty())
    {
        RECT empty_rc = { (LONG)(res_x + 24.0f), (LONG)(res_y + 180.0f),
                          (LONG)(res_x + res_w - 24.0f), (LONG)(res_y + 230.0f) };
        canvas.DrawText(26, T("没有找到匹配的游戏", "No matching games found"),
                        empty_rc, kColorText, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        std::string sub_hint;
        if (!scope_all)
        {
            sub_hint = std::string(T("当前仅搜索「", "Searching ")) + scope_name +
                       T("」，按 Y 切换到全平台试试", " only — press Y for All Systems");
        }
        else if (!search_query_.empty())
        {
            sub_hint = T("可尝试输入拼音首字母，或按 X 退格重试",
                         "Try shorter initials or press X to delete");
        }
        else
        {
            sub_hint = T("请先在 Roms 目录放入游戏文件", "Add ROM files to Roms/ folders first");
        }
        RECT sub_rc = { (LONG)(res_x + 24.0f), (LONG)(res_y + 238.0f),
                        (LONG)(res_x + res_w - 24.0f), (LONG)(res_y + 286.0f) };
        canvas.DrawText(20, sub_hint.c_str(), sub_rc,
                        !scope_all ? kColorFocus : kColorTextMuted,
                        DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    else
    {
        const int visible = 7;
        const int total = (int)search_results_.size();
        int start = 0;
        if (search_res_idx_ >= visible)
            start = search_res_idx_ - visible + 1;
        if (start > total - visible)
            start = total - visible;
        if (start < 0) start = 0;

        for (int r = 0; r < visible && (start + r) < total; ++r)
        {
            const int idx = start + r;
            const SearchMatch& m = search_results_[idx];
            const float iy = res_y + 56.0f + r * 68.0f;
            const float ix = res_x + 16.0f;
            const float iw = res_w - 32.0f;
            const float ih = 58.0f;
            const bool sel = (search_in_results_ && idx == search_res_idx_);

            canvas.FillRoundedRect(ix, iy, iw, ih, 12.0f,
                                   sel ? D3DCOLOR_XRGB(0xE8, 0xF5, 0xE8)
                                       : D3DCOLOR_XRGB(0xF6, 0xF5, 0xF1));
            if (sel)
                canvas.DrawRoundedRectOutline(ix, iy, iw, ih, 12.0f, 3.0f, kColorFocus);

            /* 平台短标签 */
            const SystemPlatformSpec& pspec = PlatformForSys(m.sys);
            canvas.FillRoundedRect(ix + 10.0f, iy + 12.0f, 84.0f, 34.0f, 8.0f,
                                   sel ? kColorFocus : D3DCOLOR_XRGB(0xE0, 0xDD, 0xD5));
            RECT tag_rc = { (LONG)(ix + 10.0f), (LONG)(iy + 12.0f),
                            (LONG)(ix + 94.0f), (LONG)(iy + 46.0f) };
            canvas.DrawText(18, T(pspec.name_zh, pspec.name_en), tag_rc,
                            sel ? D3DCOLOR_XRGB(0xFF, 0xFF, 0xFF) : kColorText,
                            DT_CENTER | DT_VCENTER | DT_SINGLELINE);

            std::string shown_title = TruncateTitleByWidth(m.title, 1400);
            RECT tr = { (LONG)(ix + 106.0f), (LONG)iy, (LONG)(ix + iw - 14.0f), (LONG)(iy + ih) };
            canvas.DrawText(22, shown_title.c_str(), tr, kColorText,
                            DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        }
    }

    RECT hint_rc = { 40, 656, 1240, 700 };
    canvas.DrawText(20,
                    search_in_results_
                        ? T("A 定位游戏    LB/RB 翻页    Y/LT/RT 切平台    左/B 返回键盘",
                            "A Locate    LB/RB Page    Y/LT/RT Scope    Left/B Back to Keyboard")
                        : T("A 输入    X 退格    Y/LT/RT 切平台    RB 选右侧结果    B 关闭（PC 可直接打字）",
                            "A Type   X Del   Y/LT/RT Scope   RB Pick Match   B Close (PC: type directly)"),
                    hint_rc, kColorTextMuted, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

void PosterWall::RenderArcadeFilter(D3D9Canvas& canvas)
{
    if (filter_row_ < 0) return;
    canvas.FillRoundedRect(0, 0, kScreenW, kScreenH, 0, D3DCOLOR_ARGB(140, 0, 0, 0));
    canvas.FillSoftShadowRect(220, 118, 840, 492, 22, 14, D3DCOLOR_ARGB(46, 0, 0, 0));
    canvas.FillRoundedRect(218, 112, 844, 496, 22, kColorOverlayBg);
    RECT title = { 260, 136, 1020, 194 };
    std::string heading = std::string(T("街机筛选  ·  ", "Arcade Filters  ·  ")) +
                          T(kPlatforms[sidebar_sel_].name_zh, kPlatforms[sidebar_sel_].name_en);
    canvas.DrawText(32, heading.c_str(), title, kColorText, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    const char* labels[] = { T("厂商","Manufacturer"), T("年份","Year"), T("系统","System"), T("仅显示父集","Parents only") };
    const char* all = T("全部","All");
    const char* raw_values[] = {
        draft_.posManufacturer < 0 ? all : draft_.manufacturers[draft_.posManufacturer].c_str(),
        draft_.posYear < 0 ? all : draft_.years[draft_.posYear].c_str(),
        draft_.posSystem < 0 ? all : draft_.systems[draft_.posSystem].c_str(),
        draft_.onlyParents ? T("开启","ON") : T("关闭","OFF")
    };
    for (int i = 0; i < 4; ++i)
    {
        float y = 212.0f + 74.0f * i;
        bool selected = (i == filter_row_);
        canvas.FillSoftShadowRect(250.0f, y + 3.0f, 780.0f, 58.0f, 14.0f, 6.0f, D3DCOLOR_ARGB(20, 0, 0, 0));
        canvas.FillRoundedRect(248.0f, y, 784.0f, 60.0f, 14.0f, kColorCard);
        if (selected)
        {
            canvas.DrawGlowRoundedRect(246.0f, y - 2.0f, 788.0f, 64.0f, 16.0f, 4.0f, kColorFocusGlow, 4, 2.0f);
            canvas.DrawRoundedRectOutline(246.0f, y - 2.0f, 788.0f, 64.0f, 16.0f, 3.5f, kColorFocus);
        }
        RECT label = { 274, (LONG)y, 500, (LONG)(y + 60.0f) };
        RECT value = { 504, (LONG)y, 1006, (LONG)(y + 60.0f) };
        canvas.DrawText(24, labels[i], label, kColorText, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        std::string shown_val = selected ? (std::string("< ") + raw_values[i] + " >") : std::string(raw_values[i]);
        canvas.DrawText(23, shown_val.c_str(), value,
                        selected ? kColorFocus : kColorTextMuted, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }
    RECT hint = { 260, 526, 1020, 586 };
    canvas.DrawText(21, T("上下选择   左右切换   A 应用   X 重置   B 取消",
        "Up/Down Select   Left/Right Change   A Apply   X Reset   B Cancel"), hint,
        kColorTextMuted, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

const char* PosterWall::DetailAspect() const { return AspectModeLabel(aspect_ratio_, language_); }

IDirect3DTexture9* PosterWall::DetailCover(D3D9Canvas& canvas)
{
    DisplayCard& card = cards_[focus_];
    if (!card.cover_checked && !card.short_name.empty()) {
        card.cover_checked = true;
        const std::string base = CoverBase(card.sys, card.short_name);
        cover_cache_.GetInfo(card.cover_key, base + ".dds", base + ".png", &card.cover);
    }
    if (card.cover.texture) return card.cover.texture;
    int key = card.sys;
    if (key == SYS_GB || key == SYS_GBC) key = SYS_GBA;
    if (key == SYS_FBA || key == SYS_MAME) key = SYS_ARCADE;
    if (!placeholder_attempted_[key]) {
        placeholder_attempted_[key] = true;
        placeholder_[key] = CreatePlaceholder(canvas.Device(), card.sys, false);
    }
    return placeholder_[key];
}

void PosterWall::Render(D3D9Canvas& canvas)
{
    dirty_ = false;
    if (shape_probe_)
    {
        RenderShapeProbe(canvas);
        return;
    }

    if (detail_.open && FocusedCard().has_rom)
        RenderDetails(canvas);
    else {
        RenderSidebar(canvas);
        RenderHeader(canvas);
        RenderCards(canvas);
        RenderHints(canvas);
    }
    RenderSettings(canvas);
    RenderSearchOverlay(canvas);
    RenderArcadeFilter(canvas);
    RenderSavePanel(canvas);
    RenderToast(canvas);
    RenderExitConfirm(canvas);
}
