#include "d3d9_canvas.h"
#include "text_encoding.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

#ifdef _XBOX
#include <SDL.h>
#include <SDL_ttf.h>
#include <d3dx9.h>
#include "pixel_swizzle.h"
#else
#include <d3dx9.h>
#endif

#ifndef INVALID_FILE_ATTRIBUTES
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#endif

#define LJ_PI 3.14159265358979323846f

namespace
{
struct CanvasPoint
{
    float x;
    float y;
};

#ifdef _XBOX
Uint32 ReadSurfacePixel(const Uint8* source, int bytes_per_pixel)
{
    if (bytes_per_pixel == 4)
    {
        Uint32 pixel;
        memcpy(&pixel, source, sizeof(pixel));
        return pixel;
    }
    if (bytes_per_pixel == 3)
    {
#if SDL_BYTEORDER == SDL_BIG_ENDIAN
        return ((Uint32)source[0] << 16) |
               ((Uint32)source[1] << 8) |
               (Uint32)source[2];
#else
        return (Uint32)source[0] |
               ((Uint32)source[1] << 8) |
               ((Uint32)source[2] << 16);
#endif
    }
    if (bytes_per_pixel == 2)
    {
        Uint16 pixel;
        memcpy(&pixel, source, sizeof(pixel));
        return pixel;
    }
    if (bytes_per_pixel == 1)
        return source[0];

return 0;
}

/*
 * XDK 编译器不支持 execution_character_set，Xbox 端源码字面量为本地 GBK。
 * 这里加载内置 GBK→Unicode 码表（assets/db/gbk_map.dat，小端 23940 项），
 * 运行时把 GBK 字面量重编码为 UTF-8 后统一走 TTF_RenderUTF8_Blended，
 * 避免依赖 XDK 可能缺失的 CP936。
 * （Xenia 实测 2026-12-08：TTF_RenderUNICODE_Blended + TTF_SizeUNICODE 分支
 *  存在末字被裁问题，全角补位也无法根治（"世嘉"仍显示"世"+残迹）；而
 *  TTF_RenderUTF8_Blended + TTF_SizeUTF8 分支尾字完整，故收敛为单一路径。）
 */
const int kGbkMapSize = 126 * 190;
unsigned short* g_gbk_map = NULL;

/*
 * 文字纹理右侧预留 4 个透明像素：部分中文字形的右 bearing 会贴住紧包围盒，
 * 四边形光栅化与 POINT 采样在半像素边界会削掉最右 1~2 列。
 */
const int kTextRightPad = 4;

/* 全角空格 U+3000 的 UTF-8 编码，渲染时尾随一整字宽，为末字形 bearing 留位。 */
static const char kFullWidthSpaceUtf8[] = "\xE3\x80\x80";

void FreeGbkMap()
{
    if (g_gbk_map != NULL)
    {
        free(g_gbk_map);
        g_gbk_map = NULL;
    }
}

void LoadGbkMap()
{
    FreeGbkMap();

    const char* paths[2] =
    {
        "game:\\assets\\db\\gbk_map.dat",
        "assets\\db\\gbk_map.dat"
    };

    for (int i = 0; i < 2; ++i)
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

std::string GbkToUtf8Impl(const char* text)
{
    std::string out;
    if (text == NULL || text[0] == '\0' || g_gbk_map == NULL)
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
            c = 0x20AC; /* €：GBK 0x80 的官方映射 */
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

        /* Unicode 码点 → UTF-8 字节序列（BMP 内最多 3 字节）。 */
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
#endif

#ifndef _XBOX
/* 全平台字面量已统一为 UTF-8；Windows 端绘制前统一按 CP_UTF8 转宽字符。 */
std::wstring Utf8ToWide(const char* text)
{
    std::wstring out;
    if (text == NULL)
        return out;

    int wide_len = MultiByteToWideChar(CP_UTF8, 0, text, -1, NULL, 0);
    if (wide_len <= 1)
        return out;
    out.resize((size_t)wide_len);
    if (MultiByteToWideChar(CP_UTF8, 0, text, -1, &out[0], wide_len) <= 0)
        return std::wstring();
    out.resize((size_t)wide_len - 1);
    return out;
}
#endif

D3DCOLOR WithAlpha(D3DCOLOR color, int alpha)
{
    if (alpha < 0) alpha = 0;
    if (alpha > 255) alpha = 255;
    return D3DCOLOR_ARGB(alpha, (color >> 16) & 0xFF, (color >> 8) & 0xFF, color & 0xFF);
}
} /* namespace */

#ifdef _XBOX
std::string DecodeGbkText(const char* text)
{
    if (!g_gbk_map)
        LoadGbkMap();
    return GbkToUtf8Impl(text);
}
#endif

D3D9Canvas::D3D9Canvas()
    : d3d_(NULL), device_(NULL), width_(0), height_(0),
      shape_backend_(SHAPE_BACKEND_FIXED), shape_force_fail_(false)
#ifdef _XBOX
      , text_vs_(NULL), text_ps_(NULL), text_decl_(NULL), text_tick_(0)
#endif
#ifndef _XBOX
      , font_20_(NULL), font_24_(NULL), font_26_(NULL), font_34_(NULL), font_64_(NULL)
#endif
{
#ifdef _XBOX
    for (int i = 0; i < 5; ++i)
        fonts_[i] = NULL;
#endif
}

D3D9Canvas::~D3D9Canvas()
{
    Shutdown();
}

bool D3D9Canvas::Init(HWND hwnd, int width, int height, bool windowed)
{
    Shutdown();

    d3d_ = Direct3DCreate9(D3D_SDK_VERSION);
    if (d3d_ == NULL)
        return false;

    D3DPRESENT_PARAMETERS pp;
    ZeroMemory(&pp, sizeof(pp));
    pp.BackBufferWidth = (UINT)width;
    pp.BackBufferHeight = (UINT)height;
    pp.BackBufferFormat = D3DFMT_X8R8G8B8;
    pp.BackBufferCount = 1;
    pp.MultiSampleType = D3DMULTISAMPLE_NONE;
    pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    pp.hDeviceWindow = hwnd;
    pp.Windowed = windowed ? TRUE : FALSE;
    pp.EnableAutoDepthStencil = FALSE;
    pp.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;

#ifdef _XBOX
    const DWORD create_flags = D3DCREATE_HARDWARE_VERTEXPROCESSING;
#else
    const DWORD create_flags = D3DCREATE_SOFTWARE_VERTEXPROCESSING;
#endif
    HRESULT hr = d3d_->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hwnd,
                                    create_flags, &pp, &device_);
    if (FAILED(hr))
    {
        d3d_->Release();
        d3d_ = NULL;
        return false;
    }

    width_ = width;
    height_ = height;

#ifndef _XBOX
    D3DXCreateFontW(device_, -20, 0, FW_BOLD, 1, FALSE, DEFAULT_CHARSET,
                    OUT_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                    DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei", &font_20_);
    D3DXCreateFontW(device_, -24, 0, FW_BOLD, 1, FALSE, DEFAULT_CHARSET,
                    OUT_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                    DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei", &font_24_);
    D3DXCreateFontW(device_, -26, 0, FW_BOLD, 1, FALSE, DEFAULT_CHARSET,
                    OUT_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                    DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei", &font_26_);
    D3DXCreateFontW(device_, -34, 0, FW_BOLD, 1, FALSE, DEFAULT_CHARSET,
                    OUT_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                    DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei", &font_34_);
    D3DXCreateFontW(device_, -64, 0, FW_BOLD, 1, FALSE, DEFAULT_CHARSET,
                    OUT_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                    DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei", &font_64_);
#endif

#ifdef _XBOX
    InitXboxText();
#endif

    InitShapePipeline();

    return true;
}

void D3D9Canvas::Shutdown()
{
#ifdef _XBOX
    ShutdownXboxText();
#endif
    ShutdownShapePipeline();
#ifndef _XBOX
    if (font_20_) { font_20_->Release(); font_20_ = NULL; }
    if (font_24_) { font_24_->Release(); font_24_ = NULL; }
    if (font_26_) { font_26_->Release(); font_26_ = NULL; }
    if (font_34_) { font_34_->Release(); font_34_ = NULL; }
    if (font_64_) { font_64_->Release(); font_64_ = NULL; }
#endif
    if (device_)
    {
        device_->Release();
        device_ = NULL;
    }
    if (d3d_)
    {
        d3d_->Release();
        d3d_ = NULL;
    }
    width_ = 0;
    height_ = 0;
}

void D3D9Canvas::BeginFrame(D3DCOLOR clear_color)
{
    if (device_ == NULL)
        return;

    shape_pipeline_.ResetFrameStats();

    device_->Clear(0, NULL, D3DCLEAR_TARGET, clear_color, 1.0f, 0);
    device_->BeginScene();

#ifndef _XBOX
    device_->SetRenderState(D3DRS_LIGHTING, FALSE);
#endif
    device_->SetRenderState(D3DRS_ZENABLE, FALSE);
    device_->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    device_->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    device_->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    device_->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
#ifndef _XBOX
    device_->SetRenderState(D3DRS_FOGENABLE, FALSE);
#endif
    device_->SetTexture(0, NULL);
}

void D3D9Canvas::EndFrame()
{
    if (device_ == NULL)
        return;

    device_->EndScene();
    device_->Present(NULL, NULL, NULL, NULL);
}

void D3D9Canvas::BuildRoundedPath(float x, float y, float w, float h, float radius,
                                  CanvasPoint* out_points, int points_per_corner,
                                  int* out_count)
{
    if (radius < 0.0f) radius = 0.0f;
    float max_radius = (w < h ? w : h) * 0.5f;
    if (radius > max_radius) radius = max_radius;

    const float deg_to_rad = LJ_PI / 180.0f;
    int index = 0;

    struct ArcDef { float cx, cy, start_deg; };
    ArcDef arcs[4];
    arcs[0].cx = x + radius;         arcs[0].cy = y + radius;         arcs[0].start_deg = 180.0f;
    arcs[1].cx = x + w - radius;     arcs[1].cy = y + radius;         arcs[1].start_deg = 270.0f;
    arcs[2].cx = x + w - radius;     arcs[2].cy = y + h - radius;     arcs[2].start_deg = 0.0f;
    arcs[3].cx = x + radius;         arcs[3].cy = y + h - radius;     arcs[3].start_deg = 90.0f;

    for (int arc = 0; arc < 4; ++arc)
    {
        for (int i = 0; i < points_per_corner; ++i)
        {
            float angle = (arcs[arc].start_deg + (90.0f * i) / points_per_corner) * deg_to_rad;
            out_points[index].x = arcs[arc].cx + radius * cosf(angle);
            out_points[index].y = arcs[arc].cy + radius * sinf(angle);
            ++index;
        }
    }

    *out_count = index;
}

void D3D9Canvas::DrawTriangleFan(const Vertex* vertices, int count)
{
    if (device_ == NULL || vertices == NULL || count < 3)
        return;

    if (shape_backend_ == SHAPE_BACKEND_FIXED)
    {
#ifndef _XBOX
        NoteShapeDraw(count);
        device_->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE);
        device_->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, count - 2, vertices, sizeof(Vertex));
#endif
        return;
    }

    std::vector<ShapeVertex> shape_vertices(count);
    for (int i = 0; i < count; ++i)
    {
        shape_vertices[i].x = vertices[i].x;
        shape_vertices[i].y = vertices[i].y;
        shape_vertices[i].z = vertices[i].z;
        shape_vertices[i].w = vertices[i].rhw;
        shape_vertices[i].color = vertices[i].color;
    }
    shape_pipeline_.DrawFan(&shape_vertices[0], count);
}

void D3D9Canvas::DrawTriangleList(const Vertex* vertices, int count)
{
    if (device_ == NULL || vertices == NULL || count < 3)
        return;

    if (shape_backend_ == SHAPE_BACKEND_FIXED)
    {
#ifndef _XBOX
        NoteShapeDraw(count);
        device_->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE);
        device_->DrawPrimitiveUP(D3DPT_TRIANGLELIST, count / 3, vertices, sizeof(Vertex));
#endif
        return;
    }

    std::vector<ShapeVertex> shape_vertices(count);
    for (int i = 0; i < count; ++i)
    {
        shape_vertices[i].x = vertices[i].x;
        shape_vertices[i].y = vertices[i].y;
        shape_vertices[i].z = vertices[i].z;
        shape_vertices[i].w = vertices[i].rhw;
        shape_vertices[i].color = vertices[i].color;
    }
    shape_pipeline_.DrawList(&shape_vertices[0], count);
}

void D3D9Canvas::FillRoundedRect(float x, float y, float w, float h, float radius, D3DCOLOR color)
{
    const int kSegments = 8;
    CanvasPoint path[4 * 8];
    int path_count = 0;
    BuildRoundedPath(x, y, w, h, radius, path, kSegments, &path_count);

    std::vector<Vertex> vertices;
    vertices.reserve(path_count + 1);

    Vertex center = { x + w * 0.5f, y + h * 0.5f, 0.0f, 1.0f, color };
    vertices.push_back(center);
    for (int i = 0; i < path_count; ++i)
    {
        Vertex v = { path[i].x, path[i].y, 0.0f, 1.0f, color };
        vertices.push_back(v);
    }

    /* 三角扇不会自动闭合最后一圈，补上首点避免圆角矩形出现楔形缺口。 */
    Vertex first = { path[0].x, path[0].y, 0.0f, 1.0f, color };
    vertices.push_back(first);

    DrawTriangleFan(&vertices[0], (int)vertices.size());
}

void D3D9Canvas::DrawRoundedRectOutline(float x, float y, float w, float h, float radius,
                                        float thickness, D3DCOLOR color)
{
    if (thickness <= 0.0f)
        return;

    const int kSegments = 8;
    CanvasPoint outer_path[4 * 8];
    CanvasPoint inner_path[4 * 8];
    int outer_count = 0;
    int inner_count = 0;

    BuildRoundedPath(x, y, w, h, radius, outer_path, kSegments, &outer_count);
    BuildRoundedPath(x + thickness, y + thickness,
                     w - thickness * 2.0f, h - thickness * 2.0f,
                     radius - thickness, inner_path, kSegments, &inner_count);
    if (inner_count != outer_count)
        return;

    std::vector<Vertex> vertices;
    vertices.reserve(outer_count * 6);
    for (int i = 0; i < outer_count; ++i)
    {
        int j = (i + 1) % outer_count;

        Vertex v0 = { outer_path[i].x, outer_path[i].y, 0.0f, 1.0f, color };
        Vertex v1 = { outer_path[j].x, outer_path[j].y, 0.0f, 1.0f, color };
        Vertex v2 = { inner_path[j].x, inner_path[j].y, 0.0f, 1.0f, color };
        Vertex v3 = { inner_path[i].x, inner_path[i].y, 0.0f, 1.0f, color };

        vertices.push_back(v0);
        vertices.push_back(v1);
        vertices.push_back(v2);
        vertices.push_back(v0);
        vertices.push_back(v2);
        vertices.push_back(v3);
    }

    DrawTriangleList(&vertices[0], (int)vertices.size());
}

void D3D9Canvas::DrawGlowRoundedRect(float x, float y, float w, float h, float radius,
                                     float thickness, D3DCOLOR color,
                                     int glow_layers, float glow_spread)
{
    for (int layer = glow_layers; layer >= 1; --layer)
    {
        float expand = glow_spread * (float)layer;
        int alpha = 10 + layer * 5;
        DrawRoundedRectOutline(x - expand, y - expand, w + expand * 2.0f, h + expand * 2.0f,
                               radius + expand, 2.0f, WithAlpha(color, alpha));
    }
    DrawRoundedRectOutline(x, y, w, h, radius, thickness, color);
}

void D3D9Canvas::DrawText(int size, const char* utf8_text, const RECT& rect,
                          D3DCOLOR color, UINT format)
{
#ifdef _XBOX
    if (device_ == NULL || utf8_text == NULL)
        return;

    int text_w = 0;
    int text_h = 0;
    int tex_w = 0;
    int tex_h = 0;
    IDirect3DTexture9* texture = GetTextTexture(size, utf8_text, color, &text_w, &text_h,
                                                &tex_w, &tex_h);
    if (texture == NULL)
        return;

    float draw_x = (float)rect.left;
    float draw_y = (float)rect.top;
    if (format & DT_CENTER)
        draw_x = (float)rect.left + ((float)(rect.right - rect.left) - (float)text_w) * 0.5f;
    else if (format & DT_RIGHT)
        draw_x = (float)rect.right - (float)text_w;

    if (format & DT_VCENTER)
        draw_y = (float)rect.top + ((float)(rect.bottom - rect.top) - (float)text_h) * 0.5f;

    DrawTexturedQuadXbox(texture, draw_x, draw_y,
                         (float)text_w + (float)kTextRightPad, (float)text_h,
                         tex_w, tex_h);
#else
    if (device_ == NULL || utf8_text == NULL)
        return;

    ID3DXFont* font = font_20_;
    if (size >= 60)
        font = font_64_;
    else if (size >= 34)
        font = font_34_;
    else if (size >= 26)
        font = font_26_;
    else if (size >= 24)
        font = font_24_;

    if (font == NULL)
        font = font_24_;
    if (font == NULL)
        return;

    std::wstring wide = Utf8ToWide(utf8_text);
    RECT draw_rect = rect;
    font->DrawTextW(NULL, wide.c_str(), -1, &draw_rect, format, color);
    InvalidateShapeState();
#endif
}

namespace
{
struct TextureVertex
{
    float x;
    float y;
    float z;
    float rhw;
    D3DCOLOR color;
    float u;
    float v;
};
} /* namespace */

void D3D9Canvas::DrawTexture(IDirect3DTexture9* texture, float x, float y,
                             float w, float h, D3DCOLOR tint)
{
#ifdef _XBOX
    if (texture == NULL || w <= 0.0f || h <= 0.0f)
        return;
    DrawTexturedQuadXbox(texture, x, y, w, h, 0, 0, true);
#else
    if (device_ == NULL || texture == NULL || w <= 0.0f || h <= 0.0f)
        return;

    device_->SetTexture(0, texture);
    device_->SetRenderState(D3DRS_LIGHTING, FALSE);
    device_->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    device_->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    device_->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    device_->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    device_->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    device_->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    device_->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    device_->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    device_->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    device_->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);

    TextureVertex verts[4];

    /* 非 256x320 封面按等比缩放并居中裁剪，避免拉伸变形。 */
    float u0 = 0.0f, v0 = 0.0f, u1 = 1.0f, v1 = 1.0f;
    D3DSURFACE_DESC desc;
    if (SUCCEEDED(texture->GetLevelDesc(0, &desc)) && desc.Width > 0 && desc.Height > 0)
    {
        float src_ratio = (float)desc.Width / (float)desc.Height;
        float dst_ratio = w / h;
        if (src_ratio > dst_ratio)
        {
            float visible = dst_ratio / src_ratio;
            u0 = (1.0f - visible) * 0.5f;
            u1 = 1.0f - u0;
        }
        else
        {
            float visible = src_ratio / dst_ratio;
            v0 = (1.0f - visible) * 0.5f;
            v1 = 1.0f - v0;
        }
    }

    /* 顶点按 fan 顺时针序 LT→RT→RB→LB，两三角对角线 LT-RB 分割，并集完整覆盖矩形。
     * 旧 Z 字序（LT,RT,LB,RB）会使右上角出现未被覆盖的空洞（Xenia/Win32 实测白色三角）。 */
    verts[0].x = x;         verts[0].y = y;         verts[0].z = 0.0f; verts[0].rhw = 1.0f;
    verts[0].color = tint;  verts[0].u = u0;        verts[0].v = v0;
    verts[1].x = x + w;     verts[1].y = y;         verts[1].z = 0.0f; verts[1].rhw = 1.0f;
    verts[1].color = tint;  verts[1].u = u1;        verts[1].v = v0;
    verts[2].x = x + w;     verts[2].y = y + h;     verts[2].z = 0.0f; verts[2].rhw = 1.0f;
    verts[2].color = tint;  verts[2].u = u1;        verts[2].v = v1;
    verts[3].x = x;         verts[3].y = y + h;     verts[3].z = 0.0f; verts[3].rhw = 1.0f;
    verts[3].color = tint;  verts[3].u = u0;        verts[3].v = v1;

    device_->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    device_->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    device_->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    device_->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    device_->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);

    device_->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, verts, sizeof(TextureVertex));
    device_->SetTexture(0, NULL);

