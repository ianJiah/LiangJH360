#pragma once

#include "d3d9_canvas.h"
#include "gamepad_input.h"
#include "arcade_filter.h"
#include "launch_context.h"
#include "offline_index.h"
#include "play_stats.h"
#include "rom_scanner.h"
#include "texture_lru_cache.h"
#include "ui_audio.h"

#include <set>
#include <map>
#include <string>
#include <vector>

struct DisplayCard
{
    std::string title;        /* UTF-8，索引标题或显示名 */
    std::string short_name;   /* 磁盘编码，用于封面/路径 */
    std::string display_name; /* UTF-8 短名，用于标题回退与中文关键字判断 */
    std::string full_path;
    std::string cover_key;
    SystemKey   sys;
    bool        folder;
    bool        has_rom;
    bool        has_save;
    bool        favorite;
    TextureInfo cover;  /* Borrowed from the cover LRU while this page is pinned. */
    bool        cover_checked;
    bool        cover_pending;
};

/*
 * 单个主机平台展示与运行规格描述表。
 * 统一绑定 RomScanner 机种、资源目录、核心名称与中英文标题，
 * 新增平台时只需追加静态配置行，无需在多个 switch/if 中同步散落修改。
 */
struct SystemPlatformSpec
{
    SystemKey   sys;       /* 对应的 RomScanner 机种枚举 */
    const char* sys_dir;   /* Roms\<sys_dir> 与 covers\<sys_dir> 子目录名 */
    const char* core_key;  /* 核心规范名（core_nes / core_sega / core_gba / core_snes） */
    const char* icon_path; /* 左侧分类栏独立图标资源路径（相对程序根目录） */
    const char* name_zh;   /* 左侧分类栏中文名称 */
    const char* name_en;   /* 左侧分类栏英文名称 */
    const char* header_zh; /* 顶部标题栏中文名称 */
    const char* header_en; /* 顶部标题栏英文名称 */
};

/*
 * 主海报墙：15% 左侧主机分类栏 + 85% 4x2 圆角卡片网格。
 * 数据来自 RomScanner 真实目录扫描 + OfflineIndex 中文索引匹配。
 */
class PosterWall
{
public:
    PosterWall();

    void Init(IDirect3DDevice9* device, int category = 0, int page = 0,
              int language = -1, const LaunchContext* resume = NULL);
    void Shutdown();
    void SetLanguage(int language);
    void SetCategory(int category);
    void SetPage(int page);
    void OpenSettings(bool open_guide = false);
    void OpenDetails(int tab = 0);
    void SetShapeProbe(bool enable) { shape_probe_ = enable; }
    bool IsShapeProbe() const { return shape_probe_; }
    void ApplyReturnContext(const LaunchContext& ctx);
    void Update(float delta_seconds, bool poll_input = true);
#ifndef _XBOX
    bool TestSidebar();
    bool TestLibrary();
    void ClickSearch(int x, int y, int width, int height);
    void ScrollSidebar(int steps, int client_x, int client_width);
#endif
    void Render(D3D9Canvas& canvas);

    bool NeedsRedraw() const { return dirty_; }
    void Invalidate() { dirty_ = true; }
    bool WantsExit() const { return exit_; }

    /* 供命令行自测使用：立即启动当前焦点游戏。 */
    void LaunchFocusedGame();

    /* 诊断输出（--dump-roms / --dump-cache）。 */
    void DumpRoms();
    void DumpCache();

    /* 开启诊断日志（--dump-launch / --input-log）。 */
    void SetDiagnostics(bool enable) { diagnostics_ = enable; }
    void SetInputLog(bool enable) { input_log_ = enable; }
    void SetHeadlessAudio(bool enable) { headless_audio_ = enable; }
    void SetAsyncCovers(bool enable) { async_covers_ = enable; }
    int  RecentCount() const { return (int)recent_games_.size(); }

