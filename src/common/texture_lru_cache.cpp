#include "texture_lru_cache.h"
#include "log_util.h"

#include <stdio.h>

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
    if (GetFileAttributesA(path.c_str()) == INVALID_FILE_ATTRIBUTES)
        return NULL;

    IDirect3DTexture9* texture = NULL;
    HRESULT hr = D3DXCreateTextureFromFileExA(
        device_, path.c_str(),
        D3DX_DEFAULT, D3DX_DEFAULT, 1, 0,
        D3DFMT_UNKNOWN, D3DPOOL_MANAGED,
        D3DX_FILTER_TRIANGLE | D3DX_FILTER_MIRROR,
        D3DX_FILTER_TRIANGLE | D3DX_FILTER_MIRROR,
        0, NULL, NULL, &texture);

    if (FAILED(hr) || texture == NULL)
    {
        LJLog(LOG_LEVEL_WARN, "cover load failed", "%s (hr=0x%08X)", path.c_str(), (unsigned int)hr);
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

    if (texture == NULL)
        return NULL;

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

void TextureLRUCache::Shutdown()
{
    for (std::map<std::string, Entry>::iterator it = entries_.begin();
         it != entries_.end(); ++it)
    {
        ReleaseEntry(it->second);
    }
    entries_.clear();
    order_.clear();
    device_ = NULL;
}