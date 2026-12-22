#include "quickoverlay.h"

#include <menus/gamemenu.h>
#include <io/joystick.h>
#include <io/statesram.h>
#include <const/constant.h>
#include <const/menuconst.h>
#include <font/fonts.h>
#include <gfx/SDL_gfxPrimitives.h>
#include <cheats/cheatmanager.h>
#include <video/shaderpreset.h>
#include "locale_manager.h" /* 公共库单例：$(LJHRootDir)include\liangjh 已在包含路径 */
#include "launch_context.h"

#include <SDL.h>
#include <SDL_image.h>

#include <stdio.h>
#include <sstream>
#include <string>
#include <string.h>
#include <vector>

bool g_liangjhCaptureOverlay = false;
bool g_liangjhSlotTest = false;

namespace
{
enum OverlayMode
{
    MODE_MAIN = 0,
    MODE_SAVE_SLOTS = 1,
    MODE_LOAD_SLOTS = 2,
    MODE_OPTIONS = 3,
    MODE_CHEATS = 4,
    MODE_DISC_SELECT = 5
};

enum MainAction
{
    ACT_RESUME = 0,
    ACT_COIN,
    ACT_DISC,
    ACT_SAVE,
    ACT_LOAD,
    ACT_OPTIONS,
    ACT_CHANGE
};

const int kPanelX = 70;
const int kPanelY = 448;
const int kPanelW = 1140;
const int kPanelH = 228;
const int kButtonY = 492;
const int kButtonH = 112;

enum OverlayKeyId
{
    OK_RESUME = 0,
    OK_SAVE,
    OK_LOAD,
    OK_VIDEO,
    OK_CHANGE,
    OK_PAUSED,
    OK_SLOT_TITLE,
    OK_SLOT_EMPTY,
    OK_SLOT_LABEL,
    OK_SLOT_HINT,
    OK_SLOT_OVERWRITE,
    OK_OPT_TITLE,
    OK_OPT_ASPECT,
    OK_OPT_ASPECT_43,
    OK_OPT_ASPECT_32,
    OK_OPT_ASPECT_169,
    OK_OPT_ASPECT_FULL,
    OK_OPT_SCANLINE,
    OK_OPT_ON,
    OK_OPT_OFF,
    OK_OPT_CHEATS,
    OK_OPT_CHEATS_NONE,
    OK_OPT_CHEATS_SKIPPED,
    OK_OPT_BACK,
    OK_CHEAT_TITLE,
    OK_CHEAT_HINT,
    OK_CHEAT_SKIPPED,
    OK_COIN,
    OK_DISC,
    OK_DISC_TITLE,
    OK_DISC_ITEM,
    OK_DISC_CURRENT,
    OK_DISC_HINT,
    OK_COUNT
};

const char* kOverlayKeys[OK_COUNT] = {
    "overlay.resume",
    "overlay.save",
    "overlay.load",
    "overlay.video",
    "overlay.change",
    "overlay.paused",
    "overlay.slot.title",
    "overlay.slot.empty",
    "overlay.slot.label",
    "overlay.slot.hint",
    "overlay.slot.overwrite",
    "overlay.opt.title",
    "overlay.opt.aspect",
    "overlay.opt.aspect.43",
    "overlay.opt.aspect.32",
    "overlay.opt.aspect.169",
    "overlay.opt.aspect.full",
    "overlay.opt.scanline",
    "overlay.opt.on",
    "overlay.opt.off",
    "overlay.opt.cheats",
    "overlay.opt.cheats.none",
    "overlay.opt.cheats.skipped",
    "overlay.opt.back",
    "overlay.cheat.title",
    "overlay.cheat.hint",
    "overlay.cheat.skipped",
    "overlay.coin",
    "overlay.disc",
    "overlay.disc.title",
    "overlay.disc.item",
    "overlay.disc.current",
    "overlay.disc.hint"
};

const char* kFallbackEn[OK_COUNT] = {
    "Resume",
    "Save State",
    "Load State",
    "Video & Options",
    "Change Game",
    "GAME PAUSED",
    "SELECT SAVE SLOT",
    "EMPTY SLOT",
    "SLOT",
    "A Select    B Back",
    "Overwrite this slot?  A Confirm    B Cancel",
    "VIDEO & OPTIONS",
    "Aspect Ratio",
    "Classic 4:3",
    "Classic 3:2",
    "Classic 16:9",
    "Fill Screen",
    "Scanlines",
    "ON",
    "OFF",
    "Cheats",
    "No cheats",
    "Skipped",
    "Back to Menu",
    "CHEATS",
    "A Toggle    B Back",
    "Skipped (no code/invalid):",
    "+1 Coin",
    "Disc",
    "SELECT DISC",
    "Disc %u",
    "Active",
    "A Swap Disc    B Back"
};

std::string g_overlay_texts[OK_COUNT];
std::string g_overlay_loaded_lang;

void LoadOverlayLocale(const char* lang_code)
{
    std::string lang = (lang_code != NULL) ? lang_code : "en_US";
    if (lang == g_overlay_loaded_lang)
        return;

    std::string ini_path = Constant::getAppDir() + Constant::getFileSep() +
        "assets" + Constant::getFileSep() + "i18n" + Constant::getFileSep() +
        ((lang.compare(0, 2, "zh") == 0) ? "zh.ini" : "en.ini");
    LocaleManager& locale = LocaleManager::Instance();
    locale.Load(ini_path);
    locale.SetLanguage(lang);
    for (int i = 0; i < OK_COUNT; ++i)
    {
        std::string val = locale.Get(kOverlayKeys[i]);
        if (val.empty() || val[0] == '[')
            val = kFallbackEn[i];
        g_overlay_texts[i] = val;
    }
    g_overlay_loaded_lang = lang;
}

const char* TText(int index)
{
    if (index < 0 || index >= OK_COUNT)
        return "";
    return g_overlay_texts[index].c_str();
}

void DrawRoundedCard(SDL_Surface* surface, int x, int y, int w, int h, int rad,
                     Uint8 r, Uint8 g, Uint8 b, bool shadow)
{
    if (shadow)
    {
        roundedBoxRGBA(surface,
                       (Sint16)(x + 4), (Sint16)(y + 6),
                       (Sint16)(x + w + 3), (Sint16)(y + h + 5),
                       (Sint16)rad, 0, 0, 0, 48);
    }
    roundedBoxRGBA(surface,
                   (Sint16)x, (Sint16)y,
                   (Sint16)(x + w - 1), (Sint16)(y + h - 1),
                   (Sint16)rad, r, g, b, 255);
}

void DrawFocusOutline(SDL_Surface* surface, int x, int y, int w, int h, int rad)
{
    roundedRectangleRGBA(surface,
                         (Sint16)(x - 3), (Sint16)(y - 3),
                         (Sint16)(x + w + 2), (Sint16)(y + h + 2),
                         (Sint16)(rad + 2), 0x22, 0xC5, 0x5E, 140);
    for (int t = 0; t < 3; ++t)
    {
        roundedRectangleRGBA(surface,
                             (Sint16)(x - t), (Sint16)(y - t),
                             (Sint16)(x + w - 1 + t), (Sint16)(y + h - 1 + t),
                             (Sint16)(rad + t), 0x10, 0x7C, 0x10, 255);
    }
}

void DrawBorderOutline(SDL_Surface* surface, int x, int y, int w, int h, int rad,
                       Uint8 r, Uint8 g, Uint8 b)
{
    roundedRectangleRGBA(surface,
                         (Sint16)x, (Sint16)y,
                         (Sint16)(x + w - 1), (Sint16)(y + h - 1),
                         (Sint16)rad, r, g, b, 255);
}

void DrawTextCenteredInBox(SDL_Surface* surface, TTF_Font* font, const char* text,
                           int cx, int cy, SDL_Color color)
{
    if (!font || !surface || text == NULL || text[0] == '\0')
        return;
    int tw = 0, th = 0;
    Fonts::getSize(font, std::string(text), tw, th);
    Fonts::drawTextTransparent(surface, font, text, cx - tw / 2, cy - th / 2, color);
}

// Truncate a UTF-8 string on character boundaries using display columns
// (ASCII = 1 column, multibyte = 2 columns) so Chinese labels never split.
std::string TruncateUtf8(const std::string& text, std::size_t max_cols)
{
    std::size_t i = 0;
    std::size_t cols = 0;
    std::size_t limit_cols = (max_cols > 2) ? (max_cols - 2) : max_cols;
    std::size_t cut_pos = 0;
    bool cut_ready = false;

    while (i < text.size())
    {
        unsigned char c = (unsigned char)text[i];
        std::size_t char_len = 1;
        std::size_t char_cols = 1;
        if ((c & 0x80) == 0)
        {
            char_len = 1;
            char_cols = 1;
        }
        else if ((c & 0xE0) == 0xC0)
        {
            char_len = 2;
            char_cols = 2;
        }
        else if ((c & 0xF0) == 0xE0)
        {
            char_len = 3;
            char_cols = 2;
        }
        else if ((c & 0xF8) == 0xF0)
        {
            char_len = 4;
            char_cols = 2;
        }
        if (i + char_len > text.size())
            break;

        if (!cut_ready && cols + char_cols > limit_cols)
        {
            cut_pos = i;
            cut_ready = true;
        }
        if (cols + char_cols > max_cols)
            return text.substr(0, cut_ready ? cut_pos : i) + "..";

        cols += char_cols;
        i += char_len;
    }
    return text;
}

void DrawTextLeftVCenter(SDL_Surface* surface, TTF_Font* font, const char* text,
                         int x, int cy, SDL_Color color)
{
    if (!font || !surface || text == NULL || text[0] == '\0')
        return;
    int tw = 0, th = 0;
    Fonts::getSize(font, std::string(text), tw, th);
    Fonts::drawTextTransparent(surface, font, text, x, cy - th / 2, color);
}

void DrawTextRightVCenter(SDL_Surface* surface, TTF_Font* font, const char* text,
                          int right_x, int cy, SDL_Color color)
{
    if (!font || !surface || text == NULL || text[0] == '\0')
        return;
    int tw = 0, th = 0;
    Fonts::getSize(font, std::string(text), tw, th);
    Fonts::drawTextTransparent(surface, font, text, right_x - tw, cy - th / 2, color);
}

bool ConsumeKey(t_joy_state& inputs, int key)
{
    if (inputs.keyboard_state[key].keyjoydown)
    {
        inputs.keyboard_state[key].keyjoydown = false;
        return true;
    }
    return false;
}

std::string SlotStatePath(int slot)
{
    std::string path = romPaths.savestate;
    if (slot > 0)
    {
        char suffix[8];
        sprintf(suffix, "%d", slot);
        path += suffix;
    }
    return path;
}

bool SlotStateExists(int slot)
{
    std::string path = Constant::checkPath(SlotStatePath(slot));
    FILE* fp = fopen(path.c_str(), "rb");
    if (fp != NULL)
    {
        fclose(fp);
        return true;
    }
    return false;
}

void DrawTopPill(SDL_Surface* surface, const char* title, SDL_Color text_color)
{
    int tw = 0, th = 0;
    TTF_Font* font = Fonts::getFont(Fonts::FONTBIG);
    if (font != NULL)
        Fonts::getSize(font, std::string(title), tw, th);
    int pill_w = tw + 80;
    if (pill_w < 280) pill_w = 280;
    if (pill_w > 640) pill_w = 640;
    int pill_h = 54;
    int pill_x = (surface->w - pill_w) / 2;
    int pill_y = 34;

    DrawRoundedCard(surface, pill_x, pill_y, pill_w, pill_h, 27, 0xF7, 0xF6, 0xF2, true);
    DrawBorderOutline(surface, pill_x, pill_y, pill_w, pill_h, 27, 0xDD, 0xDA, 0xD2);
    DrawTextCenteredInBox(surface, font, title,
                          pill_x + pill_w / 2, pill_y + pill_h / 2, text_color);
}

// 纯 C++ 32 位软件最近邻缩放绘制：避免 Win32 旧版 SDL.dll 中 SDL_SoftStretch 的
// 运行时汇编桩触发 DEP(0xC0000005) 崩溃，并确保目标区域的 Alpha 通道不透明。
void StretchSurfaceNearest32(SDL_Surface* src, SDL_Surface* dst, const SDL_Rect& dst_rect)
{
    if (src == NULL || dst == NULL || src->w <= 0 || src->h <= 0 || dst_rect.w <= 0 || dst_rect.h <= 0)
        return;
    if (src->format == NULL || dst->format == NULL ||
        src->format->BytesPerPixel != 4 || dst->format->BytesPerPixel != 4)
        return;

    int x0 = (int)dst_rect.x;
    int y0 = (int)dst_rect.y;
    int w = (int)dst_rect.w;
    int h = (int)dst_rect.h;
    int clip_x0 = (x0 < 0) ? 0 : x0;
    int clip_y0 = (y0 < 0) ? 0 : y0;
    int clip_x1 = (x0 + w > dst->w) ? dst->w : (x0 + w);
    int clip_y1 = (y0 + h > dst->h) ? dst->h : (y0 + h);
    if (clip_x0 >= clip_x1 || clip_y0 >= clip_y1)
        return;

    bool lock_src = SDL_MUSTLOCK(src) != 0;
    bool lock_dst = SDL_MUSTLOCK(dst) != 0;
    if (lock_src && SDL_LockSurface(src) != 0)
        return;
    if (lock_dst && SDL_LockSurface(dst) != 0)
    {
        if (lock_src) SDL_UnlockSurface(src);
        return;
    }

    const Uint32 alpha_mask = dst->format->Amask;
    for (int y = clip_y0; y < clip_y1; ++y)
    {
        int sy = ((y - y0) * src->h) / h;
        if (sy < 0) sy = 0;
        if (sy >= src->h) sy = src->h - 1;
        const Uint32* srow = (const Uint32*)((const Uint8*)src->pixels + sy * src->pitch);
        Uint32* drow = (Uint32*)((Uint8*)dst->pixels + y * dst->pitch);
        for (int x = clip_x0; x < clip_x1; ++x)
        {
            int sx = ((x - x0) * src->w) / w;
            if (sx < 0) sx = 0;
            if (sx >= src->w) sx = src->w - 1;
            drow[x] = srow[sx] | alpha_mask;
        }
    }

    if (lock_dst) SDL_UnlockSurface(dst);
    if (lock_src) SDL_UnlockSurface(src);
}

// Keep only the displayed pixels while the slot selector is open.
struct SlotPreviews {
    SDL_Surface* pixels[3];
    bool present[3];
    bool loaded;
    SlotPreviews() : loaded(false) { memset(pixels, 0, sizeof(pixels)); }
    void clear() {
        for (int i = 0; i < 3; ++i) {
            if (pixels[i]) SDL_FreeSurface(pixels[i]);
            pixels[i] = NULL;
        }
        loaded = false;
    }
    void load(int slot, SDL_PixelFormat* fmt, SDL_Rect rect) {
        present[slot] = SlotStateExists(slot);
        if (!present[slot]) return;
        std::string path = Constant::checkPath(SlotStatePath(slot) + STATE_IMG_EXT);
        SDL_Surface* raw = IMG_Load(path.c_str());
        if (!raw) return;
        SDL_Surface* thumb = SDL_ConvertSurface(raw, fmt, SDL_SWSURFACE);
        SDL_FreeSurface(raw);
        if (!thumb) return;
        rect.x = rect.y = 0;
        pixels[slot] = SDL_CreateRGBSurface(SDL_SWSURFACE, rect.w, rect.h, 32,
            fmt->Rmask, fmt->Gmask, fmt->Bmask, fmt->Amask);
        if (pixels[slot]) {
            StretchSurfaceNearest32(thumb, pixels[slot], rect);
            SDL_SetAlpha(pixels[slot], 0, 255);
        }
        SDL_FreeSurface(thumb);
    }
};
SlotPreviews previews;

void DrawSlotSelector(SDL_Surface* surface, int selected, bool confirm_overwrite,
                      SDL_Color text_color, SDL_Color muted_color, SDL_Color green_color)
{
    DrawTopPill(surface, TText(OK_SLOT_TITLE), text_color);

    const int dock_x = 80;
    const int dock_y = 408;
    const int dock_w = 1120;
    const int dock_h = 280;
    DrawRoundedCard(surface, dock_x, dock_y, dock_w, dock_h, 20, 0xF7, 0xF6, 0xF2, true);

    const int card_w = 310;
    const int card_h = 204;
    const int card_y = 432;
    for (int slot = 0; slot < 3; ++slot)
    {
        int card_x = 125 + slot * 360;
        bool sel = (slot == selected);
        DrawRoundedCard(surface, card_x, card_y, card_w, card_h, 14,
                        sel ? 0xFF : 0xEF, sel ? 0xFF : 0xEC, sel ? 0xFF : 0xE6, sel);
        if (sel)
            DrawFocusOutline(surface, card_x, card_y, card_w, card_h, 14);
        else
            DrawBorderOutline(surface, card_x, card_y, card_w, card_h, 14, 0xCC, 0xC8, 0xBE);

        SDL_Rect thumb_rect;
        thumb_rect.x = (Sint16)(card_x + 12);
        thumb_rect.y = (Sint16)(card_y + 12);
        thumb_rect.w = (Uint16)(card_w - 24);
        thumb_rect.h = 132;

        if (!previews.loaded) previews.load(slot, surface->format, thumb_rect);
        bool has_state = previews.present[slot];
        if (previews.pixels[slot])
            SDL_BlitSurface(previews.pixels[slot], NULL, surface, &thumb_rect);
        else
        {
            roundedBoxRGBA(surface,
                           thumb_rect.x, thumb_rect.y,
                           (Sint16)(thumb_rect.x + thumb_rect.w - 1),
                           (Sint16)(thumb_rect.y + thumb_rect.h - 1),
                           8, 0xE2, 0xDF, 0xD7, 255);
            DrawTextCenteredInBox(surface, Fonts::getFont(Fonts::FONTSMALL),
                                  TText(OK_SLOT_EMPTY),
                                  card_x + card_w / 2, thumb_rect.y + thumb_rect.h / 2,
                                  muted_color);
        }

        char slot_label[48];
        sprintf(slot_label, "%s %d", TText(OK_SLOT_LABEL), slot + 1);
        DrawTextCenteredInBox(surface, Fonts::getFont(Fonts::FONTBIG), slot_label,
                              card_x + card_w / 2, card_y + card_h - 32,
                              has_state ? green_color : text_color);
    }

    DrawTextCenteredInBox(surface, Fonts::getFont(Fonts::FONTSMALL),
                          TText(OK_SLOT_HINT),
                          surface->w / 2, dock_y + dock_h - 22, muted_color);

    if (confirm_overwrite)
    {
        const int cw = 700;
        const int ch = 130;
        const int cx = (surface->w - cw) / 2;
        const int cy = (surface->h - ch) / 2 - 40;
        DrawRoundedCard(surface, cx, cy, cw, ch, 18, 0xFF, 0xFF, 0xFF, true);
        DrawFocusOutline(surface, cx, cy, cw, ch, 18);
        DrawTextCenteredInBox(surface, Fonts::getFont(Fonts::FONTBIG),
                              TText(OK_SLOT_OVERWRITE),
                              cx + cw / 2, cy + ch / 2, text_color);
    }
}

const struct AspectRatioEntry
{
    int mode;
    int salvia_ratio;
    int text_id;
} kAspectRatioMap[ASPECT_MODE_COUNT] = {
    { ASPECT_MODE_4_3,  RATIO_4_3,  OK_OPT_ASPECT_43   },
    { ASPECT_MODE_3_2,  RATIO_3_2,  OK_OPT_ASPECT_32   },
    { ASPECT_MODE_16_9, RATIO_16_9, OK_OPT_ASPECT_169  },
    { ASPECT_MODE_FILL, RATIO_FILL, OK_OPT_ASPECT_FULL }
};

int AspectTextIdForSalviaRatio(int salvia_ratio)
{
    for (int i = 0; i < ASPECT_MODE_COUNT; ++i)
    {
        if (kAspectRatioMap[i].salvia_ratio == salvia_ratio)
            return kAspectRatioMap[i].text_id;
    }
    return OK_OPT_ASPECT_43;
}

void DrawOptionsPanel(SDL_Surface* surface, GameMenu* gameMenu, int opt_sel,
                      SDL_Color text_color, SDL_Color muted_color, SDL_Color green_color)
{
    DrawTopPill(surface, TText(OK_OPT_TITLE), text_color);

    const int panel_w = 680;
    const int panel_h = 376;
    const int panel_x = (surface->w - panel_w) / 2;
    const int panel_y = 148;
    DrawRoundedCard(surface, panel_x, panel_y, panel_w, panel_h, 20, 0xF7, 0xF6, 0xF2, true);

    int cur_ratio = (gameMenu->current_ratio != NULL) ? *gameMenu->current_ratio : RATIO_4_3;
    const char* ratio_text = TText(AspectTextIdForSalviaRatio(cur_ratio));
    bool scanlines_on = false;
    #ifdef SALVIA_GPU_VIDEO
    if (gameMenu->current_shader != NULL)
        scanlines_on = (ShaderRegistry::instance()->idAt(*gameMenu->current_shader) == "04-scanlines");
    #endif

    CheatManager* cm = CheatManager::instance();
    std::vector<Cheat>& cheats = cm->list();
    std::string cheat_val_str;
    if (cheats.empty())
    {
        if (cm->skippedCount() > 0)
        {
            std::ostringstream oss;
            oss << TText(OK_OPT_CHEATS_SKIPPED) << " " << cm->skippedCount();
            cheat_val_str = oss.str();
        }
        else
        {
            cheat_val_str = TText(OK_OPT_CHEATS_NONE);
        }
    }
    else
    {
        std::ostringstream oss;
        oss << cheats.size();
        if (cm->skippedCount() > 0)
            oss << " (-" << cm->skippedCount() << ")";
        oss << " >";
        cheat_val_str = oss.str();
    }

    const char* labels[4] = {
        TText(OK_OPT_ASPECT),
        TText(OK_OPT_SCANLINE),
        TText(OK_OPT_CHEATS),
        TText(OK_OPT_BACK)
    };
    const char* values[4] = {
        ratio_text,
        scanlines_on ? TText(OK_OPT_ON) : TText(OK_OPT_OFF),
        cheat_val_str.c_str(),
        ""
    };

    for (int i = 0; i < 4; ++i)
    {
        int rx = panel_x + 28;
        int ry = panel_y + 24 + i * 74;
        int rw = panel_w - 56;
        int rh = 60;
        bool sel = (i == opt_sel);

        DrawRoundedCard(surface, rx, ry, rw, rh, 12,
                        sel ? 0xFF : 0xEF, sel ? 0xFF : 0xEC, sel ? 0xFF : 0xE6, sel);
        if (sel)
            DrawFocusOutline(surface, rx, ry, rw, rh, 12);
        else
            DrawBorderOutline(surface, rx, ry, rw, rh, 12, 0xD6, 0xD2, 0xC8);

        DrawTextLeftVCenter(surface, Fonts::getFont(Fonts::FONTBIG),
                            labels[i], rx + 24, ry + rh / 2, text_color);
        if (values[i][0] != '\0')
        {
            DrawTextRightVCenter(surface, Fonts::getFont(Fonts::FONTBIG),
                                 values[i], rx + rw - 24, ry + rh / 2,
                                 sel ? green_color : muted_color);
        }
    }

    DrawTextCenteredInBox(surface, Fonts::getFont(Fonts::FONTSMALL),
                          TText(OK_SLOT_HINT),
                          surface->w / 2, panel_y + panel_h - 24, muted_color);
}

void DrawCheatsPanel(SDL_Surface* surface, int cheat_sel,
                     SDL_Color text_color, SDL_Color muted_color, SDL_Color green_color)
{
    DrawTopPill(surface, TText(OK_CHEAT_TITLE), text_color);

    const int panel_w = 760;
    const int panel_h = 430;
    const int panel_x = (surface->w - panel_w) / 2;
    const int panel_y = 128;
    DrawRoundedCard(surface, panel_x, panel_y, panel_w, panel_h, 20, 0xF7, 0xF6, 0xF2, true);

    CheatManager* cm = CheatManager::instance();
    std::vector<Cheat>& cheats = cm->list();
    const int visible = 5;
    int start = 0;
    if (cheat_sel >= visible)
        start = cheat_sel - visible + 1;

    for (int row = 0; row < visible && (start + row) < (int)cheats.size(); ++row)
    {
        int idx = start + row;
        int rx = panel_x + 28;
        int ry = panel_y + 24 + row * 70;
        int rw = panel_w - 56;
        int rh = 56;
        bool sel = (idx == cheat_sel);

        DrawRoundedCard(surface, rx, ry, rw, rh, 12,
                        sel ? 0xFF : 0xEF, sel ? 0xFF : 0xEC, sel ? 0xFF : 0xE6, sel);
        if (sel)
            DrawFocusOutline(surface, rx, ry, rw, rh, 12);
        else
            DrawBorderOutline(surface, rx, ry, rw, rh, 12, 0xD6, 0xD2, 0xC8);

        std::string desc = TruncateUtf8(cheats[idx].desc, 34);
        DrawTextLeftVCenter(surface, Fonts::getFont(Fonts::FONTSMALL),
                            desc.c_str(), rx + 20, ry + rh / 2, text_color);

        const char* state_str = cheats[idx].enabled ? TText(OK_OPT_ON) : TText(OK_OPT_OFF);
        DrawTextRightVCenter(surface, Fonts::getFont(Fonts::FONTSMALL),
                             state_str, rx + rw - 20, ry + rh / 2,
                             cheats[idx].enabled ? green_color : muted_color);
    }

    if (cm->skippedCount() > 0)
    {
        std::ostringstream oss;
        oss << TText(OK_CHEAT_SKIPPED) << " "
            << cm->skippedCount() << " ("
            << cm->skippedEmptyCount() << "/"
            << cm->skippedInvalidCount() << ")";
        DrawTextCenteredInBox(surface, Fonts::getFont(Fonts::FONTSMALL),
                              oss.str().c_str(),
                              surface->w / 2, panel_y + panel_h - 46, muted_color);
    }

    DrawTextCenteredInBox(surface, Fonts::getFont(Fonts::FONTSMALL),
                          TText(OK_CHEAT_HINT),
                          surface->w / 2, panel_y + panel_h - 22, muted_color);
}
void CloseOverlayToGame(GameMenu* gameMenu, int& mode, int& selected, bool& confirm_overwrite)
{
    previews.clear();
    mode = MODE_MAIN;
    selected = 0;
    confirm_overwrite = false;
    gameMenu->clearOverlay();
    gameMenu->setEmuStatus(EMU_STARTED);
}

void DrawDiscSelectorPanel(SDL_Surface* surface, int disc_sel, unsigned total_discs,
                           unsigned cur_disc, SDL_Color text_color,
                           SDL_Color muted_color, SDL_Color green_color)
{
    DrawTopPill(surface, TText(OK_DISC_TITLE), text_color);

    const int panel_w = 640;
    const int panel_h = 390;
    const int panel_x = (surface->w - panel_w) / 2;
    const int panel_y = 148;
    DrawRoundedCard(surface, panel_x, panel_y, panel_w, panel_h, 20, 0xF7, 0xF6, 0xF2, true);

    const int visible = 4;
    int start = 0;
    if (disc_sel >= visible)
        start = disc_sel - visible + 1;

    for (int row = 0; row < visible && (unsigned)(start + row) < total_discs; ++row)
    {
        unsigned idx = (unsigned)(start + row);
        int rx = panel_x + 28;
        int ry = panel_y + 28 + row * 74;
        int rw = panel_w - 56;
        int rh = 58;
        bool sel = ((int)idx == disc_sel);

        DrawRoundedCard(surface, rx, ry, rw, rh, 12,
                        sel ? 0xFF : 0xEF, sel ? 0xFF : 0xEC, sel ? 0xFF : 0xE6, sel);
        if (sel)
            DrawFocusOutline(surface, rx, ry, rw, rh, 12);
        else
            DrawBorderOutline(surface, rx, ry, rw, rh, 12, 0xD6, 0xD2, 0xC8);

        char row_label[64];
        _snprintf(row_label, sizeof(row_label) - 1, TText(OK_DISC_ITEM), idx + 1);
        row_label[sizeof(row_label) - 1] = '\0';
        DrawTextLeftVCenter(surface, Fonts::getFont(Fonts::FONTBIG),
                            row_label, rx + 22, ry + rh / 2, text_color);

        if (idx == cur_disc)
        {
            DrawTextRightVCenter(surface, Fonts::getFont(Fonts::FONTSMALL),
                                 TText(OK_DISC_CURRENT), rx + rw - 22, ry + rh / 2,
                                 green_color);
        }
    }

    DrawTextCenteredInBox(surface, Fonts::getFont(Fonts::FONTSMALL),
                          TText(OK_DISC_HINT),
                          surface->w / 2, panel_y + panel_h - 24, muted_color);
}
} /* namespace */