    /* 恢复默认采样与纯色绘制状态，避免影响后续绘制。 */
    device_->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
    device_->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
    device_->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
    device_->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    device_->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
    device_->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    device_->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
    InvalidateShapeState();
#endif
}

void D3D9Canvas::SetShapeBackend(ShapeBackend backend)
{
    shape_backend_ = backend;
}

void D3D9Canvas::SetShapeForceCompileFail(bool force_fail)
{
    shape_force_fail_ = force_fail;
}

void D3D9Canvas::InitShapePipeline()
{
    ShapeBackend backend = shape_backend_;
#ifdef _XBOX
    /* Xbox 360 没有固定功能顶点管线，恒用 HLSL。 */
    backend = SHAPE_BACKEND_HLSL;
    if (!shape_force_fail_ &&
        GetFileAttributesA("game:\\shape_force_compile_fail.flag") != INVALID_FILE_ATTRIBUTES)
    {
        shape_force_fail_ = true;
    }
#endif
    shape_pipeline_.Init(device_, width_, height_, backend, shape_force_fail_);
}

void D3D9Canvas::ShutdownShapePipeline()
{
    shape_pipeline_.Shutdown();
}

void D3D9Canvas::InvalidateShapeState()
{
    shape_pipeline_.InvalidateState();
}

