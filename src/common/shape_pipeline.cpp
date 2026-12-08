#include "shape_pipeline.h"
#include "log_util.h"

#include <string.h>

#ifndef _XBOX
#include <d3dx9.h>
#else
#include <d3dx9.h>
#endif

/* 编译期布局断言：ShapeVertex 必须为 20 字节（float4 + D3DCOLOR）。 */
typedef char ShapeVertexSizeCheck[(sizeof(ShapeVertex) == 20) ? 1 : -1];

namespace
{
const char* kShapeShaderSrc =
    "struct VS_IN { float4 pos : POSITION; float4 color : COLOR0; };\n"
    "struct VS_OUT { float4 pos : POSITION; float4 color : TEXCOORD0; };\n"
    "float4 g_proj : register(c0);\n"
    "VS_OUT main_vs(VS_IN input)\n"
    "{\n"
    "    VS_OUT output;\n"
    "    output.pos = float4(input.pos.x * g_proj.x + g_proj.z,\n"
    "                        input.pos.y * g_proj.y + g_proj.w,\n"
    "                        input.pos.z, 1.0f);\n"
    "    output.color = input.color;\n"
    "    return output;\n"
    "}\n"
    "float4 main_ps(float4 color : TEXCOORD0) : COLOR0\n"
    "{\n"
    "    return color;\n"
    "}\n";

const char* kShapeShaderBad =
    "this is intentionally broken hlsl source for failure injection\n";

ID3DXBuffer* CompileShaderStage(const char* source, const char* entry,
                                const char* profile)
{
    ID3DXBuffer* code = NULL;
    ID3DXBuffer* errors = NULL;
    HRESULT hr = D3DXCompileShader(source, (UINT)strlen(source), NULL, NULL,
                                   entry, profile, 0, &code, &errors, NULL);
    if (errors != NULL)
        errors->Release();
    if (FAILED(hr))
        return NULL;
    return code;
}
} /* namespace */

ShapePipeline::ShapePipeline()
    : device_(NULL), shape_vs_(NULL), shape_ps_(NULL), shape_decl_(NULL),
      ready_(false), dirty_(true), render_states_applied_(false),
      backend_(SHAPE_BACKEND_FIXED), width_(0), height_(0)
{
    proj_[0] = 0.0f;
    proj_[1] = 0.0f;
    proj_[2] = -1.0f;
    proj_[3] = 1.0f;
}

ShapePipeline::~ShapePipeline()
{
    Shutdown();
}

