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
 * 封面纹理 LRU 缓存：
 * - 按目录缓存 .dds/.png 文件存在性索引，消除大目录（数百~上千张封面）翻页时的重复 fopen 线性扫描；
 * - PNG 封面使用 LodePNG + zlib 解码并统一缩放到 256x256 ARGB32 直接上传纹理，绕开 D3DX 同步重滤镜开销；
 * - 交互模式下启用后台工作线程异步读盘解码并预取相邻页，主线程每帧仅做微秒级纹理上传，消除翻页卡顿。
 */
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

    /*
     * 异步请求封面加载：
     * - 若已在内存缓存中或目录索引确认文件不存在，则立即就绪并返回 true；
     * - 否则投递到后台线程排队解码并返回 false（high_priority=true 优先于预取队列）。
     */
    bool RequestAsync(const std::string& key,
                      const std::string& dds_path,
                      const std::string& png_path,
                      bool high_priority);

    /* 主线程每帧调用：将后台已解码完成的封面上传为 D3D9 纹理，最多处理 max_uploads 张。 */
    int PumpAsync(int max_uploads);

    /* 翻页或切换分类时取消尚未开始的旧排队任务。 */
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
    };

    struct DirIndex
    {
        std::set<std::string> files;
        bool complete;
        DirIndex() : complete(false) {}
    };

    struct AsyncRequest
    {
        std::string key;
        std::string dds_path;
        std::string png_path;
        bool resolved;
        std::string resolved_path;
        bool is_png;
        bool high_priority;
        unsigned long generation;

        AsyncRequest() : resolved(false), is_png(false), high_priority(false), generation(0) {}
    };

    struct AsyncResult
    {
        std::string key;
        unsigned long generation;
        bool ok;
        bool is_argb;
        bool high_priority;
        int width;
        int height;
        std::vector<uint32_t> argb;
        std::vector<unsigned char> raw_bytes;

        AsyncResult() : generation(0), ok(false), is_argb(false), high_priority(false), width(0), height(0) {}
    };

    void Touch(const std::string& key);
    void EvictIfNeeded();
    void ReleaseEntry(Entry& entry);
    void StoreEntry(const std::string& key, IDirect3DTexture9* texture, int width, int height);

    /* 目录存在性索引：返回是否需要尝试读取磁盘（complete 且双缺失时返回 false）。 */
    bool ResolveCoverPath(const std::string& dds_path,
                          const std::string& png_path,
                          bool* out_resolved,
                          std::string* out_path,
                          bool* out_is_png);
    const DirIndex& EnsureDirIndexed(const std::string& dir);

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
    std::map<std::string, DirIndex> dir_index_;
    CacheStats stats_;

    bool async_enabled_;
    bool worker_stop_;
    unsigned long generation_;
    CRITICAL_SECTION async_cs_;
    HANDLE worker_thread_;
    HANDLE worker_event_;
    std::deque<AsyncRequest> pending_high_;
    std::deque<AsyncRequest> pending_low_;
    std::set<std::string> inflight_keys_;
    std::deque<AsyncResult> completed_;
};