void D3D9Canvas::NoteShapeDraw(int count)
{
    shape_pipeline_.NoteDraw(count);
}

void D3D9Canvas::FillTriangle(float x0, float y0, float x1, float y1,
                              float x2, float y2, D3DCOLOR color)
{
    Vertex verts[3];
    verts[0].x = x0; verts[0].y = y0; verts[0].z = 0.0f; verts[0].rhw = 1.0f; verts[0].color = color;
    verts[1].x = x1; verts[1].y = y1; verts[1].z = 0.0f; verts[1].rhw = 1.0f; verts[1].color = color;
    verts[2].x = x2; verts[2].y = y2; verts[2].z = 0.0f; verts[2].rhw = 1.0f; verts[2].color = color;
    DrawTriangleList(verts, 3);
}

ShapeFrameStats D3D9Canvas::FrameShapeStats() const
{
    return shape_pipeline_.FrameStats();
}

ShapeResourceStats D3D9Canvas::ShapeResources() const
{
    return shape_pipeline_.ResourceStats();
}

void D3D9Canvas::DumpShapeStats(int frame_index) const
{
    ShapeFrameStats stats = shape_pipeline_.FrameStats();
    printf("[shape-stats] frame=%d vertices=%lu calls=%lu max_call=%lu decl=%lu vs=%lu ps=%lu rs=%lu\n",
           frame_index, stats.vertices, stats.calls, stats.max_vertices_per_call,
           stats.decl_sets, stats.vs_sets, stats.ps_sets, stats.render_state_sets);
}

