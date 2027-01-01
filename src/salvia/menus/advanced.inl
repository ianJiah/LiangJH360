/* Included inside quickoverlay's anonymous namespace. */
static std::string AdvText(const char* key)
{
    std::string val = LocaleManager::Instance().Get(std::string("overlay.adv.") + key);
    if (!val.empty() && val[0] != '[') return val;
    static const struct { const char* k; const char* en; } kFallback[] = {
        {"title", "Advanced Settings"},
        {"scale", "Integer scaling"},
        {"speed", "Fast forward"},
        {"fps", "Show FPS"},
        {"core", "Core options"},
        {"keys", "Hotkeys"},
        {"off", "Off"},
        {"on", "On"},
        {"fit", "Round down"},
        {"fill", "Round up"},
        {"save", "Save state"},
        {"load", "Load state"},
        {"aspect", "Aspect ratio"},
        {"filter", "Filter"},
        {"up", "Next slot"},
        {"down", "Previous slot"},
        {"exit", "Exit game"},
        {"menu", "Open menu"},
        {"keyboard", "Virtual keyboard"},
        {"fast", "Toggle fast forward"},
        {"reset", "Restore default hotkeys"},
        {"savegame", "Save for this game"},
        {"savecore", "Save as core defaults"},
        {"saved", "Saved"},
        {"failed", "Save failed. Check write access."},
        {"restart", "Some options require saving and restarting."},
        {"empty", "No options reported by this core"},
        {"swap", "Left/Right Swap    LB/RB Page    B Back"},
        {"hint", "Left/Right Adjust    A Select    LB/RB Page    B Back"},
        {"disconnected", "Connect the selected player's controller first"}
    };
    for (std::size_t i = 0; i < sizeof(kFallback) / sizeof(kFallback[0]); ++i)
        if (strcmp(kFallback[i].k, key) == 0) return kFallback[i].en;
    return key;
}

// The file stores logical controls, independent of SDL's platform button order.
// Swapping chords keeps menu and exit reachable even with no keyboard.
static const int kActions[] = {HK_SAVESTATE, HK_LOADSTATE, HK_RATIO, HK_SHADER,
    HK_SLOT_UP, HK_SLOT_DOWN, HK_EXIT_GAME, HK_VIEW_MENU, HK_ONSCREEN_KEYB, HK_FAST_FORWARD};
static const int kButtons[] = {JOY_BUTTON_L, JOY_BUTTON_R, JOY_BUTTON_A, JOY_BUTTON_B,
    -1, -1, JOY_BUTTON_START, JOY_BUTTON_Y, JOY_BUTTON_X, JOY_BUTTON_R3};
static const char* kButtonNames[] = {"LB","RB","A","B","Up","Down","Start","Y","X","R3"};
static const char* kActionNames[] = {"save","load","aspect","filter","up","down","exit","menu","keyboard","fast"};
static const int kChordCount = sizeof(kActions) / sizeof(kActions[0]);
static int chord[kChordCount] = {0,1,2,3,4,5,6,7,8,9};
static int advRow = 0;
static std::vector<std::string> optionKeys;

static void ApplyChords(GameMenu* menu)
{
    t_joy_mapper& mapper = menu->joystick->inputs.mapperHotkeys;
    for (int i = 0; i < HK_MAX; ++i) {
        mapper.setBtnFromSdl(0, -1, i);
        mapper.setHatFromSdl(0, -1, i);
    }
    mapper.setBtnFromSdl(0, sdlBtnOf(JOY_BUTTON_SELECT), HK_MODIFIER);
    for (int i = 0; i < kChordCount; ++i) {
        int b = chord[i];
        if (kButtons[b] < 0)
            mapper.setHatFromSdl(0, b == 4 ? SDL_HAT_UP : SDL_HAT_DOWN, kActions[i]);
        else mapper.setBtnFromSdl(0, sdlBtnOf(kButtons[b]), kActions[i]);
    }
}

static std::string AdvancedPath()
{
    return CoreIdentity::ResolveWritableDataDir(Constant::getAppDir()) + Constant::getFileSep() + "advanced.cfg";
}

