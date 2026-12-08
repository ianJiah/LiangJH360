#include "quickoverlay.h"

#include <menus/gamemenu.h>
#include <io/joystick.h>
#include <io/statesram.h>
#include <const/constant.h>
#include <font/fonts.h>

#include <SDL.h>
#include <SDL_image.h>

#include <stdio.h>
#include <string>
#include <string.h>

bool g_liangjhCaptureOverlay = false;
bool g_liangjhSlotTest = false;

namespace
{
const int kButtonCount = 5;
const int kPanelX = 80;
const int kPanelY = 470;
const int kPanelW = 1120;
const int kPanelH = 220;
const int kButtonY = 520;
const int kButtonW = 200;
const int kButtonH = 110;
const int kButtonGap = 30;

void FillRect(SDL_Surface* surface, int x, int y, int w, int h, Uint32 color)
{
    SDL_Rect rect;
    rect.x = x;
    rect.y = y;
    rect.w = w;
    rect.h = h;
    SDL_FillRect(surface, &rect, color);
}

void DrawBorder(SDL_Surface* surface, int x, int y, int w, int h, Uint32 color, int thickness)
{
    FillRect(surface, x, y, w, thickness, color);
    FillRect(surface, x, y + h - thickness, w, thickness, color);
    FillRect(surface, x, y, thickness, h, color);
    FillRect(surface, x + w - thickness, y, thickness, h, color);
}

void DrawTextCentered(SDL_Surface* surface, TTF_Font* font, const char* text,
                      int center_x, int center_y, SDL_Color color)
{
    Fonts::drawTextCentTransparent(surface, font, text,
                                   center_x - surface->w / 2,
                                   center_y - surface->h / 2,
                                   true, true, color, -1);
}

const char* LabelZh(int index)
{
    static const char* labels[5] = {
        "\xE7\xBB\xA7\xE7\xBB\xAD\xE6\xB8\xB8\xE6\x88\x8F",
        "\xE4\xBF\x9D\xE5\xAD\x98\xE8\xBF\x9B\xE5\xBA\xA6",
        "\xE8\xAF\xBB\xE5\x8F\x96\xE8\xBF\x9B\xE5\xBA\xA6",
        "\xE7\x94\xBB\xE9\x9D\xA2\xE4\xB8\x8E\xE8\xBE\x85\xE5\x8A\xA9",
        "\xE6\x8D\xA2\xE4\xB8\xAA\xE6\xB8\xB8\xE6\x88\x8F"
    };
    return labels[index];
}

const char* LabelEn(int index)
{
    static const char* labels[5] = { "Resume", "Save State", "Load State", "Video & Options", "Change Game" };
    return labels[index];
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

/* Draw the 3 savestate slots, including their PNG thumbnails when present. */
void DrawSlotSelector(SDL_Surface* surface, GameMenu* gameMenu, int mode, int selected,
                      bool zh, SDL_Color text_color, Uint32 white, Uint32 button_bg,
                      Uint32 border_green, Uint32 border_gray)
{
    Fonts::drawTextCentTransparent(surface, Fonts::getFont(Fonts::FONTBIG),
                                   zh ? "\xE9\x80\x89\xE6\x8B\xA9\xE5\xAD\x98\xE6\xA1\xA3\xE4\xBD\x8D"
                                      : "SELECT SAVE SLOT",
                                   0, 70, true, false, text_color, -1);

    FillRect(surface, kPanelX, kPanelY, kPanelW, 250, white);
    FillRect(surface, kPanelX, kPanelY, kPanelW, 4,
             SDL_MapRGB(surface->format, 0xDD, 0xDD, 0xDD));

    const int card_w = 300;
    const int card_h = 180;
    const int card_y = 500;
    for (int slot = 0; slot < 3; ++slot)
    {
        int card_x = 130 + slot * 340;
        FillRect(surface, card_x, card_y, card_w, card_h,
                 (slot == selected) ? white : button_bg);
        DrawBorder(surface, card_x, card_y, card_w, card_h,
                   (slot == selected) ? border_green : border_gray,
                   (slot == selected) ? 4 : 2);

        SDL_Rect thumb_rect;
        thumb_rect.x = card_x + 12;
        thumb_rect.y = card_y + 12;
        thumb_rect.w = card_w - 24;
        thumb_rect.h = 108;

        std::string image_path = SlotStatePath(slot) + STATE_IMG_EXT;
        SDL_Surface* thumb = IMG_Load(image_path.c_str());
        if (thumb != NULL)
        {
            SDL_SoftStretch(thumb, NULL, surface, &thumb_rect);
            SDL_FreeSurface(thumb);
        }
        else
        {
            FillRect(surface, thumb_rect.x, thumb_rect.y, thumb_rect.w, thumb_rect.h,
                     SDL_MapRGB(surface->format, 0xD9, 0xD9, 0xD9));
            DrawTextCentered(surface, Fonts::getFont(Fonts::FONTSMALL),
                             zh ? "\xE6\x97\xA0\xE7\xBC\xA9\xE7\x95\xA5\xE5\x9B\xBE"
                                : "NO PREVIEW",
                             card_x + card_w / 2, thumb_rect.y + thumb_rect.h / 2,
                             text_color);
        }

        char slot_label[32];
        sprintf(slot_label, "%s %d", zh ? "\xE6\xA7\xBD\xE4\xBD\x8D" : "SLOT", slot + 1);
        DrawTextCentered(surface, Fonts::getFont(Fonts::FONTBIG), slot_label,
                         card_x + card_w / 2, card_y + card_h - 30, text_color);
    }

    Fonts::drawTextCentTransparent(surface, Fonts::getFont(Fonts::FONTSMALL),
                                   zh ? "A \xE7\xA1\xAE\xE5\xAE\x9A    B \xE8\xBF\x94\xE5\x9B\x9E"
                                      : "A Select    B Back",
                                   0, 300, true, false, text_color, -1);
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
    static int slot_mode = 0; /* 0=main menu, 1=save slot, 2=load slot */
    static int slot_selected = 0;

    if (g_liangjhSlotTest)
    {
        slot_mode = 1;
        g_liangjhSlotTest = false;
    }

    t_joy_state& inputs = gameMenu->joystick->inputs;

    /* PC 键盘：Esc 关闭悬浮菜单/槽位选择（与 B 键等效）。 */
    if (inputs.keyboard_state[RETROK_ESCAPE].keyjoydown)
    {
        inputs.keyboard_state[RETROK_ESCAPE].keyjoydown = false;
        if (slot_mode != 0)
        {
            slot_mode = 0;
            return true;
        }
        gameMenu->clearOverlay();
        gameMenu->setEmuStatus(EMU_STARTED);
        return true;
    }

    if (inputs.getAnyReleased(0, JOY_BUTTON_B) || inputs.getAnyReleased(0, JOY_BUTTON_SELECT))
    {
        if (slot_mode != 0)
        {
            slot_mode = 0;
            return true;
        }
        gameMenu->clearOverlay();
        gameMenu->setEmuStatus(EMU_STARTED);
        return true;
    }

    if (slot_mode != 0)
    {
        if (inputs.getAnyReleased(0, JOY_BUTTON_LEFT))
            slot_selected = (slot_selected + 2) % 3;
        if (inputs.getAnyReleased(0, JOY_BUTTON_RIGHT))
            slot_selected = (slot_selected + 1) % 3;

        if (inputs.getAnyReleased(0, JOY_BUTTON_A))
        {
            gameMenu->statesSram.saveContext.g_currentSlot = slot_selected;
            if (slot_mode == 1)
            {
                gameMenu->statesSram.saveContext.action_postponed.cycles = 1;
                gameMenu->statesSram.saveContext.action_postponed.action = SAVE_STATE;
            }
            else
            {
                gameMenu->statesSram.loadState();
            }
            slot_mode = 0;
            gameMenu->clearOverlay();
            gameMenu->setEmuStatus(EMU_STARTED);
            return true;
        }
    }
    else
    {
        if (inputs.getAnyReleased(0, JOY_BUTTON_LEFT))
            selected = (selected + kButtonCount - 1) % kButtonCount;
        if (inputs.getAnyReleased(0, JOY_BUTTON_RIGHT))
            selected = (selected + 1) % kButtonCount;

        if (inputs.getAnyReleased(0, JOY_BUTTON_A))
        {
            switch (selected)
            {
                case 0: /* Resume */
                    gameMenu->clearOverlay();
                    gameMenu->setEmuStatus(EMU_STARTED);
                    return true;

                case 1: /* Open save-slot selector */
                    slot_mode = 1;
                    slot_selected = gameMenu->statesSram.saveContext.g_currentSlot;
                    break;

                case 2: /* Open load-slot selector */
                    slot_mode = 2;
                    slot_selected = gameMenu->statesSram.saveContext.g_currentSlot;
                    break;

                case 3: /* Video/options: reuse existing aspect hotkey */
                    gameMenu->processHotkeys(HK_RATIO);
                    break;

                case 4: /* Change game: save SRAM then return to frontend */
                    liangjhReturnToFrontend();
                    return true;
            }
        }
    }

    /* Background: frozen frame when available, otherwise warm background. */
    if (gameMenu->bg_screenshot != NULL)
        SDL_BlitSurface(gameMenu->bg_screenshot, NULL, surface, NULL);
    else
        SDL_FillRect(surface, NULL, SDL_MapRGB(surface->format, 0xF7, 0xF6, 0xF2));

    const bool zh = (strncmp(liangjhLanguageCode(), "zh", 2) == 0);
    SDL_Color text_color = { 0x1A, 0x1A, 0x1A, 255 };
    Uint32 white = SDL_MapRGB(surface->format, 0xFF, 0xFF, 0xFF);
    Uint32 button_bg = SDL_MapRGB(surface->format, 0xEF, 0xEC, 0xE6);
    Uint32 border_green = SDL_MapRGB(surface->format, 0x10, 0x7C, 0x10);
    Uint32 border_gray = SDL_MapRGB(surface->format, 0x99, 0x99, 0x99);

    if (slot_mode != 0)
    {
        DrawSlotSelector(surface, gameMenu, slot_mode, slot_selected, zh, text_color,
                         white, button_bg, border_green, border_gray);
    }
    else
    {
        Fonts::drawTextCentTransparent(surface, Fonts::getFont(Fonts::FONTBIG),
                                       zh ? "\xE6\xB8\xB8\xE6\x88\x8F\xE6\x9A\x82\xE5\x81\x9C"
                                          : "GAME PAUSED",
                                       0, 70, true, false, text_color, -1);

        FillRect(surface, kPanelX, kPanelY, kPanelW, kPanelH, white);
        FillRect(surface, kPanelX, kPanelY, kPanelW, 4,
                 SDL_MapRGB(surface->format, 0xDD, 0xDD, 0xDD));

        for (int i = 0; i < kButtonCount; ++i)
        {
            int bx = kPanelX + 30 + i * (kButtonW + kButtonGap);
            FillRect(surface, bx, kButtonY, kButtonW, kButtonH,
                     (i == selected) ? white : button_bg);
            DrawBorder(surface, bx, kButtonY, kButtonW, kButtonH,
                       (i == selected) ? border_green : border_gray,
                       (i == selected) ? 4 : 2);

            const char* label = zh ? LabelZh(i) : LabelEn(i);
            DrawTextCentered(surface, Fonts::getFont(Fonts::FONTBIG), label,
                             bx + kButtonW / 2, kButtonY + kButtonH / 2, text_color);
        }

        Fonts::drawTextCentTransparent(surface, Fonts::getFont(Fonts::FONTSMALL),
                                       zh ? "A \xE7\xA1\xAE\xE5\xAE\x9A    B \xE8\xBF\x94\xE5\x9B\x9E"
                                          : "A Select    B Back",
                                       0, 300, true, false, text_color, -1);
    }

    if (g_liangjhCaptureOverlay)
    {
        SDL_SaveBMP(surface, "quick_overlay.bmp");
        g_liangjhCaptureOverlay = false;
    }

    return true;
}