void D3D9Canvas::DumpShapeTotals() const
{
    ShapeResourceStats stats = shape_pipeline_.ResourceStats();
    printf("[shape-totals] created=%d released=%d outstanding=%d ready=%d backend=%s\n",
           stats.created_total, stats.released_total,
           stats.created_total - stats.released_total,
           stats.ready ? 1 : 0,
           (stats.backend == SHAPE_BACKEND_HLSL) ? "hlsl" : "fixed");
}
bool D3D9Canvas::SaveScreenshot(const char* file_path)
{
#ifdef _XBOX
    (void)file_path;
    return false;
#else
    if (device_ == NULL || file_path == NULL)
        return false;

    IDirect3DSurface9* back_buffer = NULL;
    if (FAILED(device_->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back_buffer)))
        return false;

    HRESULT hr = D3DXSaveSurfaceToFileA(file_path, D3DXIFF_PNG, back_buffer, NULL, NULL);
    back_buffer->Release();
    return SUCCEEDED(hr);
#endif
}
#ifdef _XBOX
namespace
{
/*
 * Xbox 360 无固定功能管线，文字/封面 quad 使用最小 HLSL 管线：
 * 顶点为裁剪空间坐标，像素着色器直接采样纹理。
 */
const char* kXboxTextShader =
    "struct VS_IN { float4 pos : POSITION; float2 uv : TEXCOORD0; };\n"
    "struct VS_OUT { float4 pos : POSITION; float2 uv : TEXCOORD0; };\n"
    "VS_OUT main_vs(VS_IN input)\n"
    "{\n"
    "    VS_OUT output;\n"
    "    output.pos = input.pos;\n"
    "    output.uv = input.uv;\n"
    "    return output;\n"
    "}\n"
    "sampler2D samp0 : register(s0);\n"
    "float4 main_ps(float2 uv : TEXCOORD0) : COLOR\n"
    "{\n"
    "    return tex2D(samp0, uv);\n"
    "}\n";

struct XboxTextVertex
{
    float x;
    float y;
    float z;
    float w;
    float u;
    float v;
};

bool XboxFileExists(const char* path)
{
    FILE* fp = fopen(path, "rb");
    if (fp == NULL)
        return false;
    fclose(fp);
    return true;
}
} /* namespace */