static void ApplyScale(GameMenu* menu, int scale)
{
    ConfigEmu* emu = menu->getCfgLoader()->getCfgEmu();
    if (emu) emu->integerScale = emu->scaleIntMode = 0;
    *menu->current_integer_scale = scale > 0;
    *menu->current_integer_scale_type = scale > 0 ? scale - 1 : 0;
}
static int ScaleIndex(GameMenu* menu)
{
    int n = *menu->current_integer_scale_type;
    return *menu->current_integer_scale && n >= 0 && n < TOTAL_INT_SCALE ? n + 1 : 0;
}
static bool SaveAdvanced(GameMenu* menu)
{
    FILE* f = fopen(AdvancedPath().c_str(), "wb");
    if (!f) return false;
    bool ok = fprintf(f, "V1 %d %d %d", ScaleIndex(menu),
        CfgLoader::configMain[cfg::fastForwardMult].valueInt,
        CfgLoader::configMain[cfg::showFps].valueBool ? 1 : 0) > 0;
    for (int i = 0; i < kChordCount; ++i)
        if (fprintf(f, " %d", chord[i]) < 0) ok = false;
    return fclose(f) == 0 && ok;
}
static void LoadAdvanced(GameMenu* menu)
{
    FILE* f = fopen(AdvancedPath().c_str(), "rb");
    if (!f) return;
    int scale, speed, fps, order[kChordCount];
    bool used[kChordCount] = {false};
    bool ok = fscanf(f, "V1 %d %d %d", &scale, &speed, &fps) == 3 &&
        scale >= 0 && scale <= TOTAL_INT_SCALE && speed >= 10 && speed <= 100 && (fps == 0 || fps == 1);
    for (int i = 0; ok && i < kChordCount; ++i) {
        ok = fscanf(f, "%d", &order[i]) == 1 && order[i] >= 0 && order[i] < kChordCount && !used[order[i]];
        if (ok) used[order[i]] = true;
    }
    fclose(f);
    if (!ok) return;
    memcpy(chord, order, sizeof(chord));
    ApplyChords(menu);
    ApplyScale(menu, scale);
    CfgLoader::configMain[cfg::fastForwardMult].valueInt = speed;
    CfgLoader::configMain[cfg::showFps].valueBool = fps != 0;
}

static void GatherOptions(CfgLoader* loader)
{
    optionKeys.clear();
    for (auto it = loader->startupLibretroParams.begin(); it != loader->startupLibretroParams.end(); ++it)
        if (it->second && !it->second->values.empty()) optionKeys.push_back(it->first);
}
static int AdvancedCount(int mode)
{
    if (mode == MODE_CORE) return (int)optionKeys.size() + 2;
    return mode == MODE_CHORDS ? kChordCount + 1 : 5;
}
static void ChangeAdvanced(GameMenu* menu, int& mode, int delta, bool accept, std::string& msg)
{
    CfgLoader* loader = menu->getCfgLoader();
    msg.clear();
    if (mode == MODE_CORE) {
        if (advRow < (int)optionKeys.size()) {
            if (StepCoreOpt(loader, optionKeys[advRow].c_str(), delta)) {
                liangjhNotifyCoreOptionsChanged(menu);
                msg = AdvText("restart");
            }
        } else if (accept && !optionKeys.empty()) {
            const bool game = advRow == (int)optionKeys.size();
            const char* path = liangjhCurrentRomPath();
            bool ok = game ? (path && *path && BIOS_ONLY != path && !loader->saveGameCoreParams(path).empty())
                           : !loader->saveCoreParams().empty();
            msg = AdvText(ok ? "saved" : "failed");
        }
        return;
    }
    if (mode == MODE_CHORDS) {
        if (advRow == kChordCount) {
            if (!accept) return;
            for (int i = 0; i < kChordCount; ++i) chord[i] = i;
        } else {
            int target = (chord[advRow] + delta + kChordCount) % kChordCount;
            for (int i = 0; i < kChordCount; ++i)
                if (chord[i] == target) { std::swap(chord[i], chord[advRow]); break; }
        }
        ApplyChords(menu);
    } else if (advRow == 0) {
        ApplyScale(menu, (ScaleIndex(menu) + delta + TOTAL_INT_SCALE + 1) % (TOTAL_INT_SCALE + 1));
        menu->checkDisplayOptions();
    } else if (advRow == 1) {
        int& speed = CfgLoader::configMain[cfg::fastForwardMult].valueInt;
        speed += delta * 10;
        if (speed < 20) speed = 50;
        if (speed > 50) speed = 20;
    } else if (advRow == 2) {
        bool& fps = CfgLoader::configMain[cfg::showFps].valueBool;
        fps = !fps;
    } else {
        if (!accept) return;
        mode = advRow == 3 ? MODE_CORE : MODE_CHORDS;
        if (mode == MODE_CORE) GatherOptions(loader);
        advRow = 0;
        return;
    }
    msg = AdvText(SaveAdvanced(menu) ? "saved" : "failed");
}

