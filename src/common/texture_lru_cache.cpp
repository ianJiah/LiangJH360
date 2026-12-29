#include "texture_lru_cache.h"
#include "log_util.h"

#include <stdio.h>
#include <vector>

#ifndef INVALID_FILE_ATTRIBUTES
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#endif

TextureLRUCache::TextureLRUCache()
    : device_(NULL), capacity_(24)
{
}

TextureLRUCache::~TextureLRUCache()
{
    Shutdown();
}

void TextureLRUCache::Init(IDirect3DDevice9* device, int capacity)
{
    Shutdown();
    device_ = device;
    capacity_ = (capacity > 0) ? capacity : 24;
}

void TextureLRUCache::ReleaseEntry(Entry& entry)
{
    if (entry.texture != NULL)
    {
        entry.texture->Release();
        entry.texture = NULL;
        ++stats_.released;
    }
}

void TextureLRUCache::Touch(const std::string& key)
{
    std::list<std::string>::iterator it = order_.begin();
    while (it != order_.end())
    {
        if (*it == key)
        {
            order_.erase(it);
            break;
        }
        ++it;
    }
    order_.push_front(key);
}

void TextureLRUCache::EvictIfNeeded()
{
    while ((int)entries_.size() > capacity_ && !order_.empty())
    {
        const std::string& oldest = order_.back();
        std::map<std::string, Entry>::iterator it = entries_.find(oldest);
        if (it != entries_.end())
        {
            ReleaseEntry(it->second);
            entries_.erase(it);
        }
        order_.pop_back();
    }
}

IDirect3DTexture9* TextureLRUCache::LoadTextureFile(const std::string& path,
                                                    int* out_width, int* out_height)
{
    if (path.empty() || device_ == NULL)
        return NULL;

    /* 诊断限流：前 32 次失败打印到 stdout（Xenia 控制台可见；Xenia 下 LJLog 不落盘）。 */
    static int diag_count = 0;
    bool log_diag = (diag_count < 32);

    /* 注意：不要用 GetFileAttributesA 做存在性前置检查——Xenia 的
     * NtQueryAttributesFile 不可用（2026-12-08 实测：封面访问在 Xenia 日志
     * 中零 ResolvePath 痕迹、FileExists 恒 false），fopen（NtCreateFile）才是
     * 双端可靠的存在性判断；文件不存在时下方 fopen 失败并输出诊断。 */

    /*
     * 先读入内存，再走 D3DXCreateTextureFromFileInMemoryEx：
     * 纹理池用 D3DPOOL_DEFAULT（GetTextTexture 同款，Xenia/真机已验证）。
     * 2026-12-08 方向 A 定案：封面/ROM 文件名 ASCII 化，规避 Xenia/XDK CRT
     * 对非 ASCII 路径（ANSI 与宽字符通道均）打开失败的模拟层缺陷。
     */
    FILE* fp = fopen(path.c_str(), "rb");
    if (fp == NULL)
    {
        if (log_diag)
        {
            ++diag_count;
            printf("[lru] fopen failed: %s\n", path.c_str());
        }
        return NULL;
    }

    fseek(fp, 0, SEEK_END);
    long file_size = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (file_size <= 0)
    {
        fclose(fp);
        if (log_diag)
        {
            ++diag_count;
            printf("[lru] empty file: %s\n", path.c_str());
        }
        return NULL;
    }

    std::vector<unsigned char> file_data((size_t)file_size);
    size_t read_len = fread(&file_data[0], 1, (size_t)file_size, fp);
    fclose(fp);
    if ((long)read_len != file_size)
    {
        if (log_diag)
        {
            ++diag_count;
            printf("[lru] read failed: %s (%d/%ld)\n", path.c_str(),
                   (int)read_len, file_size);
        }
        return NULL;
    }

    IDirect3DTexture9* texture = NULL;
    HRESULT hr = D3DXCreateTextureFromFileInMemoryEx(
        device_, &file_data[0], (UINT)read_len,
        D3DX_DEFAULT, D3DX_DEFAULT, 1, 0,
        D3DFMT_UNKNOWN, D3DPOOL_DEFAULT,
        D3DX_FILTER_TRIANGLE | D3DX_FILTER_MIRROR,
        D3DX_FILTER_TRIANGLE | D3DX_FILTER_MIRROR,
        0, NULL, NULL, &texture);

    if (FAILED(hr) || texture == NULL)
    {
        if (log_diag)
        {
            ++diag_count;
            printf("[lru] d3dx load failed: %s (hr=0x%08X)\n",
                   path.c_str(), (unsigned int)hr);
        }
        LJLog(LOG_LEVEL_WARN, "cover load failed", "%s (hr=0x%08X)",
              path.c_str(), (unsigned int)hr);
        return NULL;
    }

    D3DSURFACE_DESC desc;
    if (SUCCEEDED(texture->GetLevelDesc(0, &desc)))
    {
        if (out_width != NULL) *out_width = (int)desc.Width;
        if (out_height != NULL) *out_height = (int)desc.Height;
    }

    ++stats_.created;
    return texture;
}

IDirect3DTexture9* TextureLRUCache::Get(const std::string& key,
                                        const std::string& dds_path,
                                        const std::string& png_path)
{
    std::map<std::string, Entry>::iterator it = entries_.find(key);
    if (it != entries_.end())
    {
        ++stats_.hit;
        Touch(key);
        return it->second.texture;
    }

    ++stats_.miss;

    int width = 0;
    int height = 0;
    IDirect3DTexture9* texture = LoadTextureFile(dds_path, &width, &height);
    if (texture == NULL)
        texture = LoadTextureFile(png_path, &width, &height);

    // Cache missing artwork too, bounded by the same LRU. A library refresh
    // invalidates both kinds of entry so newly copied artwork shows up.
    Entry entry;
    entry.texture = texture;
    entry.width = width;
    entry.height = height;
    entries_[key] = entry;
    order_.push_front(key);
    EvictIfNeeded();

    return texture;
}

bool TextureLRUCache::GetInfo(const std::string& key,
                              const std::string& dds_path,
                              const std::string& png_path,
                              TextureInfo* out_info)
{
    if (out_info == NULL)
        return false;

    IDirect3DTexture9* texture = Get(key, dds_path, png_path);
    if (texture == NULL)
        return false;

    std::map<std::string, Entry>::const_iterator it = entries_.find(key);
    if (it == entries_.end())
        return false;

    out_info->texture = texture;
    out_info->width = it->second.width;
    out_info->height = it->second.height;
    return true;
}

void TextureLRUCache::LoadWindow(const std::vector<std::string>& keys,
                                 const std::vector<std::string>& dds_paths,
                                 const std::vector<std::string>& png_paths)
{
    size_t count = keys.size();
    if (dds_paths.size() < count) count = dds_paths.size();
    if (png_paths.size() < count) count = png_paths.size();

    for (size_t i = 0; i < count; ++i)
        Get(keys[i], dds_paths[i], png_paths[i]);
}

CacheStats TextureLRUCache::Stats() const
{
    CacheStats stats = stats_;
    stats.entries = (int)entries_.size();
    return stats;
}

void TextureLRUCache::Clear()
{
    for (std::map<std::string, Entry>::iterator it = entries_.begin();
         it != entries_.end(); ++it)
    {
        ReleaseEntry(it->second);
    }
    entries_.clear();
    order_.clear();
}

void TextureLRUCache::Shutdown()
{
    Clear();
    device_ = NULL;
}