bool ShapePipeline::Init(IDirect3DDevice9* device, int width, int height,
                         ShapeBackend backend, bool force_fail)
{
    Shutdown();

    device_ = device;
    backend_ = backend;
    SetViewport(width, height);

    resource_stats_.created_this = 0;
    resource_stats_.released_this = 0;
    resource_stats_.ready = false;
    resource_stats_.backend = backend;

    if (backend == SHAPE_BACKEND_FIXED)
    {
        /* 固定管线由 D3D9Canvas 直接提交，无需创建可编程对象。 */
        return true;
    }

    if (device_ == NULL || width <= 0 || height <= 0)
    {
        LJLog(LOG_LEVEL_ERROR, "shape shader compile failed", "invalid device or viewport");
        return false;
    }

    const char* source = force_fail ? kShapeShaderBad : kShapeShaderSrc;

    /* profile 尝试序列：Xbox vs_3_0/ps_3_0；Windows vs_3_0/ps_3_0 -> vs_2_0/ps_2_0。 */
    const char* vs_profiles[3] = { "vs_3_0", "vs_2_0", NULL };
    const char* ps_profiles[3] = { "ps_3_0", "ps_2_0", NULL };

    ID3DXBuffer* vs_code = NULL;
    ID3DXBuffer* ps_code = NULL;
    int used_profile = -1;

    for (int i = 0; i < 2; ++i)
    {
        vs_code = CompileShaderStage(source, "main_vs", vs_profiles[i]);
        if (vs_code == NULL)
            continue;
        ps_code = CompileShaderStage(source, "main_ps", ps_profiles[i]);
        if (ps_code == NULL)
        {
            vs_code->Release();
            vs_code = NULL;
            continue;
        }
        used_profile = i;
        break;
    }

    if (vs_code == NULL || ps_code == NULL || used_profile < 0)
    {
        LJLog(LOG_LEVEL_ERROR, "shape shader compile failed", "all profiles failed");
        return false;
    }

    HRESULT hr_vs = device_->CreateVertexShader((const DWORD*)vs_code->GetBufferPointer(),
                                                &shape_vs_);
    HRESULT hr_ps = device_->CreatePixelShader((const DWORD*)ps_code->GetBufferPointer(),
                                               &shape_ps_);
    vs_code->Release();
    ps_code->Release();

    if (FAILED(hr_vs) || FAILED(hr_ps))
    {
        LJLog(LOG_LEVEL_ERROR, "shape shader compile failed", "CreateVertex/PixelShader failed");
        ReleaseObjects();
        return false;
    }
    ++resource_stats_.created_this;

    D3DVERTEXELEMENT9 decl[] =
    {
        { 0, 0,  D3DDECLTYPE_FLOAT4,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
        { 0, 16, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR,    0 },
        D3DDECL_END()
    };
    if (FAILED(device_->CreateVertexDeclaration(decl, &shape_decl_)))
    {
        LJLog(LOG_LEVEL_ERROR, "shape shader compile failed", "CreateVertexDeclaration failed");
        ReleaseObjects();
        return false;
    }
    ++resource_stats_.created_this;

    /* VS 与 PS 各计 1，加上声明共 3 个对象。 */
    resource_stats_.created_this = 3;
    resource_stats_.created_total += 3;
    resource_stats_.ready = true;
    ready_ = true;
    dirty_ = true;
    render_states_applied_ = false;

    LJLog(LOG_LEVEL_INFO, "shape pipeline ready", "profile=%s", vs_profiles[used_profile]);
    return true;
}

void ShapePipeline::ReleaseObjects()
{
    if (shape_decl_ != NULL)
    {
        shape_decl_->Release();
        shape_decl_ = NULL;
        ++resource_stats_.released_this;
        ++resource_stats_.released_total;
    }
    if (shape_vs_ != NULL)
    {
        shape_vs_->Release();
        shape_vs_ = NULL;
        ++resource_stats_.released_this;
        ++resource_stats_.released_total;
    }
    if (shape_ps_ != NULL)
    {
        shape_ps_->Release();
        shape_ps_ = NULL;
        ++resource_stats_.released_this;
        ++resource_stats_.released_total;
    }
}

void ShapePipeline::Shutdown()
{
    ReleaseObjects();
    device_ = NULL;
    ready_ = false;
    dirty_ = true;
    render_states_applied_ = false;
    resource_stats_.ready = false;
}

void ShapePipeline::SetViewport(int width, int height)
{
    width_ = width;
    height_ = height;
    if (width > 0 && height > 0)
    {
        proj_[0] = 2.0f / (float)width;
        proj_[1] = -2.0f / (float)height;
        proj_[2] = -1.0f;
        proj_[3] = 1.0f;
    }
    dirty_ = true;
}

bool ShapePipeline::IsReady() const
{
    return ready_;
}

ShapeBackend ShapePipeline::Backend() const
{
    return backend_;
}

void ShapePipeline::InvalidateState()
{
    dirty_ = true;
}

void ShapePipeline::ApplyRenderStatesOnce()
{
    if (render_states_applied_ || device_ == NULL)
        return;

    device_->SetRenderState(D3DRS_ZENABLE, FALSE);
    device_->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    device_->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    device_->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    device_->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    frame_stats_.render_state_sets += 5;
    render_states_applied_ = true;
}

void ShapePipeline::EnsureState()
{
    if (!dirty_ || device_ == NULL)
        return;

    ApplyRenderStatesOnce();
    device_->SetVertexDeclaration(shape_decl_);
    ++frame_stats_.decl_sets;
    device_->SetVertexShader(shape_vs_);
    ++frame_stats_.vs_sets;
    device_->SetPixelShader(shape_ps_);
    ++frame_stats_.ps_sets;
    device_->SetVertexShaderConstantF(0, proj_, 1);
    device_->SetTexture(0, NULL);
    dirty_ = false;
}

void ShapePipeline::NoteDraw(int count)
{
    if (count <= 0)
        return;

    frame_stats_.vertices += (unsigned long)count;
    ++frame_stats_.calls;
    if ((unsigned long)count > frame_stats_.max_vertices_per_call)
        frame_stats_.max_vertices_per_call = (unsigned long)count;
}

void ShapePipeline::DrawFan(const ShapeVertex* vertices, int count)
{
    if (vertices == NULL || count < 3)
        return;

    NoteDraw(count);

    if (backend_ == SHAPE_BACKEND_FIXED)
        return;

    if (!ready_ || device_ == NULL)
        return;

    EnsureState();
    device_->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, count - 2, vertices, sizeof(ShapeVertex));
}

void ShapePipeline::DrawList(const ShapeVertex* vertices, int count)
{
    if (vertices == NULL || count < 3)
        return;

    NoteDraw(count);

    if (backend_ == SHAPE_BACKEND_FIXED)
        return;

    if (!ready_ || device_ == NULL)
        return;

    EnsureState();
    device_->DrawPrimitiveUP(D3DPT_TRIANGLELIST, count / 3, vertices, sizeof(ShapeVertex));
}

ShapeFrameStats ShapePipeline::FrameStats() const
{
    return frame_stats_;
}

ShapeResourceStats ShapePipeline::ResourceStats() const
{
    ShapeResourceStats stats = resource_stats_;
    stats.ready = ready_;
    return stats;
}

void ShapePipeline::ResetFrameStats()
{
    frame_stats_ = ShapeFrameStats();
}

void ShapePipeline::Transform(float logical_x, float logical_y,
                              int width, int height,
                              float* out_x, float* out_y)
{
    if (out_x != NULL)
        *out_x = (width > 0) ? (logical_x / (float)width * 2.0f - 1.0f) : -1.0f;
    if (out_y != NULL)
        *out_y = (height > 0) ? (1.0f - logical_y / (float)height * 2.0f) : 1.0f;
}

const char* ShapePipeline::ShaderSource()
{
    return kShapeShaderSrc;
}