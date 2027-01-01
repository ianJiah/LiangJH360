#include "quickoverlay.h"
#include "core_identity.h"

#include <menus/gamemenu.h>
#include <io/joystick.h>
#include <io/statesram.h>
#include <const/constant.h>
#include <const/menuconst.h>
#include <font/fonts.h>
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
bool g_liangjhGuideTest = false;
bool g_liangjhCheatTest = false;

namespace
{
enum OverlayMode
{
    MODE_MAIN = 0,
    MODE_SAVE_SLOTS = 1,
    MODE_LOAD_SLOTS = 2,
    MODE_OPTIONS = 3,
    MODE_CHEATS = 4,
    MODE_DISC_SELECT = 5,
    MODE_CONTROLLER_GUIDE = 6,
    MODE_PSX_OPTIONS = 7,
    MODE_CONTROLS = 8,
    MODE_ADVANCED, MODE_CORE, MODE_CHORDS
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
    OK_OPT_GUIDE,
    OK_OPT_BACK,
    OK_GUIDE_TITLE,
    OK_GUIDE_HINT,
    OK_GUIDE_ROW0,
    OK_GUIDE_ROW1,
    OK_GUIDE_ROW2,
    OK_GUIDE_ROW3,
    OK_GUIDE_ROW4,
    OK_GUIDE_ROW5,
    OK_CHEAT_TITLE,
    OK_CHEAT_HINT,
    OK_CHEAT_SKIPPED,
    OK_CHEAT_EMPTY_TITLE,
    OK_CHEAT_EMPTY_PATH,
    OK_CHEAT_EMPTY_TIP,
    OK_CHEAT_EMPTY_HINT,
    OK_CHEAT_RELOAD,
    OK_CHEAT_SUMMARY,
    OK_COIN,
    OK_DISC,
    OK_DISC_TITLE,
    OK_DISC_ITEM,
    OK_DISC_CURRENT,
    OK_DISC_HINT,
    OK_OPT_FILTER,
    OK_OPT_PSX,
    OK_OPT_CONTROLS,
    OK_PSX_TITLE,
    OK_PSX_RENDERER,
    OK_PSX_HARDWARE,
    OK_PSX_SOFTWARE,
    OK_PSX_NA,
    OK_PSX_RESTART,
    OK_PSX_FAILED,
    OK_PSX_RES,
    OK_PSX_PGXP,
    OK_PSX_PGXP_OFF,
    OK_PSX_PGXP_LITE,
    OK_PSX_PGXP_FULL,
    OK_PSX_TEX,
    OK_PSX_TEX_NEAREST,
    OK_PSX_TEX_BILINEAR,
    OK_PSX_TEX_JINC2,
    OK_PSX_TEX_XBR,
    OK_PSX_TRUECOLOR,
    OK_PSX_AUTO,
    OK_PSX_WIDESCREEN,
    OK_PSX_SAVE_GAME,
    OK_PSX_SAVE_CORE,
    OK_PSX_SAVED_GAME,
    OK_PSX_SAVED_CORE,
    OK_PSX_HINT,
    OK_CTRL_TITLE,
    OK_CTRL_WAITING,
    OK_CTRL_SAVE_GAME,
    OK_CTRL_SAVE_CORE,
    OK_CTRL_RESET,
    OK_CTRL_SAVED_GAME,
    OK_CTRL_SAVED_CORE,
    OK_CTRL_RESET_DONE,
    OK_CTRL_TURBO_ON,
    OK_CTRL_TURBO_OFF,
    OK_CTRL_UNBOUND,
    OK_CTRL_HINT,
    OK_OPT_SAVE_APPLY,
    OK_OPT_UNSAVED,
    OK_OPT_SYNCED,
    OK_OPT_APPLIED_ASPECT,
    OK_OPT_APPLIED_FILTER,
    OK_OPT_SAVED,
    OK_OPT_SAVE_RO,
    OK_OPT_OSD_ACTIVE,
    OK_OPT_HINT,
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
    "overlay.opt.guide",
    "overlay.opt.back",
    "guide.title",
    "guide.hint",
    "guide.row0.desc",
    "guide.row1.desc",
    "guide.row2.desc",
    "guide.row3.desc",
    "guide.row4.desc",
    "guide.row5.desc",
    "overlay.cheat.title",
    "overlay.cheat.hint",
    "overlay.cheat.skipped",
    "overlay.cheat.empty.title",
    "overlay.cheat.empty.path",
    "overlay.cheat.empty.tip",
    "overlay.cheat.empty.hint",
    "overlay.cheat.reload",
    "overlay.cheat.summary",
    "overlay.coin",
    "overlay.disc",
    "overlay.disc.title",
    "overlay.disc.item",
    "overlay.disc.current",
    "overlay.disc.hint",
    "overlay.opt.filter",
    "overlay.opt.psx",
    "overlay.opt.controls",
    "overlay.psx.title",
    "overlay.psx.renderer",
    "overlay.psx.hardware",
    "overlay.psx.software",
    "overlay.psx.na",
    "overlay.psx.restart",
    "overlay.psx.failed",
    "overlay.psx.res",
    "overlay.psx.pgxp",
    "overlay.psx.pgxp.off",
    "overlay.psx.pgxp.lite",
    "overlay.psx.pgxp.full",
    "overlay.psx.tex",
    "overlay.psx.tex.nearest",
    "overlay.psx.tex.bilinear",
    "overlay.psx.tex.jinc2",
    "overlay.psx.tex.xbr",
    "overlay.psx.truecolor",
    "overlay.psx.auto",
    "overlay.psx.widescreen",
    "overlay.psx.save_game",
    "overlay.psx.save_core",
    "overlay.psx.saved_game",
    "overlay.psx.saved_core",
    "overlay.psx.hint",
    "overlay.ctrl.title",
    "overlay.ctrl.waiting",
    "overlay.ctrl.save_game",
    "overlay.ctrl.save_core",
    "overlay.ctrl.reset",
    "overlay.ctrl.saved_game",
    "overlay.ctrl.saved_core",
    "overlay.ctrl.reset_done",
    "overlay.ctrl.turbo_on",
    "overlay.ctrl.turbo_off",
    "overlay.ctrl.unbound",
    "overlay.ctrl.hint",
    "overlay.opt.save_apply",
    "overlay.opt.unsaved",
    "overlay.opt.synced",
    "overlay.opt.applied_aspect",
    "overlay.opt.applied_filter",
    "overlay.opt.saved",
    "overlay.opt.save_ro",
    "overlay.opt.osd_active",
    "overlay.opt.hint"
};

const char* kFallbackEn[OK_COUNT] = {
    "Resume",
    "Save State",
    "Load State",
    "Video Settings",
    "Change Game",
    "GAME PAUSED",
    "SELECT SAVE SLOT",
    "EMPTY SLOT",
    "SLOT",
    "A Select    B Back",
    "Overwrite this slot?  A Confirm    B Cancel",
    "VIDEO SETTINGS",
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
    "Controller Guide",
    "Back to Menu",
    "Controller & Shortcut Guide",
    "B / A Back",
    "Open / close in-game overlay menu",
    "Switch system / page cheat list",
    "Refresh library & external favorites",
    "Favorite / preview & load 10 save slots",
    "Arcade quick coin (press right stick)",
    "Exit game back to poster wall",
    "CHEATS",
    "A Toggle    LB/RB Page    X Off All    Y Reload    B Back",
    "Skipped (no code/invalid):",
    "No usable cheats found",
    "Drop file at:",
    "Also works beside the ROM, or import via Organizer tool.",
    "A/Y Reload    B Back",
    "Reload Cheats",
    "ON %u / %u",
    "+1 Coin",
    "Disc",
    "SELECT DISC",
    "Disc %u",
    "Active",
    "A Swap Disc    B Back",
    "Video Filter",
    "PS1 Settings",
    "Button Remap",
    "PS1 SETTINGS",
    "Renderer",
    "Hardware",
    "Software",
    "Unavailable",
    "Save and reopen the game to apply changes.",
    "Save failed. Check folder write access.",
    "Internal Resolution",
    "PGXP Geometry",
    "Off",
    "Lite (Recommended)",
    "Full",
    "Texture Filter",
    "Nearest",
    "Bilinear",
    "JINC2",
    "xBR",
    "24-bit True Color",
    "Auto",
    "16:9 Widescreen FOV",
    "Save for This Game",
    "Save as PS1 Default",
    "Saved for this game. Reopen the game to apply.",
    "PS1 defaults saved. Game overrides take priority.",
    "Left/Right Change    A Confirm / Save    B Back",
    "BUTTON REMAP",
    "Press new button on gamepad... (Back to cancel)",
    "Save for This Game",
    "Save for This Core",
    "Reset to Default",
    "Saved per-game button map",
    "Saved per-core button map",
    "Buttons reset to default",
    "Turbo:ON",
    "Turbo:OFF",
    "Unbound",
    "A Bind    X Turbo    Y Save Game    LB/RB Page    B Back",
    "Save & Apply",
    "Unsaved",
    "Synced",
    "Aspect set to %s (press Y or Save & Apply)",
    "Filter set to %s (press Y or Save & Apply)",
    "Saved & active: %s - %s",
    "Active now (read-only folder): %s - %s",
    "Display applied: %s - %s",
    "Left/Right Change    A Select    Y Save    B Back"
};

std::string g_overlay_texts[OK_COUNT];
std::string g_overlay_loaded_lang;
bool g_overlay_dirty = true;

struct OverlayDirRepeat
{
    bool   held;
    Uint32 next_repeat_ms;
    OverlayDirRepeat() : held(false), next_repeat_ms(0) {}
    void reset() { held = false; next_repeat_ms = 0; }
    bool update(bool is_held, bool was_pressed, Uint32 now_ms)
    {
        if (was_pressed)
        {
            held = is_held;
            next_repeat_ms = now_ms + 350;
            return true;
        }
        if (!is_held)
        {
            held = false;
            return false;
        }
        if (!held)
        {
            held = true;
            next_repeat_ms = now_ms + 350;
            return true;
        }
        if ((Sint32)(now_ms - next_repeat_ms) >= 0)
        {
            next_repeat_ms = now_ms + 120;
            return true;
        }
        return false;
    }
};

OverlayDirRepeat g_dir_repeat[4]; /* 0=left, 1=right, 2=up, 3=down */

void ResetDirRepeaters()
{
    for (int i = 0; i < 4; ++i)
        g_dir_repeat[i].reset();
}

struct CachedTextEntry
{
    TTF_Font*    font;
    Uint32       color_key;
    std::string  text;
    SDL_Surface* surface;
};

struct OverlayTextCache
{
    std::vector<CachedTextEntry> entries;

    void clear()
    {
        for (std::size_t i = 0; i < entries.size(); ++i)
        {
            if (entries[i].surface != NULL)
                SDL_FreeSurface(entries[i].surface);
        }
        entries.clear();
    }

    SDL_Surface* get(TTF_Font* font, const char* text, SDL_Color color)
    {
        if (font == NULL || text == NULL || text[0] == '\0')
            return NULL;

        Uint32 color_key = ((Uint32)color.r << 16) | ((Uint32)color.g << 8) | (Uint32)color.b;
        for (std::size_t i = 0; i < entries.size(); ++i)
        {
            if (entries[i].font == font &&
                entries[i].color_key == color_key &&
                entries[i].text == text)
            {
                return entries[i].surface;
            }
        }

        if (entries.size() >= 96)
            clear();

        SDL_Surface* rendered = CfgLoader::configMain[cfg::smoothFonts].valueBool
            ? Fonts::renderUtf8Blended(font, text, color)
            : Fonts::renderUtf8Solid(font, text, color);
        if (rendered == NULL)
            return NULL;

        CachedTextEntry entry;
        entry.font = font;
        entry.color_key = color_key;
        entry.text = text;
        entry.surface = rendered;
        entries.push_back(entry);
        return rendered;
    }
};

OverlayTextCache g_text_cache;

struct OverlayRenderState
{
    bool         valid;
    SDL_Surface* surface;
    void*        surface_pixels;
    int          surface_w;
    int          surface_h;
    SDL_Surface* bg_screenshot;
    int          mode;
    int          selected;
    int          slot_selected;
    int          opt_selected;
    int          cheat_selected;
    int          disc_selected;
    int          psx_selected;
    int          ctrl_selected;
    bool         ctrl_waiting;
    bool         confirm_overwrite;
    int          button_count;
    int          ratio;
    int          shader;
    unsigned     disc_cur;
    unsigned     disc_total;
    std::size_t  cheat_count;
    std::size_t  cheat_skipped;
    Uint32       cheat_enabled_hash;
    Uint32       sub_state_hash;
    std::string  status_msg;
    std::string  lang;

