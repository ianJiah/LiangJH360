// Preserve sidebar order and SystemKey values independently.
#ifdef LJ_PLATFORM
LJ_PLATFORM(SYS_NES,    "nes",    "core_nes", "|.nes|.zip|",    "assets\\ui\\platform_nes.png",    "红白机", "NES",   "红白机 · FC / NES",            "Famicom · NES")
LJ_PLATFORM(SYS_SEGA,   "md",     "core_sega", "|.md|.bin|.gen|.smd|.zip|",   "assets\\ui\\platform_md.png",     "世嘉",   "SEGA",  "世嘉 MD · Mega Drive",         "SEGA Mega Drive")
LJ_PLATFORM(SYS_GBA,    "gba",    "core_gba", "|.gba|.zip|",    "assets\\ui\\platform_gba.png",    "GBA",    "GBA",   "GBA 掌机 · Game Boy Advance", "Game Boy Advance")
LJ_PLATFORM(SYS_SNES,   "snes",   "core_snes", "|.sfc|.smc|.fig|.swc|.zip|",   "assets\\ui\\platform_snes.png",   "超任",   "SFC",   "超级任天堂 · SFC / SNES",     "Super Famicom · SNES")
LJ_PLATFORM(SYS_ARCADE, "arcade", "core_arcade", "|.zip|", "assets\\ui\\platform_arcade.png", "FBNeo",  "FBNeo", "街机 · FBNeo",                "Arcade · FBNeo")
LJ_PLATFORM(SYS_FBA,    "fba",    "core_fba", "|.zip|",    "assets\\ui\\platform_fba.png",    "FBA",    "FBA",   "街机 · FinalBurn Alpha",      "Arcade · FinalBurn Alpha")
LJ_PLATFORM(SYS_MAME,   "mame",   "core_mame", "|.zip|",   "assets\\ui\\platform_mame.png",   "MAME",   "MAME",  "街机 · MAME 2003-Plus",       "Arcade · MAME 2003-Plus")
LJ_PLATFORM(SYS_PSX,    "psx",    "core_psx", "|.chd|.m3u|.pbp|.cue|",    "assets\\ui\\platform_psx.png",    "PS1",    "PS1",   "PS1 · PlayStation",           "PlayStation · PS1")
LJ_PLATFORM(SYS_GB,     "gb",     "core_gba", "|.gb|.zip|",    "assets\\ui\\platform_gb.png",     "GB",     "GB",    "GB 掌机 · Game Boy",          "Game Boy")
LJ_PLATFORM(SYS_GBC,    "gbc",    "core_gba", "|.gbc|.zip|",    "assets\\ui\\platform_gbc.png",    "GBC",    "GBC",   "GBC 掌机 · Game Boy Color",   "Game Boy Color")
LJ_PLATFORM(SYS_NGP,    "ngp",    "core_ngp", "|.ngp|.ngc|.ngpc|.npc|",    "assets\\ui\\platform_ngp.png",    "NGP",    "NGP",   "NGP / NGPC 掌机",             "Neo Geo Pocket / Color")
LJ_PLATFORM(SYS_N64,    "n64",    "core_n64", "|.z64|.v64|.n64|",    "assets\\ui\\platform_n64.png",    "N64",    "N64",   "任天堂 64",                   "Nintendo 64")
LJ_PLATFORM(SYS_SMS,    "sms",    "core_sega", "|.sms|.zip|",             "assets\\ui\\platform_sms.png",    "SMS",     "SMS",     "Master System",  "Master System")
LJ_PLATFORM(SYS_GG,     "gg",     "core_sega", "|.gg|.zip|",              "assets\\ui\\platform_gg.png",     "GG",      "GG",      "Game Gear",      "Game Gear")
LJ_PLATFORM(SYS_SG1000, "sg1000", "core_sega", "|.sg|.zip|",              "assets\\ui\\platform_sg1000.png", "SG-1000", "SG-1000", "SG-1000",        "SG-1000")
LJ_PLATFORM(SYS_SEGACD, "segacd", "core_sega", "|.cue|.chd|.m3u|",        "assets\\ui\\platform_segacd.png", "Sega CD", "Sega CD", "Sega CD",        "Sega CD")
LJ_PLATFORM(SYS_PCE,    "pce",    "core_pce",  "|.pce|",                  "assets\\ui\\platform_pce.png",    "PCE",     "PCE",     "PC Engine",      "PC Engine")
LJ_PLATFORM(SYS_SGX,    "sgx",    "core_pce",  "|.sgx|",                  "assets\\ui\\platform_sgx.png",    "SGX",     "SGX",     "SuperGrafx",     "SuperGrafx")
LJ_PLATFORM(SYS_PCECD,  "pcecd",  "core_pce",  "|.cue|.chd|.m3u|",        "assets\\ui\\platform_pcecd.png",  "PCE CD",  "PCE CD",  "PC Engine CD",   "PC Engine CD")
#endif

#ifdef LJ_CORE
// key, runner configuration, library project and solution root relative to third_party/libretro
LJ_CORE(nes, Release_Nestopia, "nestopia/nestopia/nestopia.vcxproj", "nestopia")
LJ_CORE(sega, Release, "genesis-plus-gx/Genesis-Plus-GX/Genesis-Plus-GX.vcxproj", "genesis-plus-gx")
LJ_CORE(gba, Release_mgba, "mgba/src/platform/xbox360/mgba/mgba.vcxproj", "mgba/src/platform/xbox360")
LJ_CORE(snes, Release_Snes9x_latest, "snes9x/snes9x/snes9x.vcxproj", "snes9x")
LJ_CORE(arcade, Release_finalburn, "FBNeo/projectfiles/visualstudio-2010-libretro-360/fba_vs2010_libretro_360.vcxproj", "FBNeo/projectfiles/visualstudio-2010-libretro-360")
LJ_CORE(fba, Release_fbanext, "fbanext/projectfiles/visualstudio-2010-libretro-360/fba_vs2010_libretro_360.vcxproj", "fbanext/projectfiles/visualstudio-2010-libretro-360")
LJ_CORE(mame, Release_mame, "mame-2003-plus/mame2003_plus_libretro.vcxproj", "mame-2003-plus")
LJ_CORE(psx, Release_pcsxr_360, "pcsxr-360/360/Xdk/pcsxr/pcsxr.vcxproj", "pcsxr-360/360/Xdk/pcsxr")
LJ_CORE(ngp, Release_beetle_ngp, "beetle-ngp-libretro/beetle-ngp-libretro.vcxproj", "beetle-ngp-libretro")
LJ_CORE(n64, Release_xbox64, "xbox64/360/Xdk/xbox64/xbox64.vcxproj", "xbox64/360/Xdk/xbox64")
LJ_CORE(pce, Release_beetle_pce, "beetle-pce/beetle-pce-libretro/beetle-pce-libretro.vcxproj", "beetle-pce")
#endif
