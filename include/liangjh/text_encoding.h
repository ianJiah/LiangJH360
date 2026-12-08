#pragma once

#include <stddef.h>
#include <string>
#include <vector>

#if defined(_WIN32) && !defined(_XBOX)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

/*
 * 文本编码边界（严格 C++03）：
 * - 外部资产（i18n 语言文件、games_index.dat、ROM 清单）进入 UI 前必须是合法 UTF-8；
 * - Windows 端字面量统一 UTF-8；Xbox 端 XDK 不支持 execution_character_set，
 *   源码内联字面量仍为本地 GBK；
 * - 渲染层用 IsValidUtf8 区分两条路径，禁止把 UTF-8 资产再按 936 转码一次。
 */

/* 严格校验 UTF-8：拒绝超长编码、代理区码点、超出 U+10FFFF 及截断序列。 */
inline bool IsValidUtf8(const char* str)
{
    if (str == NULL)
        return true;

    const unsigned char* bytes = (const unsigned char*)str;
    while (*bytes != 0)
    {
        unsigned int c = *bytes;
        if (c <= 0x7F)
        {
            ++bytes;
            continue;
        }

        int seq_len = 0;
        unsigned int min_cp = 0;
        if (c >= 0xC2 && c <= 0xDF)
        {
            seq_len = 2;
            min_cp = 0x80;
        }
        else if (c >= 0xE0 && c <= 0xEF)
        {
            seq_len = 3;
            min_cp = 0x800;
        }
        else if (c >= 0xF0 && c <= 0xF4)
        {
            seq_len = 4;
            min_cp = 0x10000;
        }
        else
        {
            return false;
        }

        unsigned int cp = c & (seq_len == 2 ? 0x1F : (seq_len == 3 ? 0x0F : 0x07));
        for (int i = 1; i < seq_len; ++i)
        {
            if ((bytes[i] & 0xC0) != 0x80)
                return false;
            cp = (cp << 6) | (bytes[i] & 0x3F);
        }

        if (cp < min_cp || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF))
            return false;

        bytes += seq_len;
    }
    return true;
}

/*
 * 统一返回可安全交给 TTF_RenderUTF8_Blended / MultiByteToWideChar(CP_UTF8) 的文本。
 * 合法 UTF-8 原样返回，避免二次转码；Windows 端兼容旧 GBK 资产；
 * Xbox 端强制要求资产本身为 UTF-8，非法字节过滤为 '?' 以便在画面与日志中立即暴露。
 */
inline std::string SanitizeToUtf8(const std::string& input)
{
    if (input.empty() || IsValidUtf8(input.c_str()))
        return input;

#if defined(_WIN32) && !defined(_XBOX)
    int wide_len = MultiByteToWideChar(936, 0, input.c_str(), -1, NULL, 0);
    if (wide_len > 0)
    {
        std::vector<wchar_t> wide_buf((size_t)wide_len);
        if (MultiByteToWideChar(936, 0, input.c_str(), -1, &wide_buf[0], wide_len) > 0)
        {
            int utf8_len = WideCharToMultiByte(CP_UTF8, 0, &wide_buf[0], -1,
                                               NULL, 0, NULL, NULL);
            if (utf8_len > 0)
            {
                std::vector<char> utf8_buf((size_t)utf8_len);
                if (WideCharToMultiByte(CP_UTF8, 0, &wide_buf[0], -1,
                                        &utf8_buf[0], utf8_len, NULL, NULL) > 0)
                {
                    return std::string(&utf8_buf[0]);
                }
            }
        }
    }
#endif

    std::string fallback;
    fallback.reserve(input.size());
    for (size_t i = 0; i < input.size(); ++i)
    {
        unsigned char c = (unsigned char)input[i];
        fallback.push_back(c <= 0x7F ? (char)c : '?');
    }
    return fallback;
}
/*
 * Xbox 专用：UTF-8 → UTF-16LE（std::wstring，wchar_t 为 16 位）。
 * XDK 的 MultiByteToWideChar 不保证 CP_UTF8 支持，手写解码；
 * BMP 内最多 3 字节，非法/4 字节序列用 '?' 占位（与 GbkToUtf8Impl 对称）。
 * 用途：Xenia 下 fopen 对非 ASCII 路径字节失败（XDK CRT 字节直 widen），
 * 中文文件路径必须转宽字符走 _wfopen（UNICODE_STRING 路径 Xenia 支持正确）。
 */
#if defined(_XBOX)
inline std::wstring Utf8ToWide16(const char* text)
{
    std::wstring out;
    if (text == NULL)
        return out;

    const unsigned char* p = (const unsigned char*)text;
    while (*p != 0)
    {
        unsigned int c = *p++;
        if (c < 0x80)
        {
            out += (wchar_t)c;
            continue;
        }

        unsigned int cp = 0;
        int extra = 0;
        if ((c & 0xE0) == 0xC0)
        {
            cp = c & 0x1F;
            extra = 1;
        }
        else if ((c & 0xF0) == 0xE0)
        {
            cp = c & 0x0F;
            extra = 2;
        }
        else
        {
            out += (wchar_t)'?';
            continue;
        }

        bool bad = false;
        for (int i = 0; i < extra; ++i)
        {
            if ((*p & 0xC0) != 0x80)
            {
                bad = true;
                break;
            }
            cp = (cp << 6) | (*p++ & 0x3F);
        }
        if (bad || cp > 0xFFFF)
        {
            out += (wchar_t)'?';
            continue;
        }
        out += (wchar_t)cp;
    }
    return out;
}
#endif