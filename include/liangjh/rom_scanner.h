#pragma once

#include <string>
#include <vector>

/* 机种标识。侧栏显示顺序由 PosterWall 的平台表决定。 */
enum SystemKey
{
    SYS_NES = 0,
    SYS_SEGA = 1,
    SYS_GBA = 2,
    SYS_SNES = 3,
    SYS_ARCADE = 4,
    SYS_PSX = 5,
    SYS_GB = 6,
    SYS_GBC = 7,
    SYS_FBA = 8,
    SYS_MAME = 9,
    SYS_NGP = 10,
    SYS_N64 = 11,
    SYS_SMS = 12,
    SYS_GG = 13,
    SYS_SG1000 = 14,
    SYS_SEGACD = 15,
    SYS_PCE = 16,
    SYS_SGX = 17,
    SYS_PCECD = 18,
    SYS_COUNT = 19
};

struct RomEntry
{
    std::string full_path;     /* 绝对路径（\ 规范，磁盘编码，用于 fopen/核心启动） */
    std::string short_name;    /* 去扩展名短名（磁盘编码，用于封面路径与索引匹配） */
    std::string zip_member;   /* @合集内的原始路径，只供 ZipBrowser 查找 */
    std::string display_name;  /* 供 UI 绘制的 UTF-8 短名 */
    std::string user_title;    /* 同目录 games.txt 中的中文标题 */
    std::string ext;           /* 小写扩展名（含点） */
    unsigned long crc32;       /* 文件 CRC32，0 表示未计算 */
};

/*
 * ROM 目录扫描器。
 * Xbox 360：Usb0/Usb1/Usb2:\Roms\<sys>\ 优先，game:\Roms\<sys>\ 回退。
 * Windows：程序同级 Roms\<sys>\ 优先，工作目录 Roms\<sys>\ 回退。
 * 全程只读，不改动 ROM 目录。
 */
class RomScanner
{
public:
    static std::vector<RomEntry> Scan(SystemKey sys);

    /* 仅卡带平台接受 @ 开头的 ZIP 合集。 */
    static bool IsCollection(SystemKey sys, const std::string& filename);

    /* 扩展名白名单判定（ext_lower 含点且小写）。 */
    static bool IsAcceptedExtension(SystemKey sys, const std::string& ext_lower);

    /* 机种对应的 ROM 子目录名。 */
    static const char* SystemDirName(SystemKey sys);

    /* 计算文件 CRC32（标准多项式 0xEDB88320）。 */
    static unsigned long ComputeCrc32(const std::string& file_path);

    /* 返回建议的绝对 ROM 路径前缀（Windows 下为 exe 同级目录），用于日志/诊断。 */
    static std::string ResolveRomRoot();
};