    OverlayRenderState()
        : valid(false), surface(NULL), surface_pixels(NULL), surface_w(0), surface_h(0),
          bg_screenshot(NULL), mode(0), selected(0), slot_selected(0), opt_selected(0),
          cheat_selected(0), disc_selected(0), psx_selected(0), ctrl_selected(0),
          ctrl_waiting(false), confirm_overwrite(false), button_count(0),
          ratio(0), shader(0), disc_cur(0), disc_total(0), cheat_count(0), cheat_skipped(0),
          cheat_enabled_hash(0), sub_state_hash(0)
    {
    }

    bool equals(const OverlayRenderState& o) const
    {
        return valid && o.valid &&
               surface == o.surface &&
               surface_pixels == o.surface_pixels &&
               surface_w == o.surface_w &&
               surface_h == o.surface_h &&
               bg_screenshot == o.bg_screenshot &&
               mode == o.mode &&
               selected == o.selected &&
               slot_selected == o.slot_selected &&
               opt_selected == o.opt_selected &&
               cheat_selected == o.cheat_selected &&
               disc_selected == o.disc_selected &&
               psx_selected == o.psx_selected &&
               ctrl_selected == o.ctrl_selected &&
               ctrl_waiting == o.ctrl_waiting &&
               confirm_overwrite == o.confirm_overwrite &&
               button_count == o.button_count &&
               ratio == o.ratio &&
               shader == o.shader &&
               disc_cur == o.disc_cur &&
               disc_total == o.disc_total &&
               cheat_count == o.cheat_count &&
               cheat_skipped == o.cheat_skipped &&
               cheat_enabled_hash == o.cheat_enabled_hash &&
               sub_state_hash == o.sub_state_hash &&
               status_msg == o.status_msg &&
               lang == o.lang;
    }
};

OverlayRenderState g_last_render_state;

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
    g_text_cache.clear();
    g_overlay_dirty = true;
}

const char* TText(int index)
{
    if (index < 0 || index >= OK_COUNT)
        return "";
    return g_overlay_texts[index].c_str();
}

static const int kMaxCornerRadius = 63;

void ComputeCornerDx(int rad, int* out_dx)
{
    int dx = rad;
    for (int dy = 0; dy <= rad; ++dy)
    {
        while (dx > 0 && dx * dx + dy * dy > rad * rad)
            --dx;
        out_dx[dy] = dx;
    }
}

void FillSpanOpaque(SDL_Surface* surface, int x0, int x1, int y0, int y1, Uint32 mapped)
{
    if (x0 > x1 || y0 > y1)
        return;
    SDL_Rect rc;
    rc.x = (Sint16)x0;
    rc.y = (Sint16)y0;
    rc.w = (Uint16)(x1 - x0 + 1);
    rc.h = (Uint16)(y1 - y0 + 1);
    SDL_FillRect(surface, &rc, mapped);
}

void BlendSpan32(SDL_Surface* surface, int x0, int x1, int y,
                 Uint8 r, Uint8 g, Uint8 b, Uint8 a, bool already_locked)
{
    const int clip_x0 = (int)surface->clip_rect.x;
    const int clip_y0 = (int)surface->clip_rect.y;
    const int clip_x1 = clip_x0 + (int)surface->clip_rect.w - 1;
    const int clip_y1 = clip_y0 + (int)surface->clip_rect.h - 1;
    if (y < clip_y0 || y > clip_y1)
        return;
    if (x0 < clip_x0) x0 = clip_x0;
    if (x1 > clip_x1) x1 = clip_x1;
    if (x0 > x1)
        return;

    (void)already_locked;
    const SDL_PixelFormat* fmt = surface->format;
    const Uint32 rmask = fmt->Rmask, gmask = fmt->Gmask, bmask = fmt->Bmask, amask = fmt->Amask;
    const Uint32 rshift = fmt->Rshift, gshift = fmt->Gshift, bshift = fmt->Bshift;
    const Uint32 inv_a = (Uint32)(255 - a);
    Uint32* row = (Uint32*)((Uint8*)surface->pixels + y * surface->pitch);
    if (r == 0 && g == 0 && b == 0)
    {
        for (int x = x0; x <= x1; ++x)
        {
            Uint32 dc = row[x];
            Uint32 rr = (((dc & rmask) >> rshift) * inv_a) >> 8;
            Uint32 rg = (((dc & gmask) >> gshift) * inv_a) >> 8;
            Uint32 rb = (((dc & bmask) >> bshift) * inv_a) >> 8;
            row[x] = (rr << rshift) | (rg << gshift) | (rb << bshift) | amask;
        }
    }
    else
    {
        const Uint32 sr = (Uint32)r * a;
        const Uint32 sg = (Uint32)g * a;
        const Uint32 sb = (Uint32)b * a;
        for (int x = x0; x <= x1; ++x)
        {
            Uint32 dc = row[x];
            Uint32 rr = ((((dc & rmask) >> rshift) * inv_a) + sr) >> 8;
            Uint32 rg = ((((dc & gmask) >> gshift) * inv_a) + sg) >> 8;
            Uint32 rb = ((((dc & bmask) >> bshift) * inv_a) + sb) >> 8;
            row[x] = (rr << rshift) | (rg << gshift) | (rb << bshift) | amask;
        }
    }
}

int ClampRadius(int rad, int w, int h)
{
    if (rad < 0) rad = 0;
    if (rad * 2 > w - 1) rad = (w - 1) / 2;
    if (rad * 2 > h - 1) rad = (h - 1) / 2;
    if (rad > kMaxCornerRadius) rad = kMaxCornerRadius;
    return rad;
}

int RoundedRowInset(int row_rel, int h, int rad, const int* dx_table)
{
    if (rad <= 0)
        return 0;
    if (row_rel < rad)
        return rad - dx_table[rad - row_rel];
    int bottom_rel = (h - 1) - row_rel;
    if (bottom_rel < rad)
        return rad - dx_table[rad - bottom_rel];
    return 0;
}

void FillRoundedBox(SDL_Surface* surface, int x, int y, int w, int h, int rad,
                    Uint8 r, Uint8 g, Uint8 b, Uint8 a)
{
    if (surface == NULL || w <= 0 || h <= 0 || a == 0)
        return;

    rad = ClampRadius(rad, w, h);
    int dx_table[kMaxCornerRadius + 1];
    ComputeCornerDx(rad, dx_table);

    if (a == 255)
    {
        Uint32 mapped = SDL_MapRGBA(surface->format, r, g, b, 255);
        for (int row = 0; row < rad; ++row)
        {
            int inset = rad - dx_table[rad - row];
            FillSpanOpaque(surface, x + inset, x + w - 1 - inset, y + row, y + row, mapped);
            int by = y + h - 1 - row;
            FillSpanOpaque(surface, x + inset, x + w - 1 - inset, by, by, mapped);
        }
        int mid_y0 = y + rad;
        int mid_y1 = y + h - 1 - rad;
        if (mid_y0 <= mid_y1)
            FillSpanOpaque(surface, x, x + w - 1, mid_y0, mid_y1, mapped);
        return;
    }

    if (surface->format == NULL || surface->format->BytesPerPixel != 4)
        return;
    bool need_lock = SDL_MUSTLOCK(surface) != 0;
    if (need_lock && SDL_LockSurface(surface) != 0)
        return;
    for (int row = 0; row < h; ++row)
    {
        int inset = RoundedRowInset(row, h, rad, dx_table);
        BlendSpan32(surface, x + inset, x + w - 1 - inset, y + row, r, g, b, a, true);
    }
    if (need_lock)
        SDL_UnlockSurface(surface);
}

void DrawRoundedRing(SDL_Surface* surface, int x, int y, int w, int h, int rad,
                     int thickness, Uint8 r, Uint8 g, Uint8 b, Uint8 a)
{
    if (surface == NULL || w <= 0 || h <= 0 || thickness <= 0 || a == 0)
        return;
    if (thickness * 2 >= w || thickness * 2 >= h)
    {
        FillRoundedBox(surface, x, y, w, h, rad, r, g, b, a);
        return;
    }

    rad = ClampRadius(rad, w, h);
    int iw = w - thickness * 2;
    int ih = h - thickness * 2;
    int irad = ClampRadius(rad - thickness, iw, ih);

    int outer_dx[kMaxCornerRadius + 1];
    int inner_dx[kMaxCornerRadius + 1];
    ComputeCornerDx(rad, outer_dx);
    ComputeCornerDx(irad, inner_dx);

    const bool opaque = (a == 255);
    Uint32 mapped = opaque ? SDL_MapRGBA(surface->format, r, g, b, 255) : 0;
    bool need_lock = false;
    if (!opaque)
    {
        if (surface->format == NULL || surface->format->BytesPerPixel != 4)
            return;
        need_lock = SDL_MUSTLOCK(surface) != 0;
        if (need_lock && SDL_LockSurface(surface) != 0)
            return;
    }

    for (int row = 0; row < h; ++row)
    {
        int py = y + row;
        int o_inset = RoundedRowInset(row, h, rad, outer_dx);
        int ox0 = x + o_inset;
        int ox1 = x + w - 1 - o_inset;

        if (row < thickness || row >= h - thickness)
        {
            if (opaque)
                FillSpanOpaque(surface, ox0, ox1, py, py, mapped);
            else
                BlendSpan32(surface, ox0, ox1, py, r, g, b, a, true);
        }
        else
        {
            int i_inset = RoundedRowInset(row - thickness, ih, irad, inner_dx);
            int ix0 = x + thickness + i_inset;
            int ix1 = x + w - 1 - thickness - i_inset;
            if (ix0 > ox0)
            {
                if (opaque)
                    FillSpanOpaque(surface, ox0, ix0 - 1, py, py, mapped);
                else
                    BlendSpan32(surface, ox0, ix0 - 1, py, r, g, b, a, true);
            }
            if (ox1 > ix1)
            {
                if (opaque)
                    FillSpanOpaque(surface, ix1 + 1, ox1, py, py, mapped);
                else
                    BlendSpan32(surface, ix1 + 1, ox1, py, r, g, b, a, true);
            }
        }
    }

    if (need_lock)
        SDL_UnlockSurface(surface);
}

void DrawRoundedCard(SDL_Surface* surface, int x, int y, int w, int h, int rad,
                     Uint8 r, Uint8 g, Uint8 b, bool shadow)
{
    if (shadow)
    {
        FillRoundedBox(surface, x + 4, y + 6, w, h, rad, 0, 0, 0, 48);
    }
    FillRoundedBox(surface, x, y, w, h, rad, r, g, b, 255);
}

void DrawFocusOutline(SDL_Surface* surface, int x, int y, int w, int h, int rad)
{
    DrawRoundedRing(surface, x - 3, y - 3, w + 6, h + 6, rad + 2, 2, 0x22, 0xC5, 0x5E, 140);
    DrawRoundedRing(surface, x - 2, y - 2, w + 4, h + 4, rad + 2, 3, 0x10, 0x7C, 0x10, 255);
}

void DrawBorderOutline(SDL_Surface* surface, int x, int y, int w, int h, int rad,
                       Uint8 r, Uint8 g, Uint8 b)
{
    DrawRoundedRing(surface, x, y, w, h, rad, 1, r, g, b, 255);
}

void BlitCachedText(SDL_Surface* surface, SDL_Surface* text_surf, int x, int y)
{
    if (surface == NULL || text_surf == NULL)
        return;
    SDL_Rect dst;
    dst.x = (Sint16)x;
    dst.y = (Sint16)y;
    dst.w = (Uint16)text_surf->w;
    dst.h = (Uint16)text_surf->h;
    SDL_BlitSurface(text_surf, NULL, surface, &dst);
}

void DrawTextCenteredInBox(SDL_Surface* surface, TTF_Font* font, const char* text,
                           int cx, int cy, SDL_Color color)
{
    SDL_Surface* surf = g_text_cache.get(font, text, color);
    if (surf == NULL || surface == NULL)
        return;
    BlitCachedText(surface, surf, cx - surf->w / 2, cy - surf->h / 2);
}

std::string TruncateUtf8ToWidth(TTF_Font* font, const std::string& text, int max_px)
{
    if (font == NULL || max_px <= 0 || text.empty())
        return text;

    int full_w = 0, full_h = 0;
    Fonts::getSize(font, text, full_w, full_h);
    if (full_w <= max_px)
        return text;

    std::vector<std::size_t> bounds;
    bounds.push_back(0);
    std::size_t i = 0;
    while (i < text.size())
    {
        unsigned char c = (unsigned char)text[i];
        std::size_t char_len = 1;
        if ((c & 0x80) == 0)
            char_len = 1;
        else if ((c & 0xE0) == 0xC0)
            char_len = 2;
        else if ((c & 0xF0) == 0xE0)
            char_len = 3;
        else if ((c & 0xF8) == 0xF0)
            char_len = 4;
        if (i + char_len > text.size())
            break;
        i += char_len;
        bounds.push_back(i);
    }

    int lo = 0;
    int hi = (int)bounds.size() - 1;
    int best = 0;
    while (lo <= hi)
    {
        int mid = (lo + hi) / 2;
        std::string cand = text.substr(0, bounds[mid]) + "..";
        int w = 0, h = 0;
        Fonts::getSize(font, cand, w, h);
        if (w <= max_px)
        {
            best = mid;
            lo = mid + 1;
        }
        else
        {
            hi = mid - 1;
        }
    }
    return text.substr(0, bounds[best]) + "..";
}

