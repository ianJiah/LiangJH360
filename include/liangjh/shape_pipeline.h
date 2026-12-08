#pragma once

#ifdef _XBOX
#include <xtl.h>
#include <d3d9.h>
#else
#include <windows.h>
#include <d3d9.h>
#endif

/* 形状绘制后端。Windows 默认 FIXED（零回归），Xbox 使用 HLSL。 */
enum ShapeBackend
{
    SHAPE_BACKEND_FIXED = 0,
    SHAPE_BACKEND_HLSL  = 1
};

/* 形状管线顶点：逻辑屏幕坐标 + ARGB 顶点色，20 字节。 */
struct ShapeVertex
{
    float    x;
    float    y;
    float    z;
    float    w;
    D3DCOLOR color;
};

struct ShapeFrameStats
{
    unsigned long vertices;
    unsigned long calls;
    unsigned long max_vertices_per_call;
    unsigned long decl_sets;
    unsigned long vs_sets;
    unsigned long ps_sets;
    unsigned long render_state_sets;

    ShapeFrameStats()
        : vertices(0), calls(0), max_vertices_per_call(0),
          decl_sets(0), vs_sets(0), ps_sets(0), render_state_sets(0)
    {
    }
};

struct ShapeResourceStats
{
    int          created_this;
    int          released_this;
    int          created_total;
    int          released_total;
    bool         ready;
    ShapeBackend backend;

    ShapeResourceStats()
        : created_this(0), released_this(0), created_total(0),
          released_total(0), ready(false), backend(SHAPE_BACKEND_FIXED)
    {
    }
};

/*
 * 形状绘制管线：独立于文字/封面管线的 VS/PS/顶点声明。
 * 只负责对象、状态、批次提交、统计与降级，不感知 UI 语义。
 */
class ShapePipeline
{
public:
    ShapePipeline();
    ~ShapePipeline();

    bool Init(IDirect3DDevice9* device, int width, int height,
              ShapeBackend backend, bool force_fail);
    void Shutdown();
    void SetViewport(int width, int height);

    bool IsReady() const;
    ShapeBackend Backend() const;

    /* 文字/纹理绘制返回后调用：下一次形状绘制前重设声明/VS/PS/常量。 */
    void InvalidateState();

    void DrawFan(const ShapeVertex* vertices, int count);
    void DrawList(const ShapeVertex* vertices, int count);

    /* 仅统计一次绘制（fixed 后端由画布直接提交时使用）。 */
    void NoteDraw(int count);

    ShapeFrameStats FrameStats() const;
    ShapeResourceStats ResourceStats() const;
    void ResetFrameStats();

    /* 纯函数：逻辑坐标 -> 裁剪空间（与 VS 公式逐字一致）。 */
    static void Transform(float logical_x, float logical_y,
                          int width, int height,
                          float* out_x, float* out_y);
    static const char* ShaderSource();

private:
    void EnsureState();
    void ApplyRenderStatesOnce();
    void ReleaseObjects();

    IDirect3DDevice9*           device_;
    IDirect3DVertexShader9*     shape_vs_;
    IDirect3DPixelShader9*      shape_ps_;
    IDirect3DVertexDeclaration9* shape_decl_;
    bool                        ready_;
    bool                        dirty_;
    bool                        render_states_applied_;
    ShapeBackend                backend_;
    int                         width_;
    int                         height_;
    float                       proj_[4];
    ShapeFrameStats             frame_stats_;
    ShapeResourceStats          resource_stats_;
};