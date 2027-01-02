#pragma once

#include <stdint.h>
#include <deque>
#include <list>
#include <map>
#include <set>
#include <string>
#include <vector>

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
    unsigned peak_ready, stale, fallbacks, peak_uploads, budget_stops;
    double peak_pump_ms;

    CacheStats() : entries(0), hit(0), miss(0), created(0), released(0),
        peak_ready(0), stale(0), fallbacks(0), peak_uploads(0), budget_stops(0),
        peak_pump_ms(0) {}
};

struct TextureInfo
{
    IDirect3DTexture9* texture;
    int width;
    int height;

    TextureInfo() : texture(NULL), width(0), height(0) {}
};

// Published in display order. Visible entries precede speculative reads.
struct CoverRequest
{
    std::string key, dds_path, png_path;
    CoverRequest(const std::string& k, const std::string& dds,
                 const std::string& png)
        : key(k), dds_path(dds), png_path(png) {}
};

// One background reader owns the directory index and decoder.
// Only the render thread touches D3D, the LRU and borrowed texture pointers.
class TextureLRUCache
{
public:
    TextureLRUCache();
    ~TextureLRUCache();

    void Init(IDirect3DDevice9* device, int capacity);

    /* 启用或停用后台异步解码线程（需在 Init 之后调用；无头/自测模式可保持关闭）。 */
    void EnableAsync(bool enable);
    bool IsAsyncEnabled() const { return async_enabled_; }

    /* 固定当前可见页的封面键，避免相邻页预取时误淘汰屏幕上正在绘制的纹理。 */
    void SetPinnedKeys(const std::set<std::string>& keys);

    /* 仅查询内存缓存（零磁盘 I/O）；命中（含已缓存的缺图记录）返回 true。 */
    bool TryGetCachedInfo(const std::string& key, TextureInfo* out_info);

    // Atomically replace the working set, retaining useful decodes across page turns.
    void Schedule(const std::vector<CoverRequest>& requests, bool rapid);
    bool PumpAsync(int max_uploads, double budget_ms);
    void CancelPendingAsync();

    /* 取纹理；未命中自动同步加载；均失败返回 NULL。 */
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
        std::list<std::string>::iterator position;
    };

    struct AsyncResult
    {
        CoverRequest request;
        std::vector<uint32_t> argb;
        std::vector<unsigned char> dds;
        explicit AsyncResult(const CoverRequest& req) : request(req) {}
    };

    void Touch(Entry& entry);
    void EvictIfNeeded();
    void ReleaseEntry(Entry& entry);
    void StoreEntry(const std::string& key, IDirect3DTexture9* texture, int width, int height);

    IDirect3DTexture9* CreateTextureFromArgb(const uint32_t* pixels, int width, int height);
    IDirect3DTexture9* CreateTextureFromMemoryD3DX(const unsigned char* data, size_t size,
                                                   const char* diag_label,
                                                   int* out_width, int* out_height);
    IDirect3DTexture9* LoadCoverFileSync(const std::string& path, bool is_png,
                                         int* out_width, int* out_height);

    void StartWorker();
    void StopWorker();
    void WorkerLoop();
    static DWORD WINAPI WorkerThreadProc(LPVOID param);

    IDirect3DDevice9* device_;
    int capacity_;
    std::map<std::string, Entry> entries_;
    std::list<std::string> order_; /* front = 最近使用 */
    std::set<std::string> pinned_keys_;
    LARGE_INTEGER frequency_;
    CacheStats stats_;

    bool async_enabled_;
    bool worker_stop_;
    unsigned long generation_;
    mutable CRITICAL_SECTION async_cs_;
    HANDLE worker_thread_;
    HANDLE worker_event_;
    // Shared only under async_cs_. Never hold it across I/O, decode, GPU work or waits.
    std::deque<CoverRequest> pending_;
    std::set<std::string> wanted_;
    std::string reading_;
    std::list<AsyncResult> completed_;
    DWORD scheduled_at_;
    bool rapid_;
    unsigned peak_ready_, stale_;
};