void DrawTextLeftVCenter(SDL_Surface* surface, TTF_Font* font, const char* text,
                         int x, int cy, SDL_Color color)
{
    SDL_Surface* surf = g_text_cache.get(font, text, color);
    if (surf == NULL || surface == NULL)
        return;
    BlitCachedText(surface, surf, x, cy - surf->h / 2);
}

void DrawTextRightVCenter(SDL_Surface* surface, TTF_Font* font, const char* text,
                          int right_x, int cy, SDL_Color color)
{
    SDL_Surface* surf = g_text_cache.get(font, text, color);
    if (surf == NULL || surface == NULL)
        return;
    BlitCachedText(surface, surf, right_x - surf->w, cy - surf->h / 2);
}

bool AnyPlayerPressed(t_joy_state& inputs, unsigned int button)
{
    for (unsigned int p = 0; p < MAX_PLAYERS; ++p)
    {
        if (inputs.getAnyPressed(p, button))
            return true;
    }
    return false;
}

bool AnyPlayerHeld(t_joy_state& inputs, unsigned int button)
{
    for (unsigned int p = 0; p < MAX_PLAYERS; ++p)
    {
        if (inputs.getAnyHeld(p, button))
            return true;
    }
    return false;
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
    TTF_Font* font = Fonts::getFont(Fonts::FONTBIG);
    SDL_Surface* title_surf = g_text_cache.get(font, title, text_color);
    int tw = (title_surf != NULL) ? title_surf->w : 0;
    int pill_w = tw + 80;
    if (pill_w < 280) pill_w = 280;
    if (pill_w > 640) pill_w = 640;
    int pill_h = 54;
    int pill_x = (surface->w - pill_w) / 2;
    int pill_y = 34;

    DrawRoundedCard(surface, pill_x, pill_y, pill_w, pill_h, 27, 0xF7, 0xF6, 0xF2, true);
    DrawBorderOutline(surface, pill_x, pill_y, pill_w, pill_h, 27, 0xDD, 0xDA, 0xD2);
    if (title_surf != NULL)
        BlitCachedText(surface, title_surf,
                       pill_x + (pill_w - title_surf->w) / 2,
                       pill_y + (pill_h - title_surf->h) / 2);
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
    SDL_Surface* pixels[MAX_SAVESTATES];
    bool present[MAX_SAVESTATES];
    bool loaded;
    SlotPreviews() : loaded(false) { memset(pixels, 0, sizeof(pixels)); }
    void clear() {
        for (int i = 0; i < MAX_SAVESTATES; ++i) {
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
    const int first = selected / 3 * 3;
    for (int slot = first; slot < first + 3 && slot < MAX_SAVESTATES; ++slot)
    {
        int card_x = 125 + (slot - first) * 360;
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
            FillRoundedBox(surface,
                           thumb_rect.x, thumb_rect.y,
                           thumb_rect.w, thumb_rect.h,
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

enum OptionsRowAction
{
    OPT_ROW_ASPECT = 0,
    OPT_ROW_FILTER,
    OPT_ROW_PSX,
    OPT_ROW_ADVANCED,
    OPT_ROW_CONTROLS,
    OPT_ROW_CHEATS,
    OPT_ROW_GUIDE,
    OPT_ROW_SAVE_APPLY,
    OPT_ROW_BACK
};

static const int kRemapButtons[12] = {
    RETRO_DEVICE_ID_JOYPAD_A,
    RETRO_DEVICE_ID_JOYPAD_B,
    RETRO_DEVICE_ID_JOYPAD_X,
    RETRO_DEVICE_ID_JOYPAD_Y,
    RETRO_DEVICE_ID_JOYPAD_L,
    RETRO_DEVICE_ID_JOYPAD_R,
    RETRO_DEVICE_ID_JOYPAD_L2,
    RETRO_DEVICE_ID_JOYPAD_R2,
    RETRO_DEVICE_ID_JOYPAD_SELECT,
    RETRO_DEVICE_ID_JOYPAD_START,
    RETRO_DEVICE_ID_JOYPAD_L3,
    RETRO_DEVICE_ID_JOYPAD_R3
};

static const char* kRemapDefaultLabels[12] = {
    "A", "B", "X", "Y", "L", "R", "L2", "R2", "Select", "Start", "L3", "R3"
};

enum PsxRow {
    PSX_RENDERER, PSX_RES, PSX_PGXP, PSX_TEX, PSX_TRUECOLOR, PSX_WIDE,
    PSX_SAVE_GAME, PSX_SAVE_CORE, PSX_ROW_COUNT
};

static const char* const kPsxOptionKeys[PSX_SAVE_GAME] = {
    "pcsxr360_gpu_renderer",
    "pcsxr360_hw_resolution_scale",
    "pcsxr360_pgxp",
    "pcsxr360_hw_texture_filter",
    "pcsxr360_true_color",
    "pcsxr360_widescreen"
};

static std::string GetCoreOptRawValue(CfgLoader* cfg, const char* key)
{
    if (cfg == NULL || key == NULL) return "";
    std::map<std::string, std::unique_ptr<cfg::t_emu_props> >::iterator it =
        cfg->startupLibretroParams.find(key);
    if (it == cfg->startupLibretroParams.end() || it->second->values.empty())
        return "";
    int sel = it->second->selected;
    if (sel < 0 || sel >= (int)it->second->values.size()) sel = 0;
    return it->second->values[sel];
}

static bool StepCoreOpt(CfgLoader* cfg, const char* key, int delta)
{
    if (cfg == NULL || key == NULL) return false;
    std::map<std::string, std::unique_ptr<cfg::t_emu_props> >::iterator it =
        cfg->startupLibretroParams.find(key);
    if (it == cfg->startupLibretroParams.end() || it->second->values.empty())
        return false;
    int n = (int)it->second->values.size();
    int sel = it->second->selected;
    if (sel < 0 || sel >= n) sel = 0;
    sel = (sel + delta) % n;
    if (sel < 0) sel += n;
    it->second->selected = sel;
    it->second->cachedValue = it->second->values[sel];
    return true;
}

static bool PsxRowEnabled(const std::string& renderer, int row)
{
    if (row == PSX_RES || row == PSX_PGXP || row == PSX_TEX)
        return renderer == "SwanStation HW";
    if (row == PSX_TRUECOLOR)
        return renderer == "SwanStation HW" || renderer == "SwanStation";
    return true;
}

static std::string FormatPsxOptValue(CfgLoader* cfg, int row)
{
    if (row < 0 || row >= PSX_SAVE_GAME) return "";
    std::string raw = GetCoreOptRawValue(cfg, kPsxOptionKeys[row]);
    if (raw.empty()) return "-";
    if (row == PSX_RENDERER)
        return raw + " (" + TText(raw == "SwanStation HW" ? OK_PSX_HARDWARE : OK_PSX_SOFTWARE) + ")";
    if (row == PSX_RES)
    {
        return raw;
    }
    else if (row == PSX_PGXP)
    {
        if (raw == "disabled") return TText(OK_PSX_PGXP_OFF);
        if (raw == "lite")     return TText(OK_PSX_PGXP_LITE);
        if (raw == "enabled")  return TText(OK_PSX_PGXP_FULL);
    }
    else if (row == PSX_TEX)
    {
        if (raw == "Nearest")  return TText(OK_PSX_TEX_NEAREST);
        if (raw == "Bilinear") return TText(OK_PSX_TEX_BILINEAR);
        if (raw == "JINC2")    return TText(OK_PSX_TEX_JINC2);
        if (raw == "xBR")      return TText(OK_PSX_TEX_XBR);
    }
    else if (row == PSX_TRUECOLOR)
    {
        if (raw == "auto")     return TText(OK_PSX_AUTO);
        if (raw == "enabled")  return TText(OK_OPT_ON);
        if (raw == "disabled") return TText(OK_OPT_OFF);
    }
    else if (row == PSX_WIDE)
    {
        if (raw == "enabled")  return TText(OK_OPT_ON);
        if (raw == "disabled") return TText(OK_OPT_OFF);
    }
    return raw;
}

static std::string FormatPhysicalPadBinding(t_joy_mapper& mapper, int port, int retro_id)
{
    const int sdl_btn = mapper.getSdlBtn(port, retro_id);
    if (sdl_btn >= 0)
    {
        if (sdl_btn == sdlBtnOf(JOY_BUTTON_A))      return "A";
        if (sdl_btn == sdlBtnOf(JOY_BUTTON_B))      return "B";
        if (sdl_btn == sdlBtnOf(JOY_BUTTON_X))      return "X";
        if (sdl_btn == sdlBtnOf(JOY_BUTTON_Y))      return "Y";
        if (sdl_btn == sdlBtnOf(JOY_BUTTON_L))      return "LB";
        if (sdl_btn == sdlBtnOf(JOY_BUTTON_R))      return "RB";
        if (sdl_btn == sdlBtnOf(JOY_BUTTON_SELECT)) return "Back";
        if (sdl_btn == sdlBtnOf(JOY_BUTTON_START))  return "Start";
        if (sdl_btn == sdlBtnOf(JOY_BUTTON_L3))     return "L3";
        if (sdl_btn == sdlBtnOf(JOY_BUTTON_R3))     return "R3";
#ifdef _XBOX
        if (sdl_btn == 10) return "LT";
        if (sdl_btn == 11) return "RT";
#endif
        char buf[24];
        _snprintf(buf, sizeof(buf) - 1, "Btn %d", sdl_btn);
        buf[sizeof(buf) - 1] = '\0';
        return buf;
    }

    const int sdl_axis = mapper.getSdlAxis(port, retro_id);
    if (sdl_axis >= 0)
    {
#ifndef _XBOX
        if (sdl_axis == 4) return "RT";
        if (sdl_axis == 5) return "LT";
#endif
        char buf[24];
        _snprintf(buf, sizeof(buf) - 1, "Axis %d", sdl_axis);
        buf[sizeof(buf) - 1] = '\0';
        return buf;
    }

    return TText(OK_CTRL_UNBOUND);
}

static void BuildOptionsRows(std::vector<int>& actions)
{
    actions.clear();
    actions.push_back(OPT_ROW_ASPECT);
    actions.push_back(OPT_ROW_FILTER);
    if (liangjhIsPsxCore())
        actions.push_back(OPT_ROW_PSX);
    actions.push_back(OPT_ROW_ADVANCED);
    actions.push_back(OPT_ROW_CONTROLS);
    actions.push_back(OPT_ROW_CHEATS);
    actions.push_back(OPT_ROW_GUIDE);
    actions.push_back(OPT_ROW_SAVE_APPLY);
    actions.push_back(OPT_ROW_BACK);
}

static bool g_video_dirty = false;
static bool g_video_changed_this_pause = false;

static std::string CurrentRatioDisplay(GameMenu* gameMenu)
{
    int cur_ratio = (gameMenu != NULL && gameMenu->current_ratio != NULL)
        ? *gameMenu->current_ratio : RATIO_4_3;
    return TText(AspectTextIdForSalviaRatio(cur_ratio));
}

static std::string CurrentFilterDisplay(GameMenu* gameMenu)
{
    std::string filter_text = "-";
    #ifdef SALVIA_GPU_VIDEO
    if (gameMenu != NULL && gameMenu->current_shader != NULL)
    {
        ShaderRegistry* shaders = ShaderRegistry::instance();
        filter_text = shaders->displayName(*gameMenu->current_shader);
        if (filter_text.empty())
            filter_text = shaders->idAt(*gameMenu->current_shader);
    }
    #endif
    return filter_text;
}

static std::string FormatOptStatus1(OverlayKeyId fmt_id, const std::string& a)
{
    char buf[256];
    _snprintf(buf, sizeof(buf) - 1, TText(fmt_id), a.c_str());
    buf[sizeof(buf) - 1] = '\0';
    return buf;
}

static std::string FormatOptStatus2(OverlayKeyId fmt_id, const std::string& a, const std::string& b)
{
    char buf[256];
    _snprintf(buf, sizeof(buf) - 1, TText(fmt_id), a.c_str(), b.c_str());
    buf[sizeof(buf) - 1] = '\0';
    return buf;
}

static bool SaveVideoConfigFromOverlay(GameMenu* gameMenu)
{
    if (gameMenu == NULL) return false;
    int aspect_mode = (gameMenu->current_ratio != NULL)
        ? liangjhSalviaRatioToAspectMode(*gameMenu->current_ratio)
        : ASPECT_MODE_4_3;
    std::string shader_id;
    int scanlines = 0;
    #ifdef SALVIA_GPU_VIDEO
    if (gameMenu->current_shader != NULL)
    {
        shader_id = ShaderRegistry::instance()->idAt(*gameMenu->current_shader);
        scanlines = (shader_id == "04-scanlines") ? 1 : 0;
    }
    #endif

    std::string app_dir = Constant::getAppDir();
    std::string sep = Constant::getFileSep();
    if (!app_dir.empty() && app_dir[app_dir.size() - 1] != '\\' && app_dir[app_dir.size() - 1] != '/')
        app_dir += sep;
    std::string writable_dir = CoreIdentity::ResolveWritableDataDir(app_dir);

    std::vector<std::string> read_candidates;
    #ifdef _XBOX
    std::vector<std::string> data_dirs = CoreIdentity::GetCandidateDataDirs(app_dir);
    for (std::size_t i = 1; i < data_dirs.size(); ++i)
        read_candidates.push_back(data_dirs[i] + "\\liangjh360.cfg");
    #endif
    read_candidates.push_back(app_dir + "liangjh360.cfg");
    read_candidates.push_back(writable_dir + "\\liangjh360.cfg");

    std::vector<std::string> preserved_lines;
    bool has_lang = false;
    bool has_sound = false;
    for (std::size_t i = 0; i < read_candidates.size(); ++i)
    {
        FILE* in = fopen(read_candidates[i].c_str(), "rb");
        if (in == NULL) continue;
        char line[512];
        bool first_line = true;
        while (fgets(line, sizeof(line), in) != NULL)
        {
            std::string raw(line);
            if (first_line && raw.size() >= 3 &&
                (unsigned char)raw[0] == 0xEF && (unsigned char)raw[1] == 0xBB && (unsigned char)raw[2] == 0xBF)
                raw.erase(0, 3);
            first_line = false;
            while (!raw.empty() && (raw[raw.size() - 1] == '\r' || raw[raw.size() - 1] == '\n'))
                raw.erase(raw.size() - 1);
            std::size_t eq = raw.find('=');
            if (eq == std::string::npos) continue;
            std::string key = raw.substr(0, eq);
            while (!key.empty() && (key[key.size() - 1] == ' ' || key[key.size() - 1] == '\t'))
                key.erase(key.size() - 1);
            if (key == "aspect_ratio" || key == "scanlines_enabled" || key == "shader_id")
                continue;
            if (key == "ui_language") has_lang = true;
            if (key == "ui_sound_enabled") has_sound = true;
            preserved_lines.push_back(raw);
        }
        fclose(in);
        break;
    }

    std::string out_path = app_dir + "liangjh360.cfg";
    FILE* out = fopen(out_path.c_str(), "wb");
    if (out == NULL)
    {
        out_path = writable_dir + "\\liangjh360.cfg";
        out = fopen(out_path.c_str(), "wb");
        if (out == NULL) return false;
    }

    bool ok = true;
    if (!has_lang)
    {
        const char* lc = liangjhLanguageCode();
        std::string lang_val = (lc != NULL && strncmp(lc, "en", 2) == 0) ? "en_US" : "zh_CN";
        if (fprintf(out, "ui_language=%s\n", lang_val.c_str()) < 0) ok = false;
    }
    if (fprintf(out, "aspect_ratio=%d\n", aspect_mode) < 0) ok = false;
    if (fprintf(out, "scanlines_enabled=%d\n", scanlines) < 0) ok = false;
    if (!shader_id.empty())
    {
        if (fprintf(out, "shader_id=%s\n", shader_id.c_str()) < 0) ok = false;
    }
    if (!has_sound)
    {
        if (fprintf(out, "ui_sound_enabled=1\n") < 0) ok = false;
    }
    for (std::size_t i = 0; i < preserved_lines.size(); ++i)
    {
        if (fprintf(out, "%s\n", preserved_lines[i].c_str()) < 0) ok = false;
    }
    return fclose(out) == 0 && ok;
}

#include "advanced.inl"

void DrawOptionsPanel(SDL_Surface* surface, GameMenu* gameMenu, int opt_sel,
                      const std::string& status_msg, bool video_dirty,
                      SDL_Color text_color, SDL_Color muted_color, SDL_Color green_color)
{
    DrawTopPill(surface, TText(OK_OPT_TITLE), text_color);

    std::vector<int> rows;
    BuildOptionsRows(rows);
    const int row_count = (int)rows.size();
    const bool compact = (row_count >= 9);
    const bool dense = (row_count >= 7);
    const int row_h = compact ? 42 : (dense ? 46 : 54);
    const int row_step = compact ? 48 : (dense ? 52 : 64);

    const int status_extra = status_msg.empty() ? 0 : 26;
    const int panel_w = 780;
    const int panel_h = 20 + row_count * row_step + status_extra + 38;
    const int panel_x = (surface->w - panel_w) / 2;
    const int panel_y = (surface->h - panel_h) / 2 + 16;
    DrawRoundedCard(surface, panel_x, panel_y, panel_w, panel_h, 20, 0xF7, 0xF6, 0xF2, true);

    std::string ratio_text = CurrentRatioDisplay(gameMenu);
    std::string filter_text = CurrentFilterDisplay(gameMenu);

    CheatManager* cm = CheatManager::instance();
    std::vector<Cheat>& cheats = cm->list();
    std::string cheat_val_str;
    if (cheats.empty())
    {
        if (cm->skippedCount() > 0)
        {
            std::ostringstream oss;
            oss << TText(OK_OPT_CHEATS_SKIPPED) << " " << cm->skippedCount() << " >";
            cheat_val_str = oss.str();
        }
        else
        {
            cheat_val_str = std::string(TText(OK_OPT_CHEATS_NONE)) + " >";
        }
    }
    else
    {
        std::ostringstream oss;
        std::size_t enabled = cm->enabledCount();
        if (enabled > 0)
            oss << enabled << "/";
        oss << cheats.size();
        if (cm->skippedCount() > 0)
            oss << " (-" << cm->skippedCount() << ")";
        oss << " >";
        cheat_val_str = oss.str();
    }

    std::string psx_summary = ">";
    if (liangjhIsPsxCore() && gameMenu->getCfgLoader() != NULL)
    {
        CfgLoader* cfg = gameMenu->getCfgLoader();
        std::string renderer = GetCoreOptRawValue(cfg, kPsxOptionKeys[PSX_RENDERER]);
        if (renderer == "SwanStation HW")
            renderer += "  " + FormatPsxOptValue(cfg, PSX_RES);
        psx_summary = renderer + " >";
    }

    TTF_Font* row_font = Fonts::getFont(dense ? Fonts::FONTSMALL : Fonts::FONTBIG);
    if (row_font == NULL) row_font = Fonts::getFont(Fonts::FONTBIG);

    for (int i = 0; i < row_count; ++i)
    {
        const int act = rows[i];
        std::string label;
        std::string val;
        switch (act)
        {
            case OPT_ROW_ASPECT:   label = TText(OK_OPT_ASPECT);   val = "< " + ratio_text + " >"; break;
            case OPT_ROW_FILTER:   label = TText(OK_OPT_FILTER);   val = "< " + filter_text + " >"; break;
            case OPT_ROW_PSX:      label = TText(OK_OPT_PSX);      val = psx_summary; break;
            case OPT_ROW_ADVANCED: label = AdvText("title"); val = ">"; break;
            case OPT_ROW_CONTROLS: label = TText(OK_OPT_CONTROLS); val = ">"; break;
            case OPT_ROW_CHEATS:     label = TText(OK_OPT_CHEATS);     val = cheat_val_str; break;
            case OPT_ROW_GUIDE:      label = TText(OK_OPT_GUIDE);      val = ">"; break;
            case OPT_ROW_SAVE_APPLY: label = TText(OK_OPT_SAVE_APPLY); val = TText(video_dirty ? OK_OPT_UNSAVED : OK_OPT_SYNCED); break;
            case OPT_ROW_BACK:       label = TText(OK_OPT_BACK);       val = ""; break;
        }

        int rx = panel_x + 28;
        int ry = panel_y + 18 + i * row_step;
        int rw = panel_w - 56;
        int rh = row_h;
        bool sel = (i == opt_sel);
        bool highlight_val = sel || (act == OPT_ROW_SAVE_APPLY && video_dirty);

        DrawRoundedCard(surface, rx, ry, rw, rh, 12,
                        sel ? 0xFF : 0xEF, sel ? 0xFF : 0xEC, sel ? 0xFF : 0xE6, sel);
        if (sel)
            DrawFocusOutline(surface, rx, ry, rw, rh, 12);
        else
            DrawBorderOutline(surface, rx, ry, rw, rh, 12, 0xD6, 0xD2, 0xC8);

        DrawTextLeftVCenter(surface, row_font, label.c_str(), rx + 22, ry + rh / 2, text_color);
        if (!val.empty())
        {
            DrawTextRightVCenter(surface, row_font,
                                 val.c_str(), rx + rw - 22, ry + rh / 2,
                                 highlight_val ? green_color : muted_color);
        }
    }

    TTF_Font* hint_font = Fonts::getFont(Fonts::FONTSMALL);
    if (!status_msg.empty())
    {
        std::string clipped = TruncateUtf8ToWidth(hint_font, status_msg, panel_w - 48);
        DrawTextCenteredInBox(surface, hint_font, clipped.c_str(),
                              surface->w / 2, panel_y + panel_h - 46, green_color);
    }

    DrawTextCenteredInBox(surface, hint_font,
                          TText(OK_OPT_HINT),
                          surface->w / 2, panel_y + panel_h - 20, muted_color);
}

void DrawPsxOptionsPanel(SDL_Surface* surface, GameMenu* gameMenu, int psx_sel,
                         const std::string& status_msg,
                         SDL_Color text_color, SDL_Color muted_color, SDL_Color green_color)
{
    DrawTopPill(surface, TText(OK_PSX_TITLE), text_color);

    const int row_count = PSX_ROW_COUNT;
    const int row_h = 44;
    const int row_step = 50;
    const int panel_w = 780;
    const int panel_h = 22 + row_count * row_step + (status_msg.empty() ? 42 : 68);
    const int panel_x = (surface->w - panel_w) / 2;
    const int panel_y = (surface->h - panel_h) / 2 + 16;
    DrawRoundedCard(surface, panel_x, panel_y, panel_w, panel_h, 20, 0xF7, 0xF6, 0xF2, true);

    const char* labels[PSX_ROW_COUNT] = {
        TText(OK_PSX_RENDERER),
        TText(OK_PSX_RES),
        TText(OK_PSX_PGXP),
        TText(OK_PSX_TEX),
        TText(OK_PSX_TRUECOLOR),
        TText(OK_PSX_WIDESCREEN),
        TText(OK_PSX_SAVE_GAME),
        TText(OK_PSX_SAVE_CORE)
    };

    TTF_Font* small_font = Fonts::getFont(Fonts::FONTSMALL);
    if (small_font == NULL) small_font = Fonts::getFont(Fonts::FONTBIG);
    CfgLoader* cfg = gameMenu->getCfgLoader();
    const std::string renderer = GetCoreOptRawValue(cfg, kPsxOptionKeys[PSX_RENDERER]);

    for (int i = 0; i < row_count; ++i)
    {
        int rx = panel_x + 28;
        int ry = panel_y + 20 + i * row_step;
        int rw = panel_w - 56;
        int rh = row_h;
        bool sel = (i == psx_sel);

        DrawRoundedCard(surface, rx, ry, rw, rh, 12,
                        sel ? 0xFF : 0xEF, sel ? 0xFF : 0xEC, sel ? 0xFF : 0xE6, sel);
        if (sel)
            DrawFocusOutline(surface, rx, ry, rw, rh, 12);
        else
            DrawBorderOutline(surface, rx, ry, rw, rh, 12, 0xD6, 0xD2, 0xC8);

        const bool enabled = PsxRowEnabled(renderer, i);
        DrawTextLeftVCenter(surface, small_font, labels[i], rx + 22, ry + rh / 2,
                            enabled ? text_color : muted_color);

        std::string val;
        if (!enabled)
            val = TText(OK_PSX_NA);
        else if (i < PSX_SAVE_GAME)
            val = "< " + FormatPsxOptValue(cfg, i) + " >";
        else
            val = "A";

        DrawTextRightVCenter(surface, small_font, val.c_str(), rx + rw - 22, ry + rh / 2,
                             sel ? green_color : muted_color);
    }

    if (!status_msg.empty())
    {
        DrawTextCenteredInBox(surface, small_font, status_msg.c_str(),
                              surface->w / 2, panel_y + panel_h - 46, green_color);
    }

    DrawTextCenteredInBox(surface, small_font, TText(OK_PSX_HINT),
                          surface->w / 2, panel_y + panel_h - 20, muted_color);
}

static int ctrl_port = 0;

void DrawControlsPanel(SDL_Surface* surface, GameMenu* gameMenu, int ctrl_sel,
                       bool ctrl_waiting, const std::string& status_msg,
                       SDL_Color text_color, SDL_Color muted_color, SDL_Color green_color)
{
    std::string title = std::string(TText(OK_CTRL_TITLE)) + "   < P" + Constant::intToString(ctrl_port + 1) + " >";
    DrawTopPill(surface, title.c_str(), text_color);

    const int total = 15; /* 12 buttons + 3 action rows */
    const int visible = 6;
    const int panel_w = 860;
    const int panel_h = 490;
    const int panel_x = (surface->w - panel_w) / 2;
    const int panel_y = 112;
    DrawRoundedCard(surface, panel_x, panel_y, panel_w, panel_h, 20, 0xF7, 0xF6, 0xF2, true);

    TTF_Font* small_font = Fonts::getFont(Fonts::FONTSMALL);
    if (small_font == NULL) small_font = Fonts::getFont(Fonts::FONTBIG);

    int start = 0;
    if (ctrl_sel >= visible)
        start = ctrl_sel - visible + 1;
    if (start > total - visible)
        start = total - visible;
    if (start < 0) start = 0;

    t_joy_state& inputs = gameMenu->joystick->inputs;
    const int rw = panel_w - 72;

    for (int row = 0; row < visible && (start + row) < total; ++row)
    {
        const int idx = start + row;
        const int rx = panel_x + 28;
        const int ry = panel_y + 24 + row * 64;
        const int rh = 52;
        const bool sel = (idx == ctrl_sel);

        DrawRoundedCard(surface, rx, ry, rw, rh, 12,
                        sel ? 0xFF : 0xEF, sel ? 0xFF : 0xEC, sel ? 0xFF : 0xE6, sel);
        if (sel)
            DrawFocusOutline(surface, rx, ry, rw, rh, 12);
        else
            DrawBorderOutline(surface, rx, ry, rw, rh, 12, 0xD6, 0xD2, 0xC8);

        if (idx < 12)
        {
            const int retro_id = kRemapButtons[idx];
            std::string left_label = kRemapDefaultLabels[idx];
            const char* core_desc = liangjhInputDescriptor((unsigned)retro_id);
            if (core_desc != NULL && core_desc[0] != '\0' && left_label != core_desc)
            {
                left_label += "  (";
                left_label += core_desc;
                left_label += ")";
            }
            left_label = TruncateUtf8ToWidth(small_font, left_label, rw - 280);
            DrawTextLeftVCenter(surface, small_font, left_label.c_str(),
                                rx + 20, ry + rh / 2, text_color);

            std::string right_val;
            if (sel && ctrl_waiting)
            {
                right_val = "...";
            }
            else
            {
                right_val = "[" + FormatPhysicalPadBinding(inputs.mapperCore, ctrl_port, retro_id) + "]";
                if (inputs.rapidFire[ctrl_port][retro_id])
                {
                    right_val += "   ";
                    right_val += TText(OK_CTRL_TURBO_ON);
                }
            }
            DrawTextRightVCenter(surface, small_font, right_val.c_str(),
                                 rx + rw - 20, ry + rh / 2,
                                 (sel || inputs.rapidFire[ctrl_port][retro_id]) ? green_color : muted_color);
        }
        else
        {
            const char* act_label = (idx == 12) ? TText(OK_CTRL_SAVE_GAME)
                                  : (idx == 13) ? TText(OK_CTRL_SAVE_CORE)
                                                : TText(OK_CTRL_RESET);
            DrawTextLeftVCenter(surface, small_font, act_label,
                                rx + 20, ry + rh / 2, text_color);
            DrawTextRightVCenter(surface, small_font, "A",
                                 rx + rw - 20, ry + rh / 2, sel ? green_color : muted_color);
        }
    }

    /* 右侧滚动条 */
    {
        const int track_x = panel_x + panel_w - 24;
        const int track_y = panel_y + 24;
        const int track_w = 6;
        const int track_h = (visible - 1) * 64 + 52;
        FillRoundedBox(surface, track_x, track_y, track_w, track_h, 3, 0xDD, 0xD9, 0xD0, 255);
        int thumb_h = track_h * visible / total;
        if (thumb_h < 28) thumb_h = 28;
        int max_start = total - visible;
        int thumb_y = track_y + ((max_start > 0) ? (start * (track_h - thumb_h) / max_start) : 0);
        FillRoundedBox(surface, track_x, thumb_y, track_w, thumb_h, 3, 0x10, 0x7C, 0x10, 255);
    }

    if (ctrl_waiting)
    {
        DrawTextCenteredInBox(surface, small_font, TText(OK_CTRL_WAITING),
                              surface->w / 2, panel_y + panel_h - 50, green_color);
    }
    else if (!status_msg.empty())
    {
        DrawTextCenteredInBox(surface, small_font, status_msg.c_str(),
                              surface->w / 2, panel_y + panel_h - 50, green_color);
    }

    DrawTextCenteredInBox(surface, small_font, TText(OK_CTRL_HINT),
                          surface->w / 2, panel_y + panel_h - 22, muted_color);
}

struct GuideIconCache
{
    SDL_Surface* btn[2]; /* 0=X, 1=Y */
    bool tried[2];
    GuideIconCache()
    {
        btn[0] = btn[1] = NULL;
        tried[0] = tried[1] = false;
    }
    ~GuideIconCache()
    {
        for (int i = 0; i < 2; ++i)
        {
            if (btn[i] != NULL)
            {
                SDL_FreeSurface(btn[i]);
                btn[i] = NULL;
            }
        }
    }
    SDL_Surface* get(int idx)
    {
        if (idx < 0 || idx > 1) return NULL;
        if (!tried[idx])
        {
            tried[idx] = true;
            std::string base = Constant::getAppDir();
            while (!base.empty() && (base[base.size() - 1] == '\\' || base[base.size() - 1] == '/'))
                base.erase(base.size() - 1);
            std::string sep = Constant::getFileSep();
            std::string name = (idx == 0) ? "btn_x.png" : "btn_y.png";
            std::string path = base + sep + "assets" + sep + "ui" + sep + name;
            SDL_Surface* raw = IMG_Load(path.c_str());
            if (raw != NULL)
            {
                btn[idx] = raw;
            }
        }
        return btn[idx];
    }
};
GuideIconCache g_guide_icons;

/* 纯 C++ 32 位双线性 Alpha 混合贴图：避开旧版 SDL_SoftStretch DEP 问题并兼容 Xbox 大端格式。 */
void BlitScaledRgbaAlpha(SDL_Surface* src, SDL_Surface* dst, int dx, int dy, int dw, int dh)
{
    if (src == NULL || dst == NULL || dw <= 0 || dh <= 0) return;
    if (src->format == NULL || dst->format == NULL || dst->format->BytesPerPixel != 4) return;
    if (src->format->BytesPerPixel != 4 && src->format->BytesPerPixel != 3) return;

    bool lock_s = SDL_MUSTLOCK(src) != 0;
    bool lock_d = SDL_MUSTLOCK(dst) != 0;
    if (lock_s && SDL_LockSurface(src) != 0) return;
    if (lock_d && SDL_LockSurface(dst) != 0)
    {
        if (lock_s) SDL_UnlockSurface(src);
        return;
    }

    SDL_PixelFormat* sf = src->format;
    const SDL_PixelFormat* df = dst->format;
    const Uint32 rm = df->Rmask, gm = df->Gmask, bm = df->Bmask, am = df->Amask;
    const Uint32 rs = df->Rshift, gs = df->Gshift, bs = df->Bshift;

    for (int oy = 0; oy < dh; ++oy)
    {
        int py = dy + oy;
        if (py < 0 || py >= dst->h) continue;
        float fy = ((float)oy + 0.5f) * (float)src->h / (float)dh - 0.5f;
        if (fy < 0.0f) fy = 0.0f;
        int sy0 = (int)fy;
        int sy1 = (sy0 + 1 < src->h) ? (sy0 + 1) : sy0;
        float wy = fy - (float)sy0;
        Uint32* drow = (Uint32*)((Uint8*)dst->pixels + py * dst->pitch);

        for (int ox = 0; ox < dw; ++ox)
        {
            int px = dx + ox;
            if (px < 0 || px >= dst->w) continue;
            float fx = ((float)ox + 0.5f) * (float)src->w / (float)dw - 0.5f;
            if (fx < 0.0f) fx = 0.0f;
            int sx0 = (int)fx;
            int sx1 = (sx0 + 1 < src->w) ? (sx0 + 1) : sx0;
            float wx = fx - (float)sx0;

            int coords[4][2] = { { sx0, sy0 }, { sx1, sy0 }, { sx0, sy1 }, { sx1, sy1 } };
            float weights[4] = { (1.0f - wx) * (1.0f - wy), wx * (1.0f - wy),
                                 (1.0f - wx) * wy, wx * wy };
            float acc_r = 0.0f, acc_g = 0.0f, acc_b = 0.0f, acc_a = 0.0f;
            for (int k = 0; k < 4; ++k)
            {
                const Uint8* sp = (const Uint8*)src->pixels +
                                  coords[k][1] * src->pitch + coords[k][0] * sf->BytesPerPixel;
                Uint32 spx = 0;
                if (sf->BytesPerPixel == 4)
                    spx = *(const Uint32*)sp;
                else
                    spx = ((Uint32)sp[0]) | ((Uint32)sp[1] << 8) | ((Uint32)sp[2] << 16);
                Uint8 sr, sg, sb, sa;
                SDL_GetRGBA(spx, sf, &sr, &sg, &sb, &sa);
                float a = (sf->Amask != 0) ? ((float)sa / 255.0f) : 1.0f;
                acc_r += (float)sr * a * weights[k];
                acc_g += (float)sg * a * weights[k];
                acc_b += (float)sb * a * weights[k];
                acc_a += a * weights[k];
            }
            if (acc_a <= 0.002f) continue;
            Uint32 out_a = (Uint32)(acc_a * 255.0f + 0.5f);
            if (out_a > 255) out_a = 255;
            Uint32 inv_a = 255 - out_a;
            Uint32 dc = drow[px];
            Uint32 rr = ((((dc & rm) >> rs) * inv_a) + (Uint32)(acc_r * 255.0f + 0.5f)) >> 8;
            Uint32 rg = ((((dc & gm) >> gs) * inv_a) + (Uint32)(acc_g * 255.0f + 0.5f)) >> 8;
            Uint32 rb = ((((dc & bm) >> bs) * inv_a) + (Uint32)(acc_b * 255.0f + 0.5f)) >> 8;
            if (rr > 255) rr = 255;
            if (rg > 255) rg = 255;
            if (rb > 255) rb = 255;
            drow[px] = (rr << rs) | (rg << gs) | (rb << bs) | am;
        }
    }

    if (lock_d) SDL_UnlockSurface(dst);
    if (lock_s) SDL_UnlockSurface(src);
}

void DrawGuidePillBadge(SDL_Surface* surface, int x, int y, int w, int h,
                        const char* label, Uint8 br, Uint8 bg, Uint8 bb)
{
    SDL_Color fg = { 0xFF, 0xFF, 0xFF, 255 };
    FillRoundedBox(surface, x, y, w, h, h / 3, br, bg, bb, 255);
    DrawBorderOutline(surface, x, y, w, h, h / 3, 0xC6, 0xC2, 0xB8);
    DrawTextCenteredInBox(surface, Fonts::getFont(Fonts::FONTSMALL),
                          label, x + w / 2, y + h / 2, fg);
}

void DrawGuideBtnPng(SDL_Surface* surface, int icon_idx, int x, int y, int size,
                     const char* fallback, Uint8 fr, Uint8 fg, Uint8 fb)
{
    SDL_Surface* tex = g_guide_icons.get(icon_idx);
    if (tex != NULL)
    {
        BlitScaledRgbaAlpha(tex, surface, x, y, size, size);
        return;
    }
    SDL_Color white = { 0xFF, 0xFF, 0xFF, 255 };
    FillRoundedBox(surface, x, y, size, size, size / 2, fr, fg, fb, 255);
    DrawTextCenteredInBox(surface, Fonts::getFont(Fonts::FONTSMALL),
                          fallback, x + size / 2, y + size / 2, white);
}

void DrawControllerGuidePanel(SDL_Surface* surface, SDL_Color text_color,
                              SDL_Color muted_color)
{
    DrawTopPill(surface, TText(OK_GUIDE_TITLE), text_color);

    const int panel_w = 1040;
    const int panel_h = 524;
    const int panel_x = (surface->w - panel_w) / 2;
    const int panel_y = 106;
    DrawRoundedCard(surface, panel_x, panel_y, panel_w, panel_h, 22, 0xF7, 0xF6, 0xF2, true);

    const int row_keys[6] = {
        OK_GUIDE_ROW0, OK_GUIDE_ROW1, OK_GUIDE_ROW2,
        OK_GUIDE_ROW3, OK_GUIDE_ROW4, OK_GUIDE_ROW5
    };
    TTF_Font* desc_font = Fonts::getFont(Fonts::FONTBIG);
    TTF_Font* op_font = Fonts::getFont(Fonts::FONTBIG);
    const int icon_sz = 42;

    for (int i = 0; i < 6; ++i)
    {
        int rx = panel_x + 28;
        int ry = panel_y + 20 + i * 78;
        int rw = panel_w - 56;
        int rh = 68;
        Uint8 bg_r = (i % 2 == 0) ? 0xFF : 0xEF;
        Uint8 bg_g = (i % 2 == 0) ? 0xFF : 0xEC;
        Uint8 bg_b = (i % 2 == 0) ? 0xFF : 0xE6;
        DrawRoundedCard(surface, rx, ry, rw, rh, 14, bg_r, bg_g, bg_b, false);
        DrawBorderOutline(surface, rx, ry, rw, rh, 14, 0xDD, 0xDA, 0xD2);

        int cy = ry + rh / 2;
        int bx = rx + 24;
        int by = cy - 19;
        int iy = cy - icon_sz / 2;

        if (i == 0) /* Back + Y */
        {
            DrawGuidePillBadge(surface, bx, by, 76, 38, "Back", 0x2E, 0x33, 0x2F);
            DrawTextCenteredInBox(surface, op_font, "+", bx + 95, cy, muted_color);
            DrawGuideBtnPng(surface, 1, bx + 114, iy, icon_sz, "Y", 0xE0, 0xC1, 0x1F);
        }
        else if (i == 1) /* LB / RB */
        {
            DrawGuidePillBadge(surface, bx, by, 68, 38, "LB", 0x2E, 0x33, 0x2F);
            DrawTextCenteredInBox(surface, op_font, "/", bx + 86, cy, muted_color);
            DrawGuidePillBadge(surface, bx + 104, by, 68, 38, "RB", 0x2E, 0x33, 0x2F);
        }
        else if (i == 2) /* LB + RB */
        {
            DrawGuidePillBadge(surface, bx, by, 68, 38, "LB", 0x2E, 0x33, 0x2F);
            DrawTextCenteredInBox(surface, op_font, "+", bx + 86, cy, muted_color);
            DrawGuidePillBadge(surface, bx + 104, by, 68, 38, "RB", 0x2E, 0x33, 0x2F);
        }
        else if (i == 3) /* X / Y */
        {
            DrawGuideBtnPng(surface, 0, bx + 12, iy, icon_sz, "X", 0x1F, 0x36, 0xE0);
            DrawTextCenteredInBox(surface, op_font, "/", bx + 76, cy, muted_color);
            DrawGuideBtnPng(surface, 1, bx + 96, iy, icon_sz, "Y", 0xE0, 0xC1, 0x1F);
        }
        else if (i == 4) /* R3 */
        {
            DrawGuidePillBadge(surface, bx + 38, by, 76, 38, "R3", 0x10, 0x7C, 0x10);
        }
        else /* Back + Start */
        {
            DrawGuidePillBadge(surface, bx, by, 76, 38, "Back", 0x2E, 0x33, 0x2F);
            DrawTextCenteredInBox(surface, op_font, "+", bx + 95, cy, muted_color);
            DrawGuidePillBadge(surface, bx + 114, by, 82, 38, "Start", 0x2E, 0x33, 0x2F);
        }

        const int desc_x = rx + 252;
        const int desc_max_w = rw - 274;
        std::string desc = TruncateUtf8ToWidth(desc_font, TText(row_keys[i]), desc_max_w);
        DrawTextLeftVCenter(surface, desc_font, desc.c_str(), desc_x, cy, text_color);
    }

    DrawTextCenteredInBox(surface, Fonts::getFont(Fonts::FONTSMALL),
                          TText(OK_GUIDE_HINT),
                          surface->w / 2, panel_y + panel_h - 18, muted_color);
}

void DrawCheatsPanel(SDL_Surface* surface, int cheat_sel,
                     SDL_Color text_color, SDL_Color muted_color, SDL_Color green_color)
{
    CheatManager* cm = CheatManager::instance();
    std::vector<Cheat>& cheats = cm->list();

    char title_buf[128];
    if (cheats.empty())
    {
        _snprintf(title_buf, sizeof(title_buf) - 1, "%s", TText(OK_CHEAT_TITLE));
        title_buf[sizeof(title_buf) - 1] = '\0';
    }
    else
    {
        char sum_buf[64];
        _snprintf(sum_buf, sizeof(sum_buf) - 1, TText(OK_CHEAT_SUMMARY),
                  (unsigned)cm->enabledCount(), (unsigned)cheats.size());
        sum_buf[sizeof(sum_buf) - 1] = '\0';
        _snprintf(title_buf, sizeof(title_buf) - 1, "%s (%s)", TText(OK_CHEAT_TITLE), sum_buf);
        title_buf[sizeof(title_buf) - 1] = '\0';
    }
    DrawTopPill(surface, title_buf, text_color);

    const int panel_w = 780;
    const int panel_h = 468;
    const int panel_x = (surface->w - panel_w) / 2;
    const int panel_y = 112;
    DrawRoundedCard(surface, panel_x, panel_y, panel_w, panel_h, 20, 0xF7, 0xF6, 0xF2, true);

    if (cheats.empty())
    {
        DrawTextCenteredInBox(surface, Fonts::getFont(Fonts::FONTBIG),
                              TText(OK_CHEAT_EMPTY_TITLE),
                              surface->w / 2, panel_y + 84, text_color);

        std::string hint_path = cm->getSuggestedPath();
        if (hint_path.empty())
            hint_path = cm->displayFilename();
        if (!hint_path.empty())
        {
            std::string path_line = std::string(TText(OK_CHEAT_EMPTY_PATH)) + " " + hint_path;
            DrawTextCenteredInBox(surface, Fonts::getFont(Fonts::FONTSMALL),
                                  path_line.c_str(),
                                  surface->w / 2, panel_y + 136, green_color);
        }

        DrawTextCenteredInBox(surface, Fonts::getFont(Fonts::FONTSMALL),
                              TText(OK_CHEAT_EMPTY_TIP),
                              surface->w / 2, panel_y + 178, muted_color);

        if (cm->skippedCount() > 0)
        {
            std::ostringstream oss;
            oss << TText(OK_CHEAT_SKIPPED) << " "
                << cm->skippedCount() << " ("
                << cm->skippedEmptyCount() << "/"
                << cm->skippedInvalidCount() << ")";
            DrawTextCenteredInBox(surface, Fonts::getFont(Fonts::FONTSMALL),
                                  oss.str().c_str(),
                                  surface->w / 2, panel_y + 220, muted_color);
        }

        const int bw = 300;
        const int bh = 58;
        const int bx = (surface->w - bw) / 2;
        const int by = panel_y + 278;
        DrawRoundedCard(surface, bx, by, bw, bh, 14, 0xFF, 0xFF, 0xFF, true);
        DrawFocusOutline(surface, bx, by, bw, bh, 14);
        DrawTextCenteredInBox(surface, Fonts::getFont(Fonts::FONTBIG),
                              TText(OK_CHEAT_RELOAD),
                              surface->w / 2, by + bh / 2, text_color);

        DrawTextCenteredInBox(surface, Fonts::getFont(Fonts::FONTSMALL),
                              TText(OK_CHEAT_EMPTY_HINT),
                              surface->w / 2, panel_y + panel_h - 24, muted_color);
        return;
    }

    TTF_Font* small_font = Fonts::getFont(Fonts::FONTSMALL);
    const int visible = 5;
    const int total = (int)cheats.size();
    const bool has_scroll = (total > visible);

    std::string fname = TruncateUtf8ToWidth(small_font, cm->displayFilename(), panel_w - 220);
    if (!fname.empty())
    {
        DrawTextLeftVCenter(surface, small_font,
                            fname.c_str(), panel_x + 30, panel_y + 26, muted_color);
    }
    char pos_buf[48];
    if (has_scroll)
    {
        int cur_page = cheat_sel / visible + 1;
        int total_pages = (total + visible - 1) / visible;
        _snprintf(pos_buf, sizeof(pos_buf) - 1, "%d / %d  (%d/%d)",
                  cheat_sel + 1, total, cur_page, total_pages);
    }
    else
    {
        _snprintf(pos_buf, sizeof(pos_buf) - 1, "%d / %d", cheat_sel + 1, total);
    }
    pos_buf[sizeof(pos_buf) - 1] = '\0';
    DrawTextRightVCenter(surface, small_font,
                         pos_buf, panel_x + panel_w - 30, panel_y + 26, muted_color);

    int start = 0;
    if (cheat_sel >= visible)
        start = cheat_sel - visible + 1;

    int state_max_w = 0;
    {
        int w_on = 0, w_off = 0, tmp_h = 0;
        Fonts::getSize(small_font, std::string(TText(OK_OPT_ON)), w_on, tmp_h);
        Fonts::getSize(small_font, std::string(TText(OK_OPT_OFF)), w_off, tmp_h);
        state_max_w = (w_on > w_off) ? w_on : w_off;
    }
    const int row_right_pad = has_scroll ? 16 : 0;
    const int rw = panel_w - 56 - row_right_pad;
    const int desc_max_px = rw - 20 - 20 - state_max_w - 20;
    const bool prefer_zh = (g_overlay_loaded_lang.compare(0, 2, "zh") == 0);

    for (int row = 0; row < visible && (start + row) < total; ++row)
    {
        int idx = start + row;
        int rx = panel_x + 28;
        int ry = panel_y + 48 + row * 68;
        int rh = 56;
        bool sel = (idx == cheat_sel);

        DrawRoundedCard(surface, rx, ry, rw, rh, 12,
                        sel ? 0xFF : 0xEF, sel ? 0xFF : 0xEC, sel ? 0xFF : 0xE6, sel);
        if (sel)
            DrawFocusOutline(surface, rx, ry, rw, rh, 12);
        else
            DrawBorderOutline(surface, rx, ry, rw, rh, 12, 0xD6, 0xD2, 0xC8);

        std::string desc = TruncateUtf8ToWidth(small_font, cheats[idx].displayDesc(prefer_zh), desc_max_px);
        DrawTextLeftVCenter(surface, small_font,
                            desc.c_str(), rx + 20, ry + rh / 2, text_color);

        const char* state_str = cheats[idx].enabled ? TText(OK_OPT_ON) : TText(OK_OPT_OFF);
        DrawTextRightVCenter(surface, small_font,
                             state_str, rx + rw - 20, ry + rh / 2,
                             cheats[idx].enabled ? green_color : muted_color);
    }

    if (has_scroll)
    {
        const int track_x = panel_x + panel_w - 24;
        const int track_y = panel_y + 48;
        const int track_w = 6;
        const int track_h = (visible - 1) * 68 + 56;
        FillRoundedBox(surface, track_x, track_y, track_w, track_h, 3, 0xDD, 0xD9, 0xD0, 255);
        int thumb_h = track_h * visible / total;
        if (thumb_h < 28) thumb_h = 28;
        if (thumb_h > track_h) thumb_h = track_h;
        int max_start = total - visible;
        int thumb_y = track_y + ((max_start > 0) ? (start * (track_h - thumb_h) / max_start) : 0);
        FillRoundedBox(surface, track_x, thumb_y, track_w, thumb_h, 3, 0x10, 0x7C, 0x10, 255);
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
                              surface->w / 2, panel_y + panel_h - 48, muted_color);
    }

    DrawTextCenteredInBox(surface, Fonts::getFont(Fonts::FONTSMALL),
                          TText(OK_CHEAT_HINT),
                          surface->w / 2, panel_y + panel_h - 22, muted_color);
}
void CloseOverlayToGame(GameMenu* gameMenu, int& mode, int& selected, bool& confirm_overwrite)
{
    previews.clear();
    g_text_cache.clear();
    ResetDirRepeaters();
    g_overlay_dirty = true;
    g_last_render_state.valid = false;
    mode = MODE_MAIN;
    selected = 0;
    confirm_overwrite = false;
    gameMenu->clearOverlay();
    gameMenu->setEmuStatus(EMU_STARTED);
    if (g_video_changed_this_pause)
    {
        g_video_changed_this_pause = false;
        gameMenu->showSystemMessage(
            FormatOptStatus2(OK_OPT_OSD_ACTIVE,
                             CurrentRatioDisplay(gameMenu),
                             CurrentFilterDisplay(gameMenu)),
            2500);
    }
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

void liangjhLoadAdvanced(GameMenu* menu) { LoadAdvanced(menu); }

void liangjhQuickOverlayInvalidate()
{
    ResetDirRepeaters();
    g_overlay_dirty = true;
    g_last_render_state.valid = false;
}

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
    static int psx_selected = 0;
    static int ctrl_selected = 0;
    static bool ctrl_waiting = false;
    static bool prev_axis_lt = false;
    static bool prev_axis_rt = false;
    static std::string sub_status_msg;
    static bool confirm_overwrite = false;

    if (g_liangjhSlotTest)
    {
        mode = MODE_SAVE_SLOTS;
        g_liangjhSlotTest = false;
        g_overlay_dirty = true;
    }
    if (g_liangjhGuideTest)
    {
        mode = MODE_CONTROLLER_GUIDE;
        g_liangjhGuideTest = false;
        g_overlay_dirty = true;
    }
    if (g_liangjhCheatTest)
    {
        mode = MODE_CHEATS;
        g_liangjhCheatTest = false;
        g_overlay_dirty = true;
    }

    gameMenu->joystick->pollKeys(gameMenu->getEmuStatus());
    if (gameMenu->joystick->evento.quit)
    {
        previews.clear();
        g_text_cache.clear();
        g_last_render_state.valid = false;
        g_overlay_dirty = true;
        gameMenu->running = false;
        return true;
    }

    t_joy_state& inputs = gameMenu->joystick->inputs;
    const Uint32 now_ms = SDL_GetTicks();

    /* 按键设置等待捕获物理按键时，先于常规导航事件消耗原始按键边沿，防止 A/B 触发返回。 */
    bool handled_ctrl_capture = false;
    if (mode == MODE_CONTROLS && ctrl_waiting)
    {
        handled_ctrl_capture = true;
        const int target_retro = (ctrl_selected >= 0 && ctrl_selected < 12)
                               ? kRemapButtons[ctrl_selected] : -1;
        const int mod_sdl = sdlBtnOf(JOY_BUTTON_SELECT);
        bool captured = false;
        bool cancelled = false;

        if (ConsumeKey(inputs, RETROK_ESCAPE) || AnyPlayerPressed(inputs, JOY_BUTTON_SELECT) ||
            !gameMenu->joystick->g_joysticks[ctrl_port])
        {
            cancelled = true;
        }
        else
        {
            for (int b = 0; b < MAX_SDL_BUTTONS; ++b)
            {
                if (inputs.btn_pressed[ctrl_port][b])
                {
                    inputs.btn_pressed[ctrl_port][b] = false;
                    if (b == mod_sdl)
                    {
                        cancelled = true;
                    }
                    else if (target_retro >= 0)
                    {
                        inputs.mapperCore.setAxisFromSdl(ctrl_port, -1, target_retro);
                        inputs.mapperCore.setBtnFromSdl(ctrl_port, b, target_retro);
                        captured = true;
                    }
                    break;
                }
            }
#ifndef _XBOX
            if (!captured && !cancelled && target_retro >= 0)
            {
                const bool cur_rt = inputs.axis_state[ctrl_port][4];
                const bool cur_lt = inputs.axis_state[ctrl_port][5];
                if (cur_rt && !prev_axis_rt)
                {
                    inputs.mapperCore.setBtnFromSdl(ctrl_port, -1, target_retro);
                    inputs.mapperCore.setAxisFromSdl(ctrl_port, 4, target_retro);
                    captured = true;
                }
                else if (cur_lt && !prev_axis_lt)
                {
                    inputs.mapperCore.setBtnFromSdl(ctrl_port, -1, target_retro);
                    inputs.mapperCore.setAxisFromSdl(ctrl_port, 5, target_retro);
                    captured = true;
                }
                prev_axis_rt = cur_rt;
                prev_axis_lt = cur_lt;
            }
#endif
        }

        if (captured || cancelled)
        {
            ctrl_waiting = false;
            sub_status_msg.clear();
            for (int b = 0; b < MAX_SDL_BUTTONS; ++b) inputs.btn_pressed[ctrl_port][b] = false;
            g_overlay_dirty = true;
        }
    }
    else
    {
#ifndef _XBOX
        prev_axis_rt = inputs.axis_state[ctrl_port][4];
        prev_axis_lt = inputs.axis_state[ctrl_port][5];
#endif
    }

    bool key_esc = handled_ctrl_capture ? false : ConsumeKey(inputs, RETROK_ESCAPE);
    bool key_b = handled_ctrl_capture ? false : ConsumeKey(inputs, RETROK_z);
    bool key_a = handled_ctrl_capture ? false : (ConsumeKey(inputs, RETROK_RETURN) || ConsumeKey(inputs, RETROK_x));
    bool key_left = handled_ctrl_capture ? false : (ConsumeKey(inputs, RETROK_LEFT) || ConsumeKey(inputs, RETROK_a));
    bool key_right = handled_ctrl_capture ? false : (ConsumeKey(inputs, RETROK_RIGHT) || ConsumeKey(inputs, RETROK_d));
    bool key_up = handled_ctrl_capture ? false : (ConsumeKey(inputs, RETROK_UP) || ConsumeKey(inputs, RETROK_w));
    bool key_down = handled_ctrl_capture ? false : (ConsumeKey(inputs, RETROK_DOWN) || ConsumeKey(inputs, RETROK_s));

    bool act_back = handled_ctrl_capture ? false : (key_esc || key_b ||
                    AnyPlayerPressed(inputs, JOY_BUTTON_B) ||
                    AnyPlayerPressed(inputs, JOY_BUTTON_SELECT));
    bool act_accept = handled_ctrl_capture ? false : (key_a || AnyPlayerPressed(inputs, JOY_BUTTON_A));
    bool act_disable_all = handled_ctrl_capture ? false : (ConsumeKey(inputs, RETROK_v) || AnyPlayerPressed(inputs, JOY_BUTTON_X));
    bool act_reload = handled_ctrl_capture ? false : (ConsumeKey(inputs, RETROK_c) || AnyPlayerPressed(inputs, JOY_BUTTON_Y));
    bool act_page_up = handled_ctrl_capture ? false : (ConsumeKey(inputs, RETROK_q) || ConsumeKey(inputs, RETROK_PAGEUP) ||
                       AnyPlayerPressed(inputs, JOY_BUTTON_L));
    bool act_page_down = handled_ctrl_capture ? false : (ConsumeKey(inputs, RETROK_e) || ConsumeKey(inputs, RETROK_PAGEDOWN) ||
                         AnyPlayerPressed(inputs, JOY_BUTTON_R));
    bool act_left = handled_ctrl_capture ? false : (key_left || g_dir_repeat[0].update(
        AnyPlayerHeld(inputs, JOY_BUTTON_LEFT), AnyPlayerPressed(inputs, JOY_BUTTON_LEFT), now_ms));
    bool act_right = handled_ctrl_capture ? false : (key_right || g_dir_repeat[1].update(
        AnyPlayerHeld(inputs, JOY_BUTTON_RIGHT), AnyPlayerPressed(inputs, JOY_BUTTON_RIGHT), now_ms));
    bool act_up = handled_ctrl_capture ? false : (key_up || g_dir_repeat[2].update(
        AnyPlayerHeld(inputs, JOY_BUTTON_UP), AnyPlayerPressed(inputs, JOY_BUTTON_UP), now_ms));
    bool act_down = handled_ctrl_capture ? false : (key_down || g_dir_repeat[3].update(
        AnyPlayerHeld(inputs, JOY_BUTTON_DOWN), AnyPlayerPressed(inputs, JOY_BUTTON_DOWN), now_ms));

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
        }
        else if (mode == MODE_CHORDS || mode == MODE_CORE)
        {
            advRow = mode == MODE_CORE ? 3 : 4;
            mode = MODE_ADVANCED;
            sub_status_msg.clear();
        }
        else if (mode == MODE_ADVANCED || mode == MODE_CHEATS || mode == MODE_CONTROLLER_GUIDE ||
                 mode == MODE_PSX_OPTIONS || mode == MODE_CONTROLS)
        {
            ctrl_waiting = false;
            sub_status_msg.clear();
            mode = MODE_OPTIONS;
        }
        else if (mode != MODE_MAIN)
        {
            previews.clear();
            sub_status_msg.clear();
            mode = MODE_MAIN;
        }
        else
        {
            CloseOverlayToGame(gameMenu, mode, selected, confirm_overwrite);
            return true;
        }
    }
    else if (mode == MODE_SAVE_SLOTS || mode == MODE_LOAD_SLOTS)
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
            const int old_page = slot_selected / 3;
            if (act_page_up || act_page_down)
                slot_selected = ((old_page + (act_page_up ? 3 : 1)) % 4) * 3;
            else if (act_left || act_right)
                slot_selected = (slot_selected + (act_left ? 9 : 1)) % MAX_SAVESTATES;
            if (slot_selected / 3 != old_page) previews.clear();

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
        std::vector<int> opt_rows;
        BuildOptionsRows(opt_rows);
        const int opt_count = (int)opt_rows.size();
        if (opt_selected < 0 || opt_selected >= opt_count)
            opt_selected = 0;

        if (act_up && opt_selected > 0)
            opt_selected -= 1;
        if (act_down && opt_selected + 1 < opt_count)
            opt_selected += 1;

        const int cur_act = opt_rows[opt_selected];
        if (act_reload)
        {
            bool saved = SaveVideoConfigFromOverlay(gameMenu);
            if (saved) g_video_dirty = false;
            sub_status_msg = FormatOptStatus2(
                saved ? OK_OPT_SAVED : OK_OPT_SAVE_RO,
                CurrentRatioDisplay(gameMenu),
                CurrentFilterDisplay(gameMenu));
            g_overlay_dirty = true;
        }
        else if (act_accept || ((cur_act == OPT_ROW_ASPECT || cur_act == OPT_ROW_FILTER) && (act_left || act_right)))
        {
            if (cur_act == OPT_ROW_ASPECT)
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
                g_video_dirty = true;
                g_video_changed_this_pause = true;
                sub_status_msg = FormatOptStatus1(OK_OPT_APPLIED_ASPECT, CurrentRatioDisplay(gameMenu));
                g_overlay_dirty = true;
            }
            else if (cur_act == OPT_ROW_FILTER)
            {
                #ifdef SALVIA_GPU_VIDEO
                ConfigEmu* cfgEmu = gameMenu->getCfgLoader()->getCfgEmu();
                if (cfgEmu != NULL) cfgEmu->shaderMode = 0;
                ShaderRegistry* shaders = ShaderRegistry::instance();
                const int total_shaders = shaders->count();
                if (total_shaders > 0)
                {
                    int cur = (gameMenu->current_shader != NULL) ? *gameMenu->current_shader : 0;
                    int step = act_left ? -1 : 1;
                    int target = (cur + step) % total_shaders;
                    if (target < 0) target += total_shaders;
                    if (gameMenu->current_shader != NULL)
                        *gameMenu->current_shader = target;
                    XBOX_SelectEffect(target);
                    gameMenu->getCfgLoader()->current_video_settings.filter = target;
                    g_video_dirty = true;
                    g_video_changed_this_pause = true;
                    sub_status_msg = FormatOptStatus1(OK_OPT_APPLIED_FILTER, CurrentFilterDisplay(gameMenu));
                    g_overlay_dirty = true;
                }
                #endif
            }
            else if (cur_act == OPT_ROW_PSX)
            {
                psx_selected = 0;
                sub_status_msg.clear();
                mode = MODE_PSX_OPTIONS;
                g_overlay_dirty = true;
            }
            else if (cur_act == OPT_ROW_ADVANCED)
            {
                mode = MODE_ADVANCED;
                advRow = 0;
                sub_status_msg.clear();
            }
            else if (cur_act == OPT_ROW_CONTROLS)
            {
                ctrl_selected = 0;
                ctrl_waiting = false;
                sub_status_msg.clear();
                mode = MODE_CONTROLS;
                g_overlay_dirty = true;
            }
            else if (cur_act == OPT_ROW_CHEATS)
            {
                cheat_selected = 0;
                mode = MODE_CHEATS;
                g_overlay_dirty = true;
            }
            else if (cur_act == OPT_ROW_GUIDE)
            {
                mode = MODE_CONTROLLER_GUIDE;
                g_overlay_dirty = true;
            }
            else if (cur_act == OPT_ROW_SAVE_APPLY)
            {
                bool saved = SaveVideoConfigFromOverlay(gameMenu);
                if (saved) g_video_dirty = false;
                g_video_changed_this_pause = false;
                std::string toast = FormatOptStatus2(
                    saved ? OK_OPT_SAVED : OK_OPT_SAVE_RO,
                    CurrentRatioDisplay(gameMenu),
                    CurrentFilterDisplay(gameMenu));
                sub_status_msg.clear();
                CloseOverlayToGame(gameMenu, mode, selected, confirm_overwrite);
                gameMenu->showSystemMessage(toast, 2800);
                return true;
            }
            else if (cur_act == OPT_ROW_BACK)
            {
                sub_status_msg.clear();
                mode = MODE_MAIN;
            }
        }
    }
    else if (mode == MODE_ADVANCED || mode == MODE_CORE || mode == MODE_CHORDS)
    {
        const int count = AdvancedCount(mode);
        if (act_up || act_down || act_page_up || act_page_down)
        {
            advRow += act_page_up ? -7 : act_page_down ? 7 : act_up ? -1 : 1;
            if (advRow < 0) advRow = 0;
            if (advRow >= count) advRow = count - 1;
            sub_status_msg.clear();
            g_overlay_dirty = true;
        }
        else if (act_accept || act_left || act_right)
        {
            ChangeAdvanced(gameMenu, mode, act_left ? -1 : 1, act_accept, sub_status_msg);
            g_overlay_dirty = true;
        }
    }
    else if (mode == MODE_PSX_OPTIONS)
    {
        CfgLoader* cfg = gameMenu->getCfgLoader();
        const std::string renderer = GetCoreOptRawValue(cfg, kPsxOptionKeys[PSX_RENDERER]);
        if (act_up || act_down)
        {
            const int dir = act_up ? -1 : 1;
            for (int i = psx_selected + dir; i >= 0 && i < PSX_ROW_COUNT; i += dir)
            {
                if (!PsxRowEnabled(renderer, i)) continue;
                psx_selected = i;
                break;
            }
        }

        if (psx_selected < PSX_SAVE_GAME && (act_left || act_right || act_accept))
        {
            if (PsxRowEnabled(renderer, psx_selected) &&
                StepCoreOpt(cfg, kPsxOptionKeys[psx_selected], act_left ? -1 : 1))
            {
                if (psx_selected == PSX_TEX || psx_selected == PSX_TRUECOLOR)
                {
                    liangjhNotifyCoreOptionsChanged(gameMenu);
                    sub_status_msg.clear();
                }
                else
                    sub_status_msg = TText(OK_PSX_RESTART);
                g_overlay_dirty = true;
            }
        }
        else if (act_accept && cfg != NULL)
        {
            const bool per_game = psx_selected == PSX_SAVE_GAME;
            const char* rp = liangjhCurrentRomPath();
            bool saved = false;
            if (per_game && rp && rp[0])
                saved = !cfg->saveGameCoreParams(rp).empty();
            else if (!per_game)
                saved = !cfg->saveCoreParams().empty();
            sub_status_msg = TText(!saved ? OK_PSX_FAILED :
                                   (per_game ? OK_PSX_SAVED_GAME : OK_PSX_SAVED_CORE));
            g_overlay_dirty = true;
        }
    }
    else if (mode == MODE_CONTROLS && !ctrl_waiting)
    {
        if (act_left || act_right)
        {
            ctrl_port = (ctrl_port + (act_left ? MAX_PLAYERS-1 : 1)) % MAX_PLAYERS;
            sub_status_msg.clear();
            g_overlay_dirty = true;
        }
        if (act_up && ctrl_selected > 0)
            ctrl_selected -= 1;
        if (act_down && ctrl_selected < 14)
            ctrl_selected += 1;
        if (act_page_up)
        {
            ctrl_selected -= 6;
            if (ctrl_selected < 0) ctrl_selected = 0;
        }
        if (act_page_down)
        {
            ctrl_selected += 6;
            if (ctrl_selected > 14) ctrl_selected = 14;
        }

        if (!gameMenu->joystick->g_joysticks[ctrl_port] && (act_disable_all || act_reload || act_accept))
        {
            sub_status_msg = AdvText("disconnected");
            g_overlay_dirty = true;
        }
        else if (act_disable_all && ctrl_selected < 12)
        {
            const int target_retro = kRemapButtons[ctrl_selected];
            inputs.rapidFire[ctrl_port][target_retro] = !inputs.rapidFire[ctrl_port][target_retro];
            sub_status_msg.clear();
            g_overlay_dirty = true;
        }
        else if (act_reload)
        {
            sub_status_msg = gameMenu->joystick->saveButtonsRetroGame().empty()
                    ? AdvText("failed") : TText(OK_CTRL_SAVED_GAME);
            g_overlay_dirty = true;
        }
        else if (act_accept)
        {
            if (ctrl_selected < 12)
            {
                ctrl_waiting = true;
                sub_status_msg.clear();
                for (int b = 0; b < MAX_SDL_BUTTONS; ++b) inputs.btn_pressed[ctrl_port][b] = false;
                g_overlay_dirty = true;
            }
            else if (ctrl_selected == 12)
            {
                sub_status_msg = gameMenu->joystick->saveButtonsRetroGame().empty()
                    ? AdvText("failed") : TText(OK_CTRL_SAVED_GAME);
                g_overlay_dirty = true;
            }
            else if (ctrl_selected == 13)
            {
                sub_status_msg = gameMenu->joystick->saveButtonsRetroCore().empty()
                    ? AdvText("failed") : TText(OK_CTRL_SAVED_CORE);
                g_overlay_dirty = true;
            }
            else if (ctrl_selected == 14)
            {
                gameMenu->joystick->resetPlayer(ctrl_port);
                sub_status_msg = TText(OK_CTRL_RESET_DONE);
                g_overlay_dirty = true;
            }
        }
    }
    else if (mode == MODE_CONTROLLER_GUIDE)
    {
        if (act_accept)
        {
            mode = MODE_OPTIONS;
            g_overlay_dirty = true;
        }
    }
    else if (mode == MODE_CHEATS)
    {
        CheatManager* cm = CheatManager::instance();
        std::vector<Cheat>& cheats = cm->list();
        if (act_reload || (cheats.empty() && act_accept))
        {
            liangjhReloadCheats();
            cheat_selected = 0;
            g_overlay_dirty = true;
        }
        else if (!cheats.empty())
        {
            if (act_disable_all)
            {
                cm->disableAll();
                g_overlay_dirty = true;
            }
            else
            {
                if (act_up && cheat_selected > 0)
                    cheat_selected -= 1;
                if (act_down && cheat_selected + 1 < (int)cheats.size())
                    cheat_selected += 1;
                if (act_page_up)
                {
                    cheat_selected -= 5;
                    if (cheat_selected < 0) cheat_selected = 0;
                }
                if (act_page_down)
                {
                    cheat_selected += 5;
                    if (cheat_selected >= (int)cheats.size())
                        cheat_selected = (int)cheats.size() - 1;
                }
                if (act_accept)
                {
                    cheats[cheat_selected].enabled = !cheats[cheat_selected].enabled;
                    cm->applyToCore();
                    g_overlay_dirty = true;
                }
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
                    previews.clear();
                    g_text_cache.clear();
                    ResetDirRepeaters();
                    g_overlay_dirty = true;
                    g_last_render_state.valid = false;
                    mode = MODE_MAIN;
                    liangjhReturnToFrontend();
                    return true;
            }
        }
    }

    /* 仅在画面状态实际变化时重绘叠加层，静止帧直接跳过所有 CPU 绘图与文字光栅化。 */
    OverlayRenderState cur_state;
    cur_state.valid = true;
    cur_state.surface = surface;
    cur_state.surface_pixels = surface->pixels;
    cur_state.surface_w = surface->w;
    cur_state.surface_h = surface->h;
    cur_state.bg_screenshot = gameMenu->bg_screenshot;
    cur_state.mode = mode;
    cur_state.selected = selected;
    cur_state.slot_selected = slot_selected;
    cur_state.opt_selected = opt_selected;
    cur_state.cheat_selected = cheat_selected;
    cur_state.disc_selected = disc_selected;
    cur_state.psx_selected = psx_selected;
    cur_state.ctrl_selected = ctrl_selected;
    cur_state.ctrl_waiting = ctrl_waiting;
    cur_state.status_msg = sub_status_msg;
    {
        Uint32 sh = 2166136261u;
        for (int i = 0; i < 12; ++i)
        {
            int rid = kRemapButtons[i];
            sh ^= (Uint32)(inputs.mapperCore.getSdlBtn(ctrl_port, rid) + 2);
            sh *= 16777619u;
            sh ^= (Uint32)(inputs.mapperCore.getSdlAxis(ctrl_port, rid) + 2);
            sh *= 16777619u;
            sh ^= inputs.rapidFire[ctrl_port][rid] ? 1u : 0u;
            sh *= 16777619u;
        }
        if (liangjhIsPsxCore() && gameMenu->getCfgLoader() != NULL)
        {
            for (int i = 0; i < PSX_SAVE_GAME; ++i)
            {
                std::map<std::string, std::unique_ptr<cfg::t_emu_props> >::iterator it =
                    gameMenu->getCfgLoader()->startupLibretroParams.find(kPsxOptionKeys[i]);
                if (it != gameMenu->getCfgLoader()->startupLibretroParams.end())
                {
                    sh ^= (Uint32)(it->second->selected + 1);
                    sh *= 16777619u;
                }
            }
        }
        sh ^= (Uint32)(g_video_dirty ? 0x5Au : 0xA5u);
        sh *= 16777619u;
        cur_state.sub_state_hash = sh;
    }
    cur_state.confirm_overwrite = confirm_overwrite;
    cur_state.button_count = button_count;
    cur_state.ratio = (gameMenu->current_ratio != NULL) ? *gameMenu->current_ratio : RATIO_4_3;
    cur_state.shader = (gameMenu->current_shader != NULL) ? *gameMenu->current_shader : 0;
    cur_state.disc_cur = disc_cur;
    cur_state.disc_total = disc_total;
    {
        CheatManager* cm = CheatManager::instance();
        std::vector<Cheat>& cheats = cm->list();
        cur_state.cheat_count = cheats.size();
        cur_state.cheat_skipped = cm->skippedCount();
        Uint32 hash = 2166136261u;
        for (std::size_t i = 0; i < cheats.size(); ++i)
        {
            hash ^= cheats[i].enabled ? 1u : 0u;
            hash *= 16777619u;
        }
        cur_state.cheat_enabled_hash = hash;
    }
    cur_state.lang = g_overlay_loaded_lang;

    if (!g_overlay_dirty && !g_liangjhCaptureOverlay && cur_state.equals(g_last_render_state))
        return true;

    /* 背景：clonarPantalla 已完成一次性压暗，这里直接拷贝不再逐帧软件混合全屏阴影；否则用暖白底。 */
    if (gameMenu->bg_screenshot != NULL)
    {
        SDL_BlitSurface(gameMenu->bg_screenshot, NULL, surface, NULL);
    }
    else
    {
        SDL_FillRect(surface, NULL, SDL_MapRGBA(surface->format, 0xE6, 0xE3, 0xDC, 255));
    }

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
        DrawOptionsPanel(surface, gameMenu, opt_selected, sub_status_msg, g_video_dirty,
                         text_color, muted_color, green_color);
    }
    else if (mode == MODE_ADVANCED || mode == MODE_CORE || mode == MODE_CHORDS)
    {
        DrawAdvanced(surface, gameMenu, mode, sub_status_msg, text_color, muted_color, green_color);
    }
    else if (mode == MODE_PSX_OPTIONS)
    {
        DrawPsxOptionsPanel(surface, gameMenu, psx_selected, sub_status_msg,
                            text_color, muted_color, green_color);
    }
    else if (mode == MODE_CONTROLS)
    {
        DrawControlsPanel(surface, gameMenu, ctrl_selected, ctrl_waiting, sub_status_msg,
                          text_color, muted_color, green_color);
    }
    else if (mode == MODE_CHEATS)
    {
        DrawCheatsPanel(surface, cheat_selected,
                        text_color, muted_color, green_color);
    }
    else if (mode == MODE_CONTROLLER_GUIDE)
    {
        DrawControllerGuidePanel(surface, text_color, muted_color);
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
            TTF_Font* big_font = Fonts::getFont(Fonts::FONTBIG);
            SDL_Surface* label_surf = g_text_cache.get(big_font, btn_text, text_color);
            if (label_surf != NULL && label_surf->w > btn_w - 14 && Fonts::getFont(Fonts::FONTSMALL) != NULL)
                label_surf = g_text_cache.get(Fonts::getFont(Fonts::FONTSMALL), btn_text, text_color);
            if (label_surf != NULL)
                BlitCachedText(surface, label_surf,
                               bx + (btn_w - label_surf->w) / 2,
                               kButtonY + (kButtonH - label_surf->h) / 2);
        }

        DrawTextCenteredInBox(surface, Fonts::getFont(Fonts::FONTSMALL),
                              TText(OK_SLOT_HINT),
                              surface->w / 2, kPanelY + kPanelH - 22, muted_color);
    }

    g_last_render_state = cur_state;
    g_overlay_dirty = false;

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
