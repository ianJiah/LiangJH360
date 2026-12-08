#pragma once

#include <stdint.h>

/* 32 位颜色值，内存布局约定为高位到低位 A-R-G-B（D3DFMT_A8R8G8B8）。 */
typedef uint32_t LjColor32;

/*
 * 将 A/R/G/B 通道重排为大端序 D3DFMT_A8R8G8B8 像素值：
 *   (a << 24) | (r << 16) | (g << 8) | b
 * Xbox 360 为 PowerPC 大端 CPU，写入纹理内存后字节顺序为 A,R,G,B。
 */
LjColor32 SwizzleARGB(unsigned char a, unsigned char r, unsigned char g, unsigned char b);

/*
 * 按位掩码从像素值提取通道并归一到 0..255。
 * 用于解析 SDL_Surface 的 Rmask/Gmask/Bmask/Amask。
 */
unsigned char ExtractChannel(unsigned int pixel, unsigned int mask);