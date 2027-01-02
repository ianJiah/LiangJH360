#pragma once

/*
 * Windows 编译单元统一 UTF-8 打包窄字符字面量；XDK 编译器不支持该 pragma
 * （C4068），Xbox 端字面量为本地 GBK，由 d3d9_canvas.cpp 的内置 GBK 码表转换。
 */
#if defined(_MSC_VER) && !defined(_XBOX)
#pragma execution_character_set("utf-8")
#endif

#ifdef _XBOX
#include <xtl.h>
#include <d3d9.h>
#else
#include <windows.h>
#include <d3d9.h>
#include <d3dx9.h>
#endif

#include <stdint.h>
#include <string>
#include <map>
#include <vector>

#include "shape_pipeline.h"

/* Xbox 360 SDL_ttf 字体句柄前置声明，避免 Windows 端引入 SDL 头。 */
#ifdef _XBOX
typedef struct _TTF_Font TTF_Font;
#endif

/* Xbox 360 XDK 没有 GDI DrawText 的 DT_* 常量；Windows 端由 winuser.h 提供。 */
#ifndef DT_CENTER
#define DT_LEFT       0x0000
#define DT_CENTER     0x0001
#define DT_RIGHT      0x0002
#define DT_TOP        0x0000
#define DT_VCENTER    0x0004
#define DT_SINGLELINE 0x0020
#define DT_END_ELLIPSIS 0x00008000
#endif


/*
 * 轻量 D3D9 2D 画布：负责主海报墙所需的圆角矩形、描边、外发光与文字绘制。
 * 坐标使用 1280x720 逻辑像素，窗口/后缓冲由 Init 决定。
 */
class D3D9Canvas
{
public:
    D3D9Canvas();
    ~D3D9Canvas();

    bool Init(HWND hwnd, int width, int height, bool windowed);
    void Shutdown();

    IDirect3DDevice9* Device() const { return device_; }
    int Width() const { return width_; }
    int Height() const { return height_; }

    void BeginFrame(D3DCOLOR clear_color);
    void EndFrame();

    void FillRoundedRect(float x, float y, float w, float h, float radius, D3DCOLOR color);
    void FillSoftShadowRect(float x, float y, float w, float h, float radius,
                            float spread, D3DCOLOR color);
    void DrawRoundedRectOutline(float x, float y, float w, float h, float radius,
                                float thickness, D3DCOLOR color);
    void DrawGlowRoundedRect(float x, float y, float w, float h, float radius,
                             float thickness, D3DCOLOR color,
                             int glow_layers, float glow_spread);
    /* 用背景色抗锯齿楔形遮罩圆化矩形四角（适合给封面纹理加圆角）。 */
    void DrawRoundedCornerCutout(float x, float y, float w, float h, float radius,
                                 D3DCOLOR fill_color);

    /*
     * size 取 20/24/26/34/64 附近；text 优先视为 UTF-8。
     * Windows 端全部为 UTF-8；Xbox 端外部资产为 UTF-8，源码内联字面量仍为 GBK，
     * 渲染层按 IsValidUtf8 自动分流，不做无条件代码页转码。
     */
    void DrawText(int size, const char* text, const RECT& rect,
                  D3DCOLOR color, UINT format);

    /* 绘制封面纹理到指定矩形（tint 参与调制，通常用 ARGB(255,255,255,255)）。 */
    void DrawTexture(IDirect3DTexture9* texture, float x, float y, float w, float h,
                     D3DCOLOR tint);

    /* 探针页使用的纯色三角形原语（内部走当前形状后端）。 */
    void FillTriangle(float x0, float y0, float x1, float y1,
                      float x2, float y2, D3DCOLOR color);

    /* 形状后端选择：必须在 Init 之前调用；Windows 默认 FIXED 保证零回归。 */
    void SetShapeBackend(ShapeBackend backend);
    void SetShapeForceCompileFail(bool force_fail);

    /* 形状统计读取（BeginFrame 重置帧内计数）。 */
    ShapeFrameStats FrameShapeStats() const;
    ShapeResourceStats ShapeResources() const;
    void DumpShapeStats(int frame_index) const;
    void DumpShapeTotals() const;

    /* 将当前后缓冲保存为 PNG（Windows 调试用）。 */
    bool SaveScreenshot(const char* file_path);

private:
    struct CanvasPoint
    {
        float x;
        float y;
    };

    // XYZRHW + diffuse has the same layout as the HLSL shape input.
    typedef ShapeVertex Vertex;
    std::vector<Vertex> scratch_;

    static void BuildRoundedPath(float x, float y, float w, float h, float radius,
                                 CanvasPoint* out_points, int points_per_corner,
                                 int* out_count);
    void DrawTriangleFan(const Vertex* vertices, int count);
    void DrawTriangleList(const Vertex* vertices, int count);

    void InitShapePipeline();
    void ShutdownShapePipeline();
    void InvalidateShapeState();
    void NoteShapeDraw(int count);

    IDirect3D9*       d3d_;
    IDirect3DDevice9* device_;
    int               width_;
    int               height_;
    ShapePipeline     shape_pipeline_;
    ShapeBackend      shape_backend_;
    bool              shape_force_fail_;

#ifdef _XBOX
    struct XboxTextEntry
    {
        IDirect3DTexture9* texture;
        int width;
        int height;
        int content_width;
        int tex_width;
        int tex_height;
        unsigned long last_used;
    };

    void InitXboxText();
    void ShutdownXboxText();
    IDirect3DTexture9* GetTextTexture(int size, const char* text,
                                      D3DCOLOR color, int* out_width, int* out_height,
                                      int* out_content_width,
                                      int* out_tex_width, int* out_tex_height);
    void DrawTexturedQuadXbox(IDirect3DTexture9* texture,
                              float x, float y, float w, float h,
                              int tex_width = 0, int tex_height = 0,
                              bool linear_filter = false);

    TTF_Font* fonts_[5];
    std::vector<unsigned char> font_data_;
    IDirect3DVertexShader9* text_vs_;
    IDirect3DPixelShader9* text_ps_;
    IDirect3DVertexDeclaration9* text_decl_;
    std::map<std::string, XboxTextEntry> text_cache_;
    unsigned long text_tick_;
#endif

#ifndef _XBOX
    ID3DXFont*        font_20_;
    ID3DXFont*        font_24_;
    ID3DXFont*        font_26_;
    ID3DXFont*        font_34_;
    ID3DXFont*        font_64_;
#endif
};