void D3D9Canvas::InitXboxText()
{
    LoadGbkMap();

    for (int i = 0; i < 5; ++i)
        fonts_[i] = NULL;
    text_vs_ = NULL;
    text_ps_ = NULL;
    text_decl_ = NULL;
    text_tick_ = 0;

    if (TTF_Init() != 0)
        return;

    const char* font_paths[2] =
    {
        "game:\\assets\\fonts\\NotoSansSC-Regular.ttf",
        "assets\\fonts\\NotoSansSC-Regular.ttf"
    };
    const char* font_path = font_paths[0];
    for (int i = 0; i < 2; ++i)
    {
        if (XboxFileExists(font_paths[i]))
        {
            font_path = font_paths[i];
            break;
        }
    }

    const int sizes[5] = { 20, 24, 26, 34, 64 };
    for (int i = 0; i < 5; ++i)
        fonts_[i] = TTF_OpenFont(font_path, sizes[i]);

    ID3DXBuffer* vs_code = NULL;
    ID3DXBuffer* ps_code = NULL;
    ID3DXBuffer* errors = NULL;

    if (SUCCEEDED(D3DXCompileShader(kXboxTextShader, (UINT)strlen(kXboxTextShader),
                                    NULL, NULL, "main_vs", "vs_3_0", 0,
                                    &vs_code, &errors, NULL)))
    {
        device_->CreateVertexShader((const DWORD*)vs_code->GetBufferPointer(), &text_vs_);
    }
    if (errors != NULL)
    {
        errors->Release();
        errors = NULL;
    }

    if (SUCCEEDED(D3DXCompileShader(kXboxTextShader, (UINT)strlen(kXboxTextShader),
                                    NULL, NULL, "main_ps", "ps_3_0", 0,
                                    &ps_code, &errors, NULL)))
    {
        device_->CreatePixelShader((const DWORD*)ps_code->GetBufferPointer(), &text_ps_);
    }
    if (errors != NULL)
        errors->Release();

    if (vs_code != NULL)
        vs_code->Release();
    if (ps_code != NULL)
        ps_code->Release();

    D3DVERTEXELEMENT9 decl[] =
    {
        { 0, 0,  D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
        { 0, 16, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0 },
        D3DDECL_END()
    };
    device_->CreateVertexDeclaration(decl, &text_decl_);
}

void D3D9Canvas::ShutdownXboxText()
{
    for (std::map<std::string, XboxTextEntry>::iterator it = text_cache_.begin();
         it != text_cache_.end(); ++it)
    {
        if (it->second.texture != NULL)
            it->second.texture->Release();
    }
    text_cache_.clear();

    for (int i = 0; i < 5; ++i)
    {
        if (fonts_[i] != NULL)
        {
            TTF_CloseFont(fonts_[i]);
            fonts_[i] = NULL;
        }
    }

    if (text_decl_ != NULL) { text_decl_->Release(); text_decl_ = NULL; }
    if (text_vs_ != NULL) { text_vs_->Release(); text_vs_ = NULL; }
    if (text_ps_ != NULL) { text_ps_->Release(); text_ps_ = NULL; }

    if (TTF_WasInit())
        TTF_Quit();

    FreeGbkMap();
}

IDirect3DTexture9* D3D9Canvas::GetTextTexture(int size, const char* text,
                                              D3DCOLOR color, int* out_width, int* out_height,
                                              int* out_tex_width, int* out_tex_height)
{
    if (fonts_[0] == NULL || text == NULL || device_ == NULL)
        return NULL;

    char key_prefix[64];
    _snprintf(key_prefix, sizeof(key_prefix) - 1, "%d_%08X_", size, (unsigned int)color);
    key_prefix[sizeof(key_prefix) - 1] = '\0';
    std::string key = key_prefix;
    key += text;

    std::map<std::string, XboxTextEntry>::iterator cached = text_cache_.find(key);
    if (cached != text_cache_.end())
    {
        cached->second.last_used = ++text_tick_;
        if (out_width != NULL) *out_width = cached->second.width;
        if (out_height != NULL) *out_height = cached->second.height;
        if (out_tex_width != NULL) *out_tex_width = cached->second.tex_width;
        if (out_tex_height != NULL) *out_tex_height = cached->second.tex_height;
        return cached->second.texture;
    }

    TTF_Font* font = fonts_[0];
    if (size >= 60) font = fonts_[4];
    else if (size >= 34) font = fonts_[3];
    else if (size >= 26) font = fonts_[2];
    else if (size >= 24) font = fonts_[1];
    if (font == NULL)
        return NULL;

    SDL_Color sdl_color;
    sdl_color.r = (Uint8)((color >> 16) & 0xFF);
    sdl_color.g = (Uint8)((color >> 8) & 0xFF);
    sdl_color.b = (Uint8)(color & 0xFF);
    sdl_color.unused = 0;

    /*
     * 统一渲染路径：合法 UTF-8（外部资产）直接使用；Xbox 源码内联 GBK 字面量
     * 先经内置码表重编码为 UTF-8。两条路径共用 TTF_RenderUTF8_Blended +
     * TTF_SizeUTF8，消除 TTF_RenderUNICODE_Blended / TTF_SizeUNICODE 分支在
     * Xenia 上的末字被裁问题（实测 GBK 分支即使全角补位仍缺尾字，UTF-8 分支
     * 尾字完整）。
     */
    std::string utf8_text;
    if (IsValidUtf8(text))
    {
        utf8_text = text;
    }
    else
    {
        utf8_text = GbkToUtf8Impl(text);
        if (utf8_text.empty())
            return NULL;
    }

    std::string render_text = utf8_text;
    /* 尾随全角空格给最后一个 CJK 字形的右 bearing 留出一整字宽位图空间。 */
    render_text += kFullWidthSpaceUtf8;

    SDL_Surface* surface = TTF_RenderUTF8_Blended(font, render_text.c_str(), sdl_color);
    int logical_w = 0;
    if (surface != NULL)
        TTF_SizeUTF8(font, utf8_text.c_str(), &logical_w, NULL);

    if (surface == NULL)
        return NULL;

    if (surface->w <= 0 || surface->h <= 0 || surface->format == NULL ||
        surface->pixels == NULL || surface->format->BytesPerPixel < 1 ||
        surface->format->BytesPerPixel > 4)
    {
        SDL_FreeSurface(surface);
        return NULL;
    }

    if (logical_w <= 0)
        logical_w = surface->w;

    /*
     * 纹理内容宽 = 逻辑文本宽 + 右侧 4 像素安全边距；surface 因尾随空格/全角补位
     * 通常更宽，超出安全边距的部分不拷贝，保持透明。
     */
    int content_w = logical_w + kTextRightPad;
    if (content_w > surface->w)
        content_w = surface->w;
    if (content_w <= 0)
    {
        SDL_FreeSurface(surface);
        return NULL;
    }

    /*
     * Xbox 360 纹理按 2 的幂创建，避免 NP2 线性纹理在真机/Xenia 上采样异常；
     * 内容之外的像素清零，UV 只映射内容区域（见 DrawTexturedQuadXbox）。
     */
    int tex_w = 1;
    int tex_h = 1;
    while (tex_w < content_w) tex_w <<= 1;
    while (tex_h < surface->h) tex_h <<= 1;

    /* usage=0：XDK 头文件未定义 D3DUSAGE_DYNAMIC，默认池纹理仍可 Lock 上传。 */
    IDirect3DTexture9* texture = NULL;
    if (FAILED(device_->CreateTexture((UINT)tex_w, (UINT)tex_h, 1, 0,
                                      D3DFMT_LIN_A8R8G8B8, D3DPOOL_DEFAULT, &texture, NULL)))
    {
        SDL_FreeSurface(surface);
        return NULL;
    }

    D3DLOCKED_RECT locked;
    if (FAILED(texture->LockRect(0, &locked, NULL, 0)))
    {
        texture->Release();
        SDL_FreeSurface(surface);
        return NULL;
    }

    memset(locked.pBits, 0, (size_t)locked.Pitch * (size_t)tex_h);

    if (SDL_LockSurface(surface) != 0)
    {
        texture->UnlockRect(0);
        texture->Release();
        SDL_FreeSurface(surface);
        return NULL;
    }

    for (int y = 0; y < surface->h; ++y)
    {
        const unsigned char* src_row =
            (const unsigned char*)surface->pixels + y * surface->pitch;
        unsigned int* dst_row =
            (unsigned int*)((unsigned char*)locked.pBits + y * locked.Pitch);

        for (int x = 0; x < content_w; ++x)
        {
            Uint32 pixel = ReadSurfacePixel(
                src_row + x * surface->format->BytesPerPixel,
                surface->format->BytesPerPixel);
            Uint8 r, g, b, a;
            SDL_GetRGBA(pixel, surface->format, &r, &g, &b, &a);
            dst_row[x] = SwizzleARGB(a, r, g, b);
        }
    }
    SDL_UnlockSurface(surface);

    texture->UnlockRect(0);

    int texture_w = logical_w;
    int texture_h = surface->h;
    SDL_FreeSurface(surface);

    if ((int)text_cache_.size() >= 128)
    {
        std::map<std::string, XboxTextEntry>::iterator oldest = text_cache_.begin();
        std::map<std::string, XboxTextEntry>::iterator scan = text_cache_.begin();
        for (; scan != text_cache_.end(); ++scan)
        {
            if (scan->second.last_used < oldest->second.last_used)
                oldest = scan;
        }
        if (oldest->second.texture != NULL)
            oldest->second.texture->Release();
        text_cache_.erase(oldest);
    }

    XboxTextEntry entry;
    entry.texture = texture;
    entry.width = texture_w;
    entry.height = texture_h;
    entry.tex_width = tex_w;
    entry.tex_height = tex_h;
    entry.last_used = ++text_tick_;
    text_cache_[key] = entry;

    if (out_width != NULL) *out_width = texture_w;
    if (out_height != NULL) *out_height = texture_h;
    if (out_tex_width != NULL) *out_tex_width = tex_w;
    if (out_tex_height != NULL) *out_tex_height = tex_h;
    return texture;
}

void D3D9Canvas::DrawTexturedQuadXbox(IDirect3DTexture9* texture,
                                      float x, float y, float w, float h,
                                      int tex_width, int tex_height,
                                      bool linear_filter)
{
    if (tex_width <= 0) tex_width = (int)w;
    if (tex_height <= 0) tex_height = (int)h;
    if (device_ == NULL || texture == NULL || text_vs_ == NULL ||
        text_ps_ == NULL || text_decl_ == NULL || width_ <= 0 || height_ <= 0 ||
        tex_width <= 0 || tex_height <= 0)
        return;

    float left = x / (float)width_ * 2.0f - 1.0f;
    float right = (x + w) / (float)width_ * 2.0f - 1.0f;
    float top = 1.0f - y / (float)height_ * 2.0f;
    float bottom = 1.0f - (y + h) / (float)height_ * 2.0f;
    float u1 = w / (float)tex_width;
    float v1 = h / (float)tex_height;

    /* 与 Windows 端 DrawTexture 相同：fan 顺时针序，避免右上角覆盖空洞。 */
    XboxTextVertex verts[4] =
    {
        { left,  top,    0.0f, 1.0f, 0.0f, 0.0f },
        { right, top,    0.0f, 1.0f, u1,   0.0f },
        { right, bottom, 0.0f, 1.0f, u1,   v1   },
        { left,  bottom, 0.0f, 1.0f, 0.0f, v1   }
    };

    device_->SetVertexDeclaration(text_decl_);
    device_->SetVertexShader(text_vs_);
    device_->SetPixelShader(text_ps_);
    device_->SetTexture(0, texture);
    device_->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    device_->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    DWORD filter = linear_filter ? D3DTEXF_LINEAR : D3DTEXF_POINT;
    device_->SetSamplerState(0, D3DSAMP_MINFILTER, filter);
    device_->SetSamplerState(0, D3DSAMP_MAGFILTER, filter);
    device_->SetSamplerState(0, D3DSAMP_MIPFILTER, linear_filter ? D3DTEXF_LINEAR : D3DTEXF_NONE);
    device_->SetRenderState(D3DRS_ZENABLE, FALSE);
    device_->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    device_->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    device_->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    device_->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    device_->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, verts, sizeof(XboxTextVertex));

    device_->SetTexture(0, NULL);
    device_->SetVertexShader(NULL);
    device_->SetPixelShader(NULL);
    InvalidateShapeState();
}
#endif /* _XBOX */
