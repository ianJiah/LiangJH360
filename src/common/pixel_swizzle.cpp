#include "pixel_swizzle.h"

LjColor32 SwizzleARGB(unsigned char a, unsigned char r, unsigned char g, unsigned char b)
{
    return ((LjColor32)a << 24) | ((LjColor32)r << 16) |
           ((LjColor32)g << 8) | (LjColor32)b;
}

unsigned char ExtractChannel(unsigned int pixel, unsigned int mask)
{
    if (mask == 0)
        return 0;

    unsigned int shift = 0;
    while (((mask >> shift) & 1u) == 0)
        ++shift;

    unsigned int value = (pixel & mask) >> shift;
    unsigned int max_value = mask >> shift;
    if (max_value == 0)
        return 0;

    return (unsigned char)((value * 255u) / max_value);
}