    /* UTF-8 视觉宽度计算与按宽度安全截断（ASCII=55，宽字符=100）。 */
    static int MeasureTitleVisualWidth(const char* text);
    static std::string TruncateTitleByWidth(const std::string& text, int max_units);

private:
    struct DetailState {
        bool open;
        int tab, filter, page, latest, cheats;
        PlayStats stats;
        std::string maker, year, genre, subtitle, path, crc, core;
        DetailState() : open(false), tab(0), filter(0), page(0), latest(-1), cheats(0) {}
    } detail_;
    bool details_first_, prev_details_;
    void SelectGame();
    void LaunchDetails(bool fresh = false);
    void DetailAction(int action);
    void ClickDetails(int x, int y);
    void RenderDetails(D3D9Canvas& canvas);
    void ReadDetailStats(const DisplayCard& card, bool notify);
    void ReturnSummary(const LaunchContext& ctx);
    void LoadSaveSlots();
    const char* DetailAspect() const;
    IDirect3DTexture9* DetailCover(D3D9Canvas& canvas);
    enum { DT_PREV_TAB, DT_NEXT_TAB, DT_PREV_PAGE, DT_NEXT_PAGE, DT_SLOT_LEFT,
           DT_SLOT_RIGHT, DT_PLAY, DT_NEW_GAME, DT_FAV, DT_QUICK, DT_BACK };
    void ReloadCategory(int page = 0, int slot = 0, const char* path = NULL);
    void RefreshLibrary();
    const std::vector<RomEntry>& RootLibrary(SystemKey sys);
    bool BrowseZip(const RomEntry& zip, const std::string& prefix, const std::string& select);
    void LeaveZip();
    void RestoreZip(const std::string& path);
    const std::vector<RomEntry>& Library(SystemKey sys);
    void BuildPage();
    void SchedulePageCovers();
    void SubmitCoverWindow();
    void QueuePageCoverPrefetch(int target_page, std::vector<CoverRequest>& requests);
    void UpdateCovers();
    void LoadFavorites();
    bool SaveFavorites();
    void ToggleFavorite();
    void BuildFavorites();
    void LoadConfig();
    void SaveConfig();
    const char* CoreKeyForCategory(int category) const;
    struct StateDirectory {
        std::set<std::string> names;
        bool complete;
        StateDirectory() : complete(false) {}
    };
    void ResetStateIndex();
    std::vector<std::string> state_dirs_;
    mutable std::map<std::string, StateDirectory> state_index_;
    mutable unsigned state_scans_, state_probes_;
    std::string ResolveStateBase(const DisplayCard& card, bool direct = false) const;
    bool CardHasAnySave(const DisplayCard& card) const;
    void StepCategory(int delta);
    void MoveFocus(int dx, int dy);
    void PollInput();
    void HandleInput(const InputSnapshot& in, bool connected, unsigned long now);
    void TriggerLaunch(uint8_t auto_load_slot = 0xFF);
    void LaunchRom(SystemKey launch_sys, const std::string& launch_path, uint8_t auto_load_slot = 0xFF,
                   const RomEntry* member = NULL);

    struct ShaderPresetItem
    {
        std::string id;
        std::string label_zh;
        std::string label_en;
        bool operator<(const ShaderPresetItem& o) const { return id < o.id; }
    };
    struct SearchMatch
    {
        SystemKey   sys;
        std::string full_path;
        std::string zip_member;
        std::string short_name;
        std::string title;
        int         score;
    };
    static bool CompareSearchMatch(const SearchMatch& a, const SearchMatch& b)
    {
        return a.score > b.score;
    }
    void LoadShaderPresets();
    void SyncShaderIndex();
    const char* CurrentShaderLabel() const;
    void OpenSearchOverlay();
    void StepSearchScope(int delta);
    void ActivateSearchKey(int key_idx);
    void RebuildSearchResults();
    void LocateSearchMatch(const SearchMatch& chosen);
    void RenderSearchOverlay(D3D9Canvas& canvas);
    void RebuildVisibleCategories();
    int VisibleCategoryIndex(int cat) const;
    void ActivateSettingRow(int idx, int step);

