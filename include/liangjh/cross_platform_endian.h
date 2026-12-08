#pragma once

#include <stdint.h>

/*
 * 跨平台小端序读写工具。
 *
 * Xbox 360（PowerPC Xenon）为大端，Windows（x86/x64）为小端。
 * 自定义二进制文件（games_index.dat / .ljsave）统一按小端序存储，
 * 这里始终使用逐字节操作，避免任何平台字节序假设。
 */

inline uint16_t LJ_ReadLE16(const uint8_t* p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

inline uint32_t LJ_ReadLE32(const uint8_t* p)
{
    return (uint32_t)p[0] |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

inline uint64_t LJ_ReadLE64(const uint8_t* p)
{
    uint64_t lo = (uint64_t)LJ_ReadLE32(p);
    uint64_t hi = (uint64_t)LJ_ReadLE32(p + 4);
    return lo | (hi << 32);
}

inline void LJ_WriteLE16(uint8_t* p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((v >> 8) & 0xFF);
}

inline void LJ_WriteLE32(uint8_t* p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((v >> 8) & 0xFF);
    p[2] = (uint8_t)((v >> 16) & 0xFF);
    p[3] = (uint8_t)((v >> 24) & 0xFF);
}

inline void LJ_WriteLE64(uint8_t* p, uint64_t v)
{
    LJ_WriteLE32(p, (uint32_t)(v & 0xFFFFFFFFu));
    LJ_WriteLE32(p + 4, (uint32_t)((v >> 32) & 0xFFFFFFFFu));
}