bool liangjhQuickOverlayUpdate(GameMenu* gameMenu)
{
    if (gameMenu == NULL || gameMenu->getEmuStatus() != EMU_MENU_OVERLAY)
        return false;

    SDL_Surface* surface = gameMenu->overlay;
    if (surface == NULL)
        return true;

    static int selected = 0;
    static int mode = MODE_MAIN;
    static int slot_selected = 0;
    static int opt_selected = 0;
    static int cheat_selected = 0;
    static int disc_selected = 0;
    static bool confirm_overwrite = false;

    if (g_liangjhSlotTest)
    {
        mode = MODE_SAVE_SLOTS;
        g_liangjhSlotTest = false;
    }

    gameMenu->joystick->pollKeys(gameMenu->getEmuStatus());
    if (gameMenu->joystick->evento.quit)
    {
        previews.clear();
        gameMenu->running = false;
        return true;
    }

    t_joy_state& inputs = gameMenu->joystick->inputs;

    bool key_esc = ConsumeKey(inputs, RETROK_ESCAPE);
    bool key_b = ConsumeKey(inputs, RETROK_z);
    bool key_a = ConsumeKey(inputs, RETROK_RETURN) || ConsumeKey(inputs, RETROK_x);
    bool key_left = ConsumeKey(inputs, RETROK_LEFT) || ConsumeKey(inputs, RETROK_a);
    bool key_right = ConsumeKey(inputs, RETROK_RIGHT) || ConsumeKey(inputs, RETROK_d);
    bool key_up = ConsumeKey(inputs, RETROK_UP) || ConsumeKey(inputs, RETROK_w);
    bool key_down = ConsumeKey(inputs, RETROK_DOWN) || ConsumeKey(inputs, RETROK_s);

    bool act_back = key_esc || key_b ||
                    inputs.getAnyReleased(0, JOY_BUTTON_B) ||
                    inputs.getAnyReleased(0, JOY_BUTTON_SELECT);
    bool act_accept = key_a || inputs.getAnyReleased(0, JOY_BUTTON_A);
    bool act_left = key_left || inputs.getAnyReleased(0, JOY_BUTTON_LEFT);
    bool act_right = key_right || inputs.getAnyReleased(0, JOY_BUTTON_RIGHT);
    bool act_up = key_up || inputs.getAnyReleased(0, JOY_BUTTON_UP);
    bool act_down = key_down || inputs.getAnyReleased(0, JOY_BUTTON_DOWN);

    /* 提前加载 i18n，确保动态按钮文本（如“换盘 (1/2)”）在首帧即本地化。 */
    LoadOverlayLocale(liangjhLanguageCode());

    /* 动态构建主栏按钮列表：街机核心插入【投币 (+1)】，多碟核心插入【换盘 (X/N)】。 */
    std::vector<int> main_actions;
    std::vector<std::string> main_labels;
    main_actions.push_back(ACT_RESUME);
    main_labels.push_back(TText(OK_RESUME));
    if (liangjhIsArcadeCore())
    {
        main_actions.push_back(ACT_COIN);
        main_labels.push_back(TText(OK_COIN));
    }
    const bool has_multi_disc = liangjhHasMultiDisc();
    const unsigned disc_total = has_multi_disc ? liangjhGetDiscCount() : 0;
    const unsigned disc_cur = has_multi_disc ? liangjhGetCurrentDisc() : 0;
    if (has_multi_disc)
    {
        char disc_btn[64];
        _snprintf(disc_btn, sizeof(disc_btn) - 1, "%s (%u/%u)",
                  TText(OK_DISC), disc_cur + 1, disc_total);
        disc_btn[sizeof(disc_btn) - 1] = '\0';
        main_actions.push_back(ACT_DISC);
        main_labels.push_back(disc_btn);
    }
    main_actions.push_back(ACT_SAVE);
    main_labels.push_back(TText(OK_SAVE));
    main_actions.push_back(ACT_LOAD);
    main_labels.push_back(TText(OK_LOAD));
    main_actions.push_back(ACT_OPTIONS);
    main_labels.push_back(TText(OK_VIDEO));
    main_actions.push_back(ACT_CHANGE);
    main_labels.push_back(TText(OK_CHANGE));

    const int button_count = (int)main_actions.size();
    if (selected < 0 || selected >= button_count)
        selected = 0;

    if (act_back)
    {
        if (confirm_overwrite)
        {
            confirm_overwrite = false;
            return true;
        }
        if (mode == MODE_CHEATS)
        {
            mode = MODE_OPTIONS;
            return true;
        }
        if (mode != MODE_MAIN)
        {
            previews.clear();
            mode = MODE_MAIN;
            return true;
        }
        CloseOverlayToGame(gameMenu, mode, selected, confirm_overwrite);
        return true;
    }

    if (mode == MODE_SAVE_SLOTS || mode == MODE_LOAD_SLOTS)
    {
        if (confirm_overwrite)
        {
            if (act_accept)
            {
                gameMenu->statesSram.saveContext.g_currentSlot = slot_selected;
                gameMenu->statesSram.saveContext.action_postponed.cycles = 1;
                gameMenu->statesSram.saveContext.action_postponed.action = SAVE_STATE;
                CloseOverlayToGame(gameMenu, mode, selected, confirm_overwrite);
                return true;
            }
        }
        else
        {
            if (act_left)
                slot_selected = (slot_selected + 2) % 3;
            if (act_right)
                slot_selected = (slot_selected + 1) % 3;

            if (act_accept)
            {
                if (mode == MODE_SAVE_SLOTS)
                {
                    if (SlotStateExists(slot_selected))
                    {
                        confirm_overwrite = true;
                    }
                    else
                    {
                        gameMenu->statesSram.saveContext.g_currentSlot = slot_selected;
                        gameMenu->statesSram.saveContext.action_postponed.cycles = 1;
                        gameMenu->statesSram.saveContext.action_postponed.action = SAVE_STATE;
                        CloseOverlayToGame(gameMenu, mode, selected, confirm_overwrite);
                        return true;
                    }
                }
                else if (SlotStateExists(slot_selected))
                {
                    gameMenu->statesSram.saveContext.g_currentSlot = slot_selected;
                    std::string loadErr = gameMenu->statesSram.loadState();
                    CloseOverlayToGame(gameMenu, mode, selected, confirm_overwrite);
                    if (!loadErr.empty())
                        gameMenu->showSystemMessage(loadErr, 3000);
                    return true;
                }
            }
        }
    }
    else if (mode == MODE_OPTIONS)
    {
        if (act_up && opt_selected > 0)
            opt_selected -= 1;
        if (act_down && opt_selected < 3)
            opt_selected += 1;

        if (act_accept || (opt_selected == 0 && (act_left || act_right)))
        {
            if (opt_selected == 0)
            {
                ConfigEmu* cfgEmu = gameMenu->getCfgLoader()->getCfgEmu();
                if (cfgEmu != NULL) cfgEmu->aspectRatio = 0;
                int cur_mode = (gameMenu->current_ratio != NULL)
                    ? liangjhSalviaRatioToAspectMode(*gameMenu->current_ratio)
                    : ASPECT_MODE_4_3;
                int step = act_left ? -1 : 1;
                int next_mode = StepAspectRatioMode(cur_mode, step);
                int nextRatio = liangjhAspectModeToSalviaRatio(next_mode);
                if (gameMenu->current_ratio != NULL)
                    *gameMenu->current_ratio = nextRatio;
                #ifdef SALVIA_GPU_VIDEO
                SDL_XBOX_SetDisplaySize(aspectRatioValues[nextRatio]);
                gameMenu->getCfgLoader()->current_video_settings.ratio = aspectRatioValues[nextRatio];
                #endif
            }
            else if (opt_selected == 1)
            {
                #ifdef SALVIA_GPU_VIDEO
                ConfigEmu* cfgEmu = gameMenu->getCfgLoader()->getCfgEmu();
                if (cfgEmu != NULL) cfgEmu->shaderMode = 0;
                ShaderRegistry* shaders = ShaderRegistry::instance();
                bool is_scan = (gameMenu->current_shader != NULL &&
                                shaders->idAt(*gameMenu->current_shader) == "04-scanlines");
                int target = is_scan
                    ? shaders->indexOf(ShaderRegistry::defaultId())
                    : shaders->indexOf("04-scanlines");
                if (target < 0) target = 0;
                if (gameMenu->current_shader != NULL)
                    *gameMenu->current_shader = target;
                XBOX_SelectEffect(target);
                gameMenu->getCfgLoader()->current_video_settings.filter = target;
                #endif
            }
            else if (opt_selected == 2)
            {
                if (!CheatManager::instance()->empty())
                {
                    cheat_selected = 0;
                    mode = MODE_CHEATS;
                }
            }
            else if (opt_selected == 3)
            {
                mode = MODE_MAIN;
            }
        }
    }
    else if (mode == MODE_CHEATS)
    {
        std::vector<Cheat>& cheats = CheatManager::instance()->list();
        if (cheats.empty())
        {
            mode = MODE_OPTIONS;
        }
        else
        {
            if (act_up && cheat_selected > 0)
                cheat_selected -= 1;
            if (act_down && cheat_selected + 1 < (int)cheats.size())
                cheat_selected += 1;
            if (act_accept)
            {
                cheats[cheat_selected].enabled = !cheats[cheat_selected].enabled;
                CheatManager::instance()->applyToCore();
            }
        }
    }
    else if (mode == MODE_DISC_SELECT)
    {
        if (!has_multi_disc || disc_total <= 1)
        {
            mode = MODE_MAIN;
        }
        else
        {
            if (disc_selected < 0 || (unsigned)disc_selected >= disc_total)
                disc_selected = (int)disc_cur;
            if (act_up)
                disc_selected = (disc_selected + (int)disc_total - 1) % (int)disc_total;
            if (act_down)
                disc_selected = (disc_selected + 1) % (int)disc_total;
            if (act_accept)
            {
                liangjhSwapToDisc((unsigned)disc_selected);
                CloseOverlayToGame(gameMenu, mode, selected, confirm_overwrite);
                return true;
            }
        }
    }
    else
    {
        if (act_left)
            selected = (selected + button_count - 1) % button_count;
        if (act_right)
            selected = (selected + 1) % button_count;

        if (act_accept)
        {
            switch (main_actions[selected])
            {
                case ACT_RESUME:
                    CloseOverlayToGame(gameMenu, mode, selected, confirm_overwrite);
                    return true;
                case ACT_COIN:
                    liangjhTriggerCoinPulse(gameMenu, 12);
                    CloseOverlayToGame(gameMenu, mode, selected, confirm_overwrite);
                    return true;
                case ACT_DISC:
                    if (has_multi_disc)
                    {
                        disc_selected = (int)((disc_cur + 1) % disc_total);
                        mode = MODE_DISC_SELECT;
                    }
                    break;
                case ACT_SAVE:
                    mode = MODE_SAVE_SLOTS;
                    confirm_overwrite = false;
                    slot_selected = gameMenu->statesSram.saveContext.g_currentSlot;
                    break;
                case ACT_LOAD:
                    mode = MODE_LOAD_SLOTS;
                    confirm_overwrite = false;
                    slot_selected = gameMenu->statesSram.saveContext.g_currentSlot;
                    break;
                case ACT_OPTIONS:
                    mode = MODE_OPTIONS;
                    opt_selected = 0;
                    break;
                case ACT_CHANGE:
                    mode = MODE_MAIN;
                    liangjhReturnToFrontend();
                    return true;
            }
        }
    }

    /* 背景：有冻结游戏帧时叠一层微暗遮罩；否则用暖白底。 */
    if (gameMenu->bg_screenshot != NULL)
    {
        SDL_BlitSurface(gameMenu->bg_screenshot, NULL, surface, NULL);
        boxRGBA(surface, 0, 0, (Sint16)(surface->w - 1), (Sint16)(surface->h - 1),
                0, 0, 0, 96);
    }
    else
    {
        SDL_FillRect(surface, NULL, SDL_MapRGB(surface->format, 0xE6, 0xE3, 0xDC));
    }

    LoadOverlayLocale(liangjhLanguageCode());
    SDL_Color text_color = { 0x1A, 0x1A, 0x1A, 255 };
    SDL_Color muted_color = { 0x66, 0x66, 0x66, 255 };
    SDL_Color green_color = { 0x10, 0x7C, 0x10, 255 };

    if (mode == MODE_SAVE_SLOTS || mode == MODE_LOAD_SLOTS)
    {
        DrawSlotSelector(surface, slot_selected, confirm_overwrite,
                         text_color, muted_color, green_color);
        previews.loaded = true;
    }
    else if (mode == MODE_OPTIONS)
    {
        DrawOptionsPanel(surface, gameMenu, opt_selected,
                         text_color, muted_color, green_color);
    }
    else if (mode == MODE_CHEATS)
    {
        DrawCheatsPanel(surface, cheat_selected,
                        text_color, muted_color, green_color);
    }
    else if (mode == MODE_DISC_SELECT)
    {
        DrawDiscSelectorPanel(surface, disc_selected, disc_total, disc_cur,
                              text_color, muted_color, green_color);
    }
    else
    {
        DrawTopPill(surface, TText(OK_PAUSED), text_color);

        DrawRoundedCard(surface, kPanelX, kPanelY, kPanelW, kPanelH, 20,
                        0xF7, 0xF6, 0xF2, true);

        const int margin_x = 26;
        const int btn_gap = (button_count >= 6) ? 14 : 22;
        const int btn_w = (kPanelW - margin_x * 2 - (button_count - 1) * btn_gap) / button_count;
        const int total_w = button_count * btn_w + (button_count - 1) * btn_gap;
        const int start_x = kPanelX + (kPanelW - total_w) / 2;

        for (int i = 0; i < button_count; ++i)
        {
            int bx = start_x + i * (btn_w + btn_gap);
            bool sel = (i == selected);
            DrawRoundedCard(surface, bx, kButtonY, btn_w, kButtonH, 14,
                            sel ? 0xFF : 0xEF, sel ? 0xFF : 0xEC, sel ? 0xFF : 0xE6, sel);
            if (sel)
                DrawFocusOutline(surface, bx, kButtonY, btn_w, kButtonH, 14);
            else
                DrawBorderOutline(surface, bx, kButtonY, btn_w, kButtonH, 14, 0xD6, 0xD2, 0xC8);

            const char* btn_text = main_labels[i].c_str();
            TTF_Font* label_font = Fonts::getFont(Fonts::FONTBIG);
            if (label_font != NULL)
            {
                int tw = 0, th = 0;
                Fonts::getSize(label_font, std::string(btn_text), tw, th);
                if (tw > btn_w - 14 && Fonts::getFont(Fonts::FONTSMALL) != NULL)
                    label_font = Fonts::getFont(Fonts::FONTSMALL);
            }
            DrawTextCenteredInBox(surface, label_font,
                                  btn_text, bx + btn_w / 2, kButtonY + kButtonH / 2,
                                  text_color);
        }

        DrawTextCenteredInBox(surface, Fonts::getFont(Fonts::FONTSMALL),
                              TText(OK_SLOT_HINT),
                              surface->w / 2, kPanelY + kPanelH - 22, muted_color);
    }

    if (g_liangjhCaptureOverlay)
    {
        SDL_SaveBMP(surface, "quick_overlay.bmp");
        g_liangjhCaptureOverlay = false;
    }

    return true;
}

int liangjhAspectModeToSalviaRatio(int mode)
{
    int normalized = NormalizeAspectRatioMode(mode);
    for (int i = 0; i < ASPECT_MODE_COUNT; ++i)
    {
        if (kAspectRatioMap[i].mode == normalized)
            return kAspectRatioMap[i].salvia_ratio;
    }
    return RATIO_4_3;
}

int liangjhSalviaRatioToAspectMode(int salvia_ratio)
{
    for (int i = 0; i < ASPECT_MODE_COUNT; ++i)
    {
        if (kAspectRatioMap[i].salvia_ratio == salvia_ratio)
            return kAspectRatioMap[i].mode;
    }
    return ASPECT_MODE_4_3;
}