    void RenderHeader(D3D9Canvas& canvas);
    void RenderSidebar(D3D9Canvas& canvas);
    void RenderCards(D3D9Canvas& canvas);
    void RenderHints(D3D9Canvas& canvas);
    void RenderToast(D3D9Canvas& canvas);
    void RenderSettings(D3D9Canvas& canvas);
    void RenderControllerGuide(D3D9Canvas& canvas);
    void EnsureGuideLocaleLoaded();
    const char* GuideText(const char* key, const char* fallback_zh, const char* fallback_en) const;
    void DrawGuideBadge(D3D9Canvas& canvas, float x, float y, float w, float h,
                        const char* label, D3DCOLOR bg_color, D3DCOLOR fg_color);
    void DrawGuideBtnIcon(D3D9Canvas& canvas, int btn_idx, float x, float y, float size,
                          const char* fallback_label, D3DCOLOR fallback_color);
    void RenderSavePanel(D3D9Canvas& canvas);
    void OpenSavePanel();
    void RenderExitConfirm(D3D9Canvas& canvas);
    void RenderShapeProbe(D3D9Canvas& canvas);

    const SystemPlatformSpec& Platform() const;
    const SystemPlatformSpec& PlatformAt(int category) const;
    const SystemPlatformSpec& PlatformForSys(SystemKey sys) const;
    int CategoryForSys(SystemKey sys) const;
    bool IsRecentCategory() const;
    void RecordRecent(SystemKey sys, const std::string& full_path);
    void BuildRecentRoms(std::vector<RomEntry>* out_roms,
                         std::vector<SystemKey>* out_systems);
    const DisplayCard& FocusedCard() const;
    const char* T(const char* zh, const char* en) const;

    std::string CoverBase(SystemKey sys, const std::string& short_name) const;

#ifndef _XBOX
    bool KeyDown(int virtual_key) const;
#endif

    int         category_;
    int         page_;
    int         focus_;
    int         page_count_;
    int         language_;   /* 0 = zh_CN, 1 = en_US */
    int         aspect_ratio_;      /* AspectRatioMode: 0=4:3, 1=铺满全屏, 2=16:9, 3=3:2 */
    int         scanlines_enabled_; /* 0 = 关, 1 = 开（兼容旧版 cfg） */
    std::string shader_id_;         /* 当前选中的 GPU 滤镜预设 ID */
    int         shader_idx_;        /* 在 shaders_ 列表中的索引 */
    std::vector<ShaderPresetItem> shaders_;
    int         ui_sound_enabled_;     /* 0 = 关, 1 = 开 */
    int         hide_empty_platforms_; /* 0 = 显示全部机种, 1 = 隐藏无游戏机种（默认） */
    std::vector<int> visible_categories_; /* 侧栏实际展示的分类索引表（机种 + 最近 + 收藏） */
    bool        search_open_;          /* 拼音/字母游戏搜索浮层 */
    int         search_scope_;      /* -1 = 全平台搜索, 0..kPlatformCount-1 = 指定平台 */
    bool        search_uppercase_;  /* false = 小写(默认), true = 大写 */
    bool        search_in_results_; /* false = 左侧键盘焦点, true = 右侧结果焦点 */
    int         search_kb_idx_;     /* 软键盘焦点 0..39（1-0 / QWERTY + 大小写/退格 / 底排 2 键） */
    int         search_res_idx_;    /* 搜索结果焦点 */
    std::string search_query_;      /* 当前搜索词（字母与数字） */
    std::vector<SearchMatch> search_results_;
#ifndef _XBOX
    bool        prev_search_keys_[37]; /* A-Z(0..25), 0-9(26..35), Backspace(36) */
#endif
    int         sidebar_sel_;       /* -1 搜索，其后为机种、最近、收藏、Xbox 设置入口 */
    int         sidebar_first_;   /* 左侧栏最多显示五行，随光标滚动 */
    bool        settings_open_;   /* 管理员设置页（设计文档 3.2 隐藏高级设置） */
    int         settings_sel_;    /* 设置页菜单项 0~8 */
    bool        guide_open_;      /* 大字手柄与组合键速查卡 */
    int         guide_loaded_lang_; /* 已加载速查卡 i18n 的语言（-1 表示未加载） */
    bool        save_panel_;      /* Y 键存档缩略图预览面板 */
    int         save_sel_;        /* 面板槽位 0~9 */
    bool        prev_left_;       /* 左右键边沿检测（面板选择用） */
    bool        prev_right_;
    TextureInfo save_thumbs_[10];  /* 当前游戏 10 个槽位的存档缩略图 */
    bool        save_thumb_ok_[10];
    bool        save_slot_exists_[10];
    std::string save_slot_time_[10]; /* 存档文件修改时间（MM-DD HH:MM） */
    bool        in_sidebar_;
    bool        exit_;
    bool        confirm_exit_;
    bool        diagnostics_;
    bool        input_log_;
    bool        shape_probe_;
    bool        headless_audio_;
    bool        async_covers_;
    bool        dirty_, rapid_pages_;
    DWORD       last_page_tick_;
    int         last_cover_page_, last_cover_category_, prefetch_direction_;
    float       focus_scale_;
    float       toast_timer_;
    std::string toast_;
    std::string app_dir_;
    std::string asset_dir_;

