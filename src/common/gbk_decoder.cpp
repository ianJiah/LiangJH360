#include "text_encoding.h"

#ifdef _XBOX

#include <stdio.h>
#include <stdlib.h>

namespace
{
const int kGbkMapSize = 126 * 190;
unsigned short* g_gbk_map = NULL;
bool g_gbk_load_attempted = false;

void LoadGbkMapInternal()
{
    g_gbk_load_attempted = true;

    const char* paths[3] =
    {
        "game:\\assets\\db\\gbk_map.dat",
        "assets\\db\\gbk_map.dat",
        "Usb0:\\LiangJH360\\assets\\db\\gbk_map.dat"
    };

    for (int i = 0; i < 3; ++i)
    {
        FILE* fp = fopen(paths[i], "rb");
        if (fp == NULL)
            continue;

        unsigned char* raw = (unsigned char*)malloc((size_t)kGbkMapSize * 2);
        if (raw == NULL)
        {
            fclose(fp);
            return;
        }
        size_t got = fread(raw, 1, (size_t)kGbkMapSize * 2, fp);
        fclose(fp);
        if (got != (size_t)kGbkMapSize * 2)
        {
            free(raw);
            return;
        }

        unsigned short* map = (unsigned short*)malloc((size_t)kGbkMapSize * sizeof(unsigned short));
        if (map == NULL)
        {
            free(raw);
            return;
        }
        for (int k = 0; k < kGbkMapSize; ++k)
            map[k] = (unsigned short)(((unsigned int)raw[k * 2 + 1] << 8) | raw[k * 2]);
        free(raw);
        g_gbk_map = map;
        return;
    }
}
} /* namespace */

void PreloadGbkMap()
{
    if (g_gbk_map != NULL)
        return;
    g_gbk_load_attempted = false;
    LoadGbkMapInternal();
}

void FreeGbkMap()
{
    if (g_gbk_map != NULL)
    {
        free(g_gbk_map);
        g_gbk_map = NULL;
    }
    g_gbk_load_attempted = false;
}

std::string DecodeGbkText(const char* text)
{
    std::string out;
    if (text == NULL || text[0] == '\0')
        return out;

    if (g_gbk_map == NULL && !g_gbk_load_attempted)
        LoadGbkMapInternal();
    if (g_gbk_map == NULL)
        return out;

    const unsigned char* p = (const unsigned char*)text;
    while (*p != 0)
    {
        unsigned int c = *p++;
        if (c < 0x80)
        {
            out += (char)c;
            continue;
        }
        if (c == 0x80)
        {
            c = 0x20AC; /* Euro sign in GBK */
        }
        else if (c >= 0x81 && c <= 0xFE && *p >= 0x40 && *p <= 0xFE && *p != 0x7F)
        {
            unsigned int lead = c;
            unsigned int trail = *p++;
            int index = (int)(lead - 0x81) * 190 +
                        (int)(trail < 0x80 ? (trail - 0x40) : (trail - 0x41));
            unsigned short mapped = g_gbk_map[index];
            c = (mapped != 0) ? (unsigned int)mapped : (unsigned int)'?';
        }
        else
        {
            c = (unsigned int)'?';
        }

        if (c < 0x80)
            out += (char)c;
        else if (c < 0x800)
        {
            out += (char)(0xC0 | (c >> 6));
            out += (char)(0x80 | (c & 0x3F));
        }
        else
        {
            out += (char)(0xE0 | (c >> 12));
            out += (char)(0x80 | ((c >> 6) & 0x3F));
            out += (char)(0x80 | (c & 0x3F));
        }
    }
    return out;
}

#endif /* _XBOX */