static void DrawAdvanced(SDL_Surface* surface, GameMenu* menu, int mode, const std::string& msg,
                         SDL_Color ink, SDL_Color muted, SDL_Color green)
{
    int count = AdvancedCount(mode);
    const char* title = mode == MODE_CORE ? "core" : mode == MODE_CHORDS ? "keys" : "title";
    DrawTopPill(surface, AdvText(title).c_str(), ink);
    TTF_Font* font = Fonts::getFont(Fonts::FONTSMALL);
    DrawRoundedCard(surface, 110, 110, 1060, 526, 20, 247,246,242,true);
    const int first = advRow / 7 * 7;
    for (int i = first; i < count && i < first + 7; ++i) {
        std::string label, value;
        if (mode == MODE_CHORDS) {
            if (i == kChordCount) label = AdvText("reset");
            else {
                label = AdvText(kActionNames[i]);
                value = std::string("Back + ") + kButtonNames[chord[i]];
            }
        } else if (mode == MODE_CORE) {
            if (i >= (int)optionKeys.size())
                label = AdvText(i == (int)optionKeys.size() ? "savegame" : "savecore");
            else {
                const std::string& key = optionKeys[i];
                auto it = menu->getCfgLoader()->startupLibretroParams.find(key);
                if (it == menu->getCfgLoader()->startupLibretroParams.end()) continue;
                cfg::t_emu_props& entry = *it->second;
                label = entry.description.empty() ? key : entry.description;
                value = GetCoreOptRawValue(menu->getCfgLoader(), key.c_str());
                if (entry.selected >= 0 && entry.selected < (int)entry.labels.size() && !entry.labels[entry.selected].empty())
                    value = entry.labels[entry.selected];
            }
        } else {
            const char* names[] = {"scale","speed","fps","core","keys"};
            label = AdvText(names[i]);
            if (i == 0) {
                int n = ScaleIndex(menu);
                value = n > 2 ? Constant::intToString(n-2) + "x" : AdvText(n == 0 ? "off" : n == 1 ? "fit" : "fill");
            } else if (i == 1) value = Constant::intToString(CfgLoader::configMain[cfg::fastForwardMult].valueInt / 10) + "x";
            else if (i == 2) value = AdvText(CfgLoader::configMain[cfg::showFps].valueBool ? "on" : "off");
            else value = ">";
        }
        int y = 132 + (i-first) * 62;
        bool sel = i == advRow;
        DrawRoundedCard(surface, 136,y,1008,52,12,sel?255:239,sel?255:236,sel?255:230,sel);
        if (sel) DrawFocusOutline(surface,136,y,1008,52,12);
        DrawTextLeftVCenter(surface,font,TruncateUtf8ToWidth(font,label,630).c_str(),156,y+26,ink);
        DrawTextRightVCenter(surface,font,TruncateUtf8ToWidth(font,value,326).c_str(),1124,y+26,sel?green:muted);
    }
    std::string hint = msg.empty() ? AdvText(mode == MODE_CHORDS ? "swap" : "hint") : msg;
    if (mode == MODE_CORE && optionKeys.empty()) hint = AdvText("empty");
    hint += "    " + Constant::intToString(advRow+1) + "/" + Constant::intToString(count);
    DrawTextCenteredInBox(surface,font,hint.c_str(),640,597,muted);
}