    RomEntry active_zip_;
    std::string zip_prefix_;
    std::vector<RomEntry> roots_[SYS_COUNT];
    bool indexed_[SYS_COUNT], has_collections_[SYS_COUNT];
    std::vector<RomEntry> library_[SYS_COUNT];
    bool scanned_[SYS_COUNT];
    ArcadeFilter filters_[SYS_COUNT];
    GameDataFields draft_;
    int filter_row_;
    void RenderArcadeFilter(D3D9Canvas& canvas);
    std::vector<RomEntry> mixed_roms_;
    const std::vector<RomEntry>* roms_;
    std::vector<SystemKey>  rom_systems_;
    std::vector<DisplayCard> cards_;
    struct RecentRomEntry
    {
        std::string sys_dir;
        std::string full_path;
    };
    std::vector<RecentRomEntry> recent_games_;

    std::set<std::string> favorites_[SYS_COUNT];
    std::string favorites_path_;
    TextureLRUCache cover_cache_;
    IDirect3DTexture9* guide_tex_;
    bool               guide_tex_attempted_;
    IDirect3DTexture9* btn_tex_[4];           /* 0=A, 1=X, 2=Y, 3=B */
    bool               btn_tex_attempted_[4];
    IDirect3DTexture9* placeholder_[SYS_COUNT + 1];
    bool placeholder_attempted_[SYS_COUNT + 1];
    IDirect3DTexture9* platform_tex_[SYS_COUNT];
    bool               platform_tex_attempted_[SYS_COUNT];
    IDirect3DTexture9* fav_tex_;
    bool               fav_tex_attempted_;
    IDirect3DTexture9* recent_tex_;
    bool               recent_tex_attempted_;
    IDirect3DTexture9* fav_badge_tex_;
    bool               fav_badge_tex_attempted_;
    GamepadInput    gamepad_;
    DirRepeater     dir_repeater_;
    UiAudio         ui_audio_;

    bool prev_accept_;
    bool returning_;
    bool prev_back_;
    bool prev_save_;
    bool prev_favorite_;
    bool prev_lb_;
    bool prev_rb_;
    bool prev_lt_;
    bool prev_rt_;
    bool prev_search_;
    bool prev_settings_;
    bool prev_lang_;
    bool prev_quit_;
    bool prev_refresh_;
    bool prev_up_;
    bool prev_down_;
};
