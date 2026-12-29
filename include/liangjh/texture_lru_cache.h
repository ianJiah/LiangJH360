#pragma once

#include <string>
#include <vector>
#include <map>
#include <list>

#ifdef _XBOX
#include <xtl.h>
#include <d3d9.h>
#else
#include <windows.h>
#include <d3d9.h>
#include <d3dx9.h>
#endif

struct CacheStats
{
    int  entries;
    long hit;
    long miss;
    long created;
    long released;

    CacheStats() : entries(0), hit(0), miss(0), created(0), released(0) {}
};

struct TextureInfo
{
    IDirect3DTexture9* texture;
    int width;
    int height;

    TextureInfo() : texture(NULL), width(0), height(0) {}
};

/*
 * 封面纹理 LRU 缓存：固定容量（默认 24），覆盖当前页 8 + 上一页 8 + 下一页 8。
 * 加载优先级：.dds（DXT1）→ .png；失败降级为占位并记录 cover load failed。
 */
class TextureLRUCache
{
public:
    TextureLRUCache();
    ~TextureLRUCache();

    void Init(IDirect3DDevice9* device, int capacity);

    /* 取纹理；未命中自动加载；均失败返回 NULL。 */
    IDirect3DTexture9* Get(const std::string& key,
                           const std::string& dds_path,
                           const std::string& png_path);

    /* 取纹理及原始尺寸（供等比裁剪绘制）。 */
    bool GetInfo(const std::string& key,
                 const std::string& dds_path,
                 const std::string& png_path,
                 TextureInfo* out_info);

    /* 三屏窗口预取：keys/dds/png 三个数组按下标对应。 */
    void LoadWindow(const std::vector<std::string>& keys,
                    const std::vector<std::string>& dds_paths,
                    const std::vector<std::string>& png_paths);

    CacheStats Stats() const;
    void Clear();
    void Shutdown();

    /* 单文件直载（绕过缓存，供存档缩略图等一次性预览场景）。 */
    IDirect3DTexture9* LoadTextureFile(const std::string& path, int* out_width, int* out_height);

private:
    struct Entry
    {
        IDirect3DTexture9* texture;
        int width;
        int height;
    };

    void Touch(const std::string& key);
    void EvictIfNeeded();
    void ReleaseEntry(Entry& entry);

    IDirect3DDevice9* device_;
    int capacity_;
    std::map<std::string, Entry> entries_;
    std::list<std::string> order_; /* front = 最近使用 */
    CacheStats stats_;
};