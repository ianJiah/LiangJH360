#pragma once

class GameMenu;

/* 游戏内 5 按钮极简悬浮菜单：继续 / 保存进度 / 读取进度 / 画面与辅助 / 换个游戏。
   返回 true 表示当前状态是 EMU_MENU_OVERLAY，已由本模块处理完毕。 */
bool liangjhQuickOverlayUpdate(GameMenu* gameMenu);

/* 标记悬浮菜单需要重绘（例如重新打开菜单或背景快照更新时调用）。 */
void liangjhQuickOverlayInvalidate();

/* 当前核心执行器启动时收到的语言代码（zh_CN / en_US）。 */
const char* liangjhLanguageCode();

/* 保存 SRAM 后回跳 LiangJH360 前端（Xbox: XLaunchNewImage；Windows: 启动前端 exe）。 */
void liangjhReturnToFrontend();

/* 判断当前核心是否为街机核心（FBNeo / FBA / MAME）。 */
bool liangjhIsArcadeCore();

/* 判断当前核心是否为 PS1 核心（PCSXR-360 / SwanStation HW）。 */
bool liangjhIsPsxCore();

/* 当前已加载游戏完整路径（用于单游戏核心选项保存）。 */
const char* liangjhCurrentRomPath();

/* 获取核心通过 SET_INPUT_DESCRIPTORS 上报的玩家 1 按键功能描述（无则返回 NULL）。 */
const char* liangjhInputDescriptor(unsigned joypad_id);

/* 标记核心选项已变更，通知核心在下帧 RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE 时热重载。 */
void liangjhNotifyCoreOptionsChanged(GameMenu* gameMenu);

/* 重新探测并加载当前游戏的 .cht 金手指文件（返回有效条目数）。 */
int liangjhReloadCheats();

/* 向街机核心注入短暂投币（SELECT）脉冲并弹出轻提示。 */
void liangjhTriggerCoinPulse(GameMenu* gameMenu, int frames);

/* 多光盘支持：判断是否有多碟列表、获取总数/当前碟索引及执行切换光盘。 */
bool liangjhHasMultiDisc();
unsigned liangjhGetDiscCount();
unsigned liangjhGetCurrentDisc();
bool liangjhSwapToDisc(unsigned disc_idx);

/* 前端 AspectRatioMode（0=4:3, 1=铺满, 2=16:9, 3=3:2）与 Salvia ratio 枚举互转。 */
int liangjhAspectModeToSalviaRatio(int mode);
int liangjhSalviaRatioToAspectMode(int salvia_ratio);
void liangjhLoadAdvanced(GameMenu* menu);
