#include "texture_lru_cache.h"
#include "log_util.h"
#include "pixel_swizzle.h"
#include "lodepng.h"
#include "zlib.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

#ifndef INVALID_FILE_ATTRIBUTES
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#endif

namespace
{
const int kCoverTexSize = 256;
const size_t kMaxReady = 4;
const DWORD kRapidDelayMs = 55;

std::string FoldAsciiLower(const std::string& s)
{
    std::string out(s);
    for (size_t i = 0; i < out.size(); ++i)
    {
        if (out[i] >= 'A' && out[i] <= 'Z')
            out[i] = (char)(out[i] + ('a' - 'A'));
    }
    return out;
}

void SplitDirAndName(const std::string& path, std::string* out_dir, std::string* out_name_lower)
{
    size_t pos = path.find_last_of("\\/");
    if (pos == std::string::npos)
    {
        *out_dir = "";
        *out_name_lower = FoldAsciiLower(path);
    }
    else
    {
        *out_dir = path.substr(0, pos + 1);
        *out_name_lower = FoldAsciiLower(path.substr(pos + 1));
    }
}

bool EndsWithIgnoreCase(const std::string& s, const char* suffix)
{
    size_t slen = strlen(suffix);
    if (s.size() < slen)
        return false;
    size_t off = s.size() - slen;
    for (size_t i = 0; i < slen; ++i)
    {
        char a = s[off + i];
        if (a >= 'A' && a <= 'Z') a = (char)(a + ('a' - 'A'));
        if (a != suffix[i])
            return false;
    }
    return true;
}

bool IsAbsentFilesystemError(DWORD error)
{
    return error == ERROR_FILE_NOT_FOUND ||
           error == ERROR_PATH_NOT_FOUND ||
           error == ERROR_NO_MORE_FILES ||
           error == ERROR_INVALID_DRIVE ||
           error == ERROR_NOT_READY ||
           error == ERROR_DEV_NOT_EXIST ||
           error == ERROR_BAD_NETPATH ||
           error == ERROR_BAD_PATHNAME ||
           error == ERROR_INVALID_NAME ||
           error == ERROR_DEVICE_NOT_CONNECTED ||
           error == ERROR_UNRECOGNIZED_VOLUME ||
           error == ERROR_NOT_SUPPORTED;
}

// Worker-local. Directly try visible art until a complete directory snapshot
// exists. Enumerate at most 64 names between priority/stop checks. A partial
// or failed scan can never turn a valid file into a permanent cache miss.
class CoverDirectories
{
    struct Index
    {
        std::set<std::string> files;
        bool complete, attempted;
        Index() : complete(false), attempted(false) {}
    };
    std::map<std::string, Index> dirs_;
    std::deque<std::string> todo_;
    HANDLE scan_;
    size_t names_;
    WIN32_FIND_DATAA file_;

public:
    CoverDirectories() : scan_(INVALID_HANDLE_VALUE), names_(0) {}
    ~CoverDirectories() { Reset(); }

    void Reset()
    {
        if (scan_ != INVALID_HANDLE_VALUE) FindClose(scan_);
        scan_ = INVALID_HANDLE_VALUE;
        todo_.clear();
        dirs_.clear();
        names_ = 0;
    }

    bool MayExist(const std::string& path)
    {
        if (path.empty()) return false;
        std::string dir, name;
        SplitDirAndName(path, &dir, &name);
        Index& idx = dirs_[dir];
        if (!idx.attempted)
        {
            idx.attempted = true;
            todo_.push_back(dir);
        }
        return !idx.complete || idx.files.count(name) != 0;
    }

    bool HasWork() const { return !todo_.empty(); }

    void Step()
    {
        const std::string& dir = todo_.front();
        Index& idx = dirs_[dir];
        if (scan_ == INVALID_HANDLE_VALUE)
        {
            scan_ = FindFirstFileA((dir + "*").c_str(), &file_);
            if (scan_ == INVALID_HANDLE_VALUE)
            {
                idx.complete = IsAbsentFilesystemError(GetLastError());
                todo_.pop_front();
                return;
            }
        }
        for (int i = 0; i < 64; ++i)
        {
            if (!(file_.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
            {
                std::string name = FoldAsciiLower(file_.cFileName);
                if (EndsWithIgnoreCase(name, ".png") || EndsWithIgnoreCase(name, ".dds"))
                {
                    if (names_ >= 65536) break; // Bound metadata on large libraries.
                    if (idx.files.insert(name).second) ++names_;
                }
            }
            if (!FindNextFileA(scan_, &file_))
            {
                idx.complete = GetLastError() == ERROR_NO_MORE_FILES;
                break;
            }
            if (i == 63) return;
        }
        FindClose(scan_);
        scan_ = INVALID_HANDLE_VALUE;
        todo_.pop_front();
    }
};

bool ReadWholeFile(const std::string& path, std::vector<unsigned char>* out_data, bool log_diag)
{
    static int diag_count = 0;
    if (path.empty() || out_data == NULL)
        return false;

    FILE* fp = fopen(path.c_str(), "rb");
    if (fp == NULL)
    {
        if (log_diag && diag_count < 32)
        {
            ++diag_count;
            printf("[lru] fopen failed: %s\n", path.c_str());
        }
        return false;
    }

    fseek(fp, 0, SEEK_END);
    long file_size = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (file_size <= 0 || file_size > 16L * 1024L * 1024L)
    {
        fclose(fp);
        if (log_diag && diag_count < 32)
        {
            ++diag_count;
            printf("[lru] invalid file size: %s (%ld)\n", path.c_str(), file_size);
        }
        return false;
    }

    out_data->resize((size_t)file_size);
    size_t read_len = fread(&(*out_data)[0], 1, (size_t)file_size, fp);
    fclose(fp);
    if ((long)read_len != file_size)
    {
        out_data->clear();
        if (log_diag && diag_count < 32)
        {
            ++diag_count;
            printf("[lru] read failed: %s (%d/%ld)\n", path.c_str(), (int)read_len, file_size);
        }
        return false;
    }
    return true;
}

bool HasPngSignature(const unsigned char* data, size_t size)
{
    static const unsigned char kSig[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
    return data != NULL && size >= 8 && memcmp(data, kSig, 8) == 0;
}

/* 使用已链接的优化版 C zlib inflate 替代 LodePNG 内置解压器，加快 Xbox 360 PowerPC 解码速度。 */
unsigned ZlibCustomDecompress(unsigned char** out, size_t* outsize,
                              const unsigned char* in, size_t insize,
                              const LodePNGDecompressSettings* settings)
{
    (void)settings;
    z_stream strm;
    memset(&strm, 0, sizeof(strm));
    strm.next_in = (Bytef*)in;
    strm.avail_in = (uInt)insize;
    if (inflateInit(&strm) != Z_OK)
        return 1;

    size_t cap = (*outsize > 0 && *out != NULL) ? *outsize : (insize * 4 + 4096);
    if (cap < 65536) cap = 65536;
    if (cap > 32u * 1024u * 1024u) cap = 32u * 1024u * 1024u;
    unsigned char* buf = (unsigned char*)realloc(*out, cap);
    if (buf == NULL)
    {
        inflateEnd(&strm);
        return 83;
    }

    size_t total = 0;
    int ret = Z_OK;
    while (ret == Z_OK)
    {
        if (total >= cap)
        {
            size_t next_cap = cap * 2;
            if (next_cap > 32u * 1024u * 1024u)
            {
                free(buf);
                *out = NULL;
                *outsize = 0;
                inflateEnd(&strm);
                return 83;
            }
            unsigned char* grown = (unsigned char*)realloc(buf, next_cap);
            if (grown == NULL)
            {
                free(buf);
                *out = NULL;
                *outsize = 0;
                inflateEnd(&strm);
                return 83;
            }
            buf = grown;
            cap = next_cap;
        }
        strm.next_out = (Bytef*)(buf + total);
        strm.avail_out = (uInt)(cap - total);
        ret = inflate(&strm, Z_NO_FLUSH);
        total = cap - strm.avail_out;
    }
    inflateEnd(&strm);
    if (ret != Z_STREAM_END)
    {
        free(buf);
        *out = NULL;
        *outsize = 0;
        return 1;
    }
    *out = buf;
    *outsize = total;
    return 0;
}

/*
 * 将 PNG 内存字节解码为 256x256 ARGB32（大端/小端均对齐 D3DFMT_LIN_A8R8G8B8 / D3DFMT_A8R8G8B8）：
 * - 原始即 256x256 时零缩放直接打包；
 * - 非 256x256（如 1024x768 或非方图）按居中方形裁剪 + 双线性采样至 256x256，
 *   兼顾画质、双端等比一致性与固定 256 KiB 显存占用。
 */
bool DecodePngCoverToArgb(const unsigned char* bytes, size_t size,
                          std::vector<uint32_t>* out_pixels,
                          int* out_width, int* out_height)
{
    if (!HasPngSignature(bytes, size) || out_pixels == NULL)
        return false;

    LodePNGState state;
    lodepng_state_init(&state);
    state.info_raw.colortype = LCT_RGBA;
    state.info_raw.bitdepth = 8;
    state.decoder.ignore_crc = 1;
    state.decoder.zlibsettings.ignore_adler32 = 1;
    state.decoder.zlibsettings.custom_zlib = ZlibCustomDecompress;

    unsigned char* rgba = NULL;
    unsigned w = 0, h = 0;
    // Reject oversized images before allocating their decompressed pixel buffer.
    if (lodepng_inspect(&w, &h, &state, bytes, size) != 0 ||
        w == 0 || h == 0 || w > 4096 || h > 4096)
    {
        lodepng_state_cleanup(&state);
        return false;
    }
    unsigned err = lodepng_decode(&rgba, &w, &h, &state, bytes, size);
    lodepng_state_cleanup(&state);
    if (err != 0 || rgba == NULL || w == 0 || h == 0 || w > 4096 || h > 4096)
    {
        if (rgba != NULL) free(rgba);
        return false;
    }

    const int dst_size = kCoverTexSize;
    out_pixels->resize((size_t)(dst_size * dst_size));
    uint32_t* dst = &(*out_pixels)[0];

    if (w == (unsigned)dst_size && h == (unsigned)dst_size)
    {
        const unsigned char* src = rgba;
        const size_t count = (size_t)dst_size * (size_t)dst_size;
        for (size_t i = 0; i < count; ++i)
        {
            dst[i] = SwizzleARGB(src[3], src[0], src[1], src[2]);
            src += 4;
        }
    }
    else
    {
        const unsigned side = (w < h) ? w : h;
        const unsigned ox = (w - side) / 2;
        const unsigned oy = (h - side) / 2;
        const float scale = (float)side / (float)dst_size;

        for (int y = 0; y < dst_size; ++y)
        {
            float fy = (float)oy + ((float)y + 0.5f) * scale - 0.5f;
            if (fy < 0.0f) fy = 0.0f;
            if (fy > (float)(h - 1)) fy = (float)(h - 1);
            int y0 = (int)fy;
            int y1 = (y0 + 1 < (int)h) ? (y0 + 1) : y0;
            float wy = fy - (float)y0;
            float iwy = 1.0f - wy;

            const unsigned char* row0 = rgba + (size_t)y0 * w * 4;
            const unsigned char* row1 = rgba + (size_t)y1 * w * 4;
            uint32_t* dst_row = dst + (size_t)y * dst_size;

            for (int x = 0; x < dst_size; ++x)
            {
                float fx = (float)ox + ((float)x + 0.5f) * scale - 0.5f;
                if (fx < 0.0f) fx = 0.0f;
                if (fx > (float)(w - 1)) fx = (float)(w - 1);
                int x0 = (int)fx;
                int x1 = (x0 + 1 < (int)w) ? (x0 + 1) : x0;
                float wx = fx - (float)x0;
                float iwx = 1.0f - wx;

                const unsigned char* p00 = row0 + (size_t)x0 * 4;
                const unsigned char* p10 = row0 + (size_t)x1 * 4;
                const unsigned char* p01 = row1 + (size_t)x0 * 4;
                const unsigned char* p11 = row1 + (size_t)x1 * 4;

                float w00 = iwx * iwy;
                float w10 = wx * iwy;
                float w01 = iwx * wy;
                float w11 = wx * wy;

                unsigned char r = (unsigned char)(p00[0] * w00 + p10[0] * w10 + p01[0] * w01 + p11[0] * w11 + 0.5f);
                unsigned char g = (unsigned char)(p00[1] * w00 + p10[1] * w10 + p01[1] * w01 + p11[1] * w11 + 0.5f);
                unsigned char b = (unsigned char)(p00[2] * w00 + p10[2] * w10 + p01[2] * w01 + p11[2] * w11 + 0.5f);
                unsigned char a = (unsigned char)(p00[3] * w00 + p10[3] * w10 + p01[3] * w01 + p11[3] * w11 + 0.5f);
                dst_row[x] = SwizzleARGB(a, r, g, b);
            }
        }
    }

    free(rgba);
    if (out_width != NULL) *out_width = dst_size;
    if (out_height != NULL) *out_height = dst_size;
    return true;
}
} /* namespace */

TextureLRUCache::TextureLRUCache()
    : device_(NULL), capacity_(64),
      async_enabled_(false), worker_stop_(false), generation_(1),
      worker_thread_(NULL), worker_event_(NULL), scheduled_at_(0), rapid_(false),
      peak_ready_(0), stale_(0)
{
    InitializeCriticalSection(&async_cs_);
    if (!QueryPerformanceFrequency(&frequency_)) frequency_.QuadPart = 0;
}

TextureLRUCache::~TextureLRUCache()
{
    Shutdown();
    DeleteCriticalSection(&async_cs_);
}

void TextureLRUCache::Init(IDirect3DDevice9* device, int capacity)
{
    Shutdown();
    device_ = device;
    capacity_ = (capacity > 0) ? capacity : 64;
    stats_ = CacheStats();
    peak_ready_ = stale_ = 0;
}

void TextureLRUCache::EnableAsync(bool enable)
{
    if (enable && device_ != NULL)
    {
        async_enabled_ = true;
        StartWorker();
    }
    else
    {
        async_enabled_ = false;
        StopWorker();
    }
}

void TextureLRUCache::SetPinnedKeys(const std::set<std::string>& keys)
{
    pinned_keys_ = keys;
}

void TextureLRUCache::StartWorker()
{
    if (worker_thread_ != NULL)
        return;

    EnterCriticalSection(&async_cs_);
    worker_stop_ = false;
    LeaveCriticalSection(&async_cs_);

    if (worker_event_ == NULL)
        worker_event_ = CreateEventA(NULL, FALSE, FALSE, NULL);
    if (worker_event_ == NULL)
    {
        async_enabled_ = false;
        return;
    }

    worker_thread_ = CreateThread(NULL, 128 * 1024, WorkerThreadProc, this, 0, NULL);
    if (worker_thread_ == NULL)
    {
        CloseHandle(worker_event_);
        worker_event_ = NULL;
        async_enabled_ = false;
        return;
    }

#ifdef _XBOX
    /* 固定到物理核心 2（HW 4），避免与主渲染线程（Core 0）和 GPU 命令线程（Core 1）争用。 */
    XSetThreadProcessor(worker_thread_, 4);
#endif
    SetThreadPriority(worker_thread_, THREAD_PRIORITY_BELOW_NORMAL);
}

void TextureLRUCache::StopWorker()
{
    if (worker_thread_ != NULL)
    {
        EnterCriticalSection(&async_cs_);
        worker_stop_ = true;
        LeaveCriticalSection(&async_cs_);
        SetEvent(worker_event_);
        // The worker borrows this object's queues and lock until it actually exits.
        WaitForSingleObject(worker_thread_, INFINITE);
        CloseHandle(worker_thread_);
        worker_thread_ = NULL;
    }
    if (worker_event_ != NULL)
    {
        CloseHandle(worker_event_);
        worker_event_ = NULL;
    }
    CancelPendingAsync();
}

DWORD WINAPI TextureLRUCache::WorkerThreadProc(LPVOID param)
{
    TextureLRUCache* self = (TextureLRUCache*)param;
    if (self != NULL)
        self->WorkerLoop();
    return 0;
}

void TextureLRUCache::WorkerLoop()
{
    CoverDirectories dirs;
    unsigned long local_generation = 0;
    for (;;)
    {
        EnterCriticalSection(&async_cs_);
        if (worker_stop_)
        {
            LeaveCriticalSection(&async_cs_);
            return;
        }
        if (local_generation != generation_)
        {
            local_generation = generation_;
            LeaveCriticalSection(&async_cs_);
            dirs.Reset();
            continue;
        }

        DWORD wait_ms = INFINITE;
        // Stop reading ahead while a large DDS payload awaits upload.
        if (!pending_.empty() && completed_.size() < kMaxReady &&
            (completed_.empty() || completed_.back().dds.size() <= 256 * 1024))
        {
            DWORD age = GetTickCount() - scheduled_at_;
            DWORD delay = rapid_ ? kRapidDelayMs : 0;
            wait_ms = age < delay ? delay - age : 0;
        }
        if (wait_ms != 0)
        {
            bool scan = pending_.empty() && !wanted_.empty() && dirs.HasWork();
            LeaveCriticalSection(&async_cs_);
            if (scan) dirs.Step();
            else WaitForSingleObject(worker_event_, wait_ms);
            continue;
        }

        CoverRequest req = pending_.front();
        pending_.pop_front();
        reading_ = req.key;
        LeaveCriticalSection(&async_cs_);

        std::list<AsyncResult> ready;
        ready.push_back(AsyncResult(req));
        AsyncResult& result = ready.front();
        if (!dirs.MayExist(req.dds_path) || !ReadWholeFile(req.dds_path, &result.dds, false))
        {
            std::vector<unsigned char> png;
            if (dirs.MayExist(req.png_path) && ReadWholeFile(req.png_path, &png, false))
                DecodePngCoverToArgb(&png[0], png.size(), &result.argb, NULL, NULL);
        }

        EnterCriticalSection(&async_cs_);
        reading_.clear();
        if (worker_stop_ || local_generation != generation_ || !wanted_.count(req.key))
            ++stale_;
        else
        {
            completed_.splice(completed_.end(), ready);
            if (completed_.size() > peak_ready_) peak_ready_ = (unsigned)completed_.size();
        }
        LeaveCriticalSection(&async_cs_);
    }
}

void TextureLRUCache::ReleaseEntry(Entry& entry)
{
    if (entry.texture != NULL)
    {
#ifdef _XBOX
        entry.texture->BlockUntilNotBusy();
#endif
        entry.texture->Release();
        entry.texture = NULL;
        ++stats_.released;
    }
}

void TextureLRUCache::Touch(Entry& entry)
{
    if (entry.position != order_.begin())
        order_.splice(order_.begin(), order_, entry.position);
}

void TextureLRUCache::EvictIfNeeded()
{
    while ((int)entries_.size() > capacity_ && !order_.empty())
    {
        /* 从最旧端寻找第一个未被当前页固定的条目进行淘汰，确保屏幕在用纹理绝不悬空。 */
        std::list<std::string>::iterator victim = order_.end();
        std::list<std::string>::iterator it = order_.end();
        while (it != order_.begin())
        {
            --it;
            if (pinned_keys_.find(*it) == pinned_keys_.end())
            {
                victim = it;
                break;
            }
        }
        if (victim == order_.end())
            break;

        const std::string oldest = *victim;
        order_.erase(victim);
        std::map<std::string, Entry>::iterator mit = entries_.find(oldest);
        if (mit != entries_.end())
        {
            ReleaseEntry(mit->second);
            entries_.erase(mit);
        }
    }
}

void TextureLRUCache::StoreEntry(const std::string& key, IDirect3DTexture9* texture,
                                 int width, int height)
{
    std::map<std::string, Entry>::iterator existing = entries_.find(key);
    if (existing != entries_.end())
    {
        if (texture != NULL && texture != existing->second.texture)
            texture->Release();
        Touch(existing->second);
        return;
    }

    Entry entry;
    entry.texture = texture;
    entry.width = width;
    entry.height = height;
    order_.push_front(key);
    entry.position = order_.begin();
    entries_[key] = entry;
    EvictIfNeeded();
}

IDirect3DTexture9* TextureLRUCache::CreateTextureFromArgb(const uint32_t* pixels,
                                                          int width, int height)
{
    if (device_ == NULL || pixels == NULL || width <= 0 || height <= 0)
        return NULL;

    IDirect3DTexture9* texture = NULL;
    HRESULT hr = device_->CreateTexture(
        (UINT)width, (UINT)height, 1, 0,
#ifdef _XBOX
        D3DFMT_LIN_A8R8G8B8, D3DPOOL_DEFAULT,
#else
        D3DFMT_A8R8G8B8, D3DPOOL_MANAGED,
#endif
        &texture, NULL);
    if (FAILED(hr) || texture == NULL)
        return NULL;

    D3DLOCKED_RECT locked;
    if (FAILED(texture->LockRect(0, &locked, NULL, 0)))
    {
        texture->Release();
        return NULL;
    }

    const size_t row_bytes = (size_t)width * 4;
    if (locked.pBits == NULL || (size_t)locked.Pitch < row_bytes)
    {
        texture->UnlockRect(0);
        texture->Release();
        return NULL;
    }

    if ((size_t)locked.Pitch == row_bytes)
    {
        memcpy(locked.pBits, pixels, row_bytes * (size_t)height);
    }
    else
    {
        for (int y = 0; y < height; ++y)
        {
            memcpy((unsigned char*)locked.pBits + (size_t)y * (size_t)locked.Pitch,
                   pixels + (size_t)y * (size_t)width, row_bytes);
        }
    }
    texture->UnlockRect(0);
    ++stats_.created;
    return texture;
}

IDirect3DTexture9* TextureLRUCache::CreateTextureFromMemoryD3DX(const unsigned char* data,
                                                                size_t size,
                                                                const char* diag_label,
                                                                int* out_width,
                                                                int* out_height)
{
    if (device_ == NULL || data == NULL || size == 0)
        return NULL;

    static int diag_count = 0;
    IDirect3DTexture9* texture = NULL;
    HRESULT hr = D3DXCreateTextureFromFileInMemoryEx(
        device_, data, (UINT)size,
        D3DX_DEFAULT, D3DX_DEFAULT, 1, 0,
        D3DFMT_UNKNOWN, D3DPOOL_DEFAULT,
        D3DX_FILTER_LINEAR | D3DX_FILTER_MIRROR,
        D3DX_FILTER_LINEAR | D3DX_FILTER_MIRROR,
        0, NULL, NULL, &texture);

    if (FAILED(hr) || texture == NULL)
    {
        if (diag_count < 32)
        {
            ++diag_count;
            printf("[lru] d3dx load failed: %s (hr=0x%08X)\n",
                   diag_label ? diag_label : "", (unsigned int)hr);
        }
        LJLog(LOG_LEVEL_WARN, "cover load failed", "%s (hr=0x%08X)",
              diag_label ? diag_label : "", (unsigned int)hr);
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

IDirect3DTexture9* TextureLRUCache::LoadTextureFile(const std::string& path,
                                                    int* out_width, int* out_height)
{
    if (path.empty() || device_ == NULL)
        return NULL;

    std::vector<unsigned char> file_data;
    if (!ReadWholeFile(path, &file_data, true))
        return NULL;

    return CreateTextureFromMemoryD3DX(&file_data[0], file_data.size(),
                                       path.c_str(), out_width, out_height);
}

IDirect3DTexture9* TextureLRUCache::LoadCoverFileSync(const std::string& path, bool is_png,
                                                      int* out_width, int* out_height)
{
    if (path.empty() || device_ == NULL)
        return NULL;

    std::vector<unsigned char> file_data;
    if (!ReadWholeFile(path, &file_data, false))
        return NULL;

    if (is_png)
    {
        std::vector<uint32_t> argb;
        int w = 0, h = 0;
        if (DecodePngCoverToArgb(&file_data[0], file_data.size(), &argb, &w, &h))
        {
            IDirect3DTexture9* tex = CreateTextureFromArgb(&argb[0], w, h);
            if (tex != NULL)
            {
                if (out_width != NULL) *out_width = w;
                if (out_height != NULL) *out_height = h;
                return tex;
            }
        }
    }

    if (is_png) return NULL;
    return CreateTextureFromMemoryD3DX(&file_data[0], file_data.size(),
                                       path.c_str(), out_width, out_height);
}

bool TextureLRUCache::TryGetCachedInfo(const std::string& key, TextureInfo* out_info)
{
    std::map<std::string, Entry>::iterator it = entries_.find(key);
    if (it == entries_.end())
        return false;

    ++stats_.hit;
    Touch(it->second);
    if (out_info != NULL)
    {
        out_info->texture = it->second.texture;
        out_info->width = it->second.width;
        out_info->height = it->second.height;
    }
    return true;
}

void TextureLRUCache::Schedule(const std::vector<CoverRequest>& requests, bool rapid)
{
    if (!async_enabled_) return;
    std::set<std::string> wanted;
    std::vector<CoverRequest> missing;
    missing.reserve(requests.size());
    for (size_t i = 0; i < requests.size(); ++i)
    {
        const CoverRequest& req = requests[i];
        if (!entries_.count(req.key) && wanted.insert(req.key).second)
            missing.push_back(req);
    }

    std::list<AsyncResult> discarded;
    EnterCriticalSection(&async_cs_);
    scheduled_at_ = GetTickCount();
    rapid_ = rapid;
    wanted_.swap(wanted);
    std::set<std::string> retained;
    for (std::list<AsyncResult>::iterator it = completed_.begin(); it != completed_.end(); )
    {
        std::list<AsyncResult>::iterator current = it++;
        if (wanted_.count(current->request.key))
            retained.insert(current->request.key);
        else
        {
            discarded.splice(discarded.end(), completed_, current);
            ++stale_;
        }
    }
    pending_.clear();
    for (size_t i = 0; i < missing.size(); ++i)
        if (missing[i].key != reading_ && !retained.count(missing[i].key))
            pending_.push_back(missing[i]);
    LeaveCriticalSection(&async_cs_);
    SetEvent(worker_event_);
}

bool TextureLRUCache::PumpAsync(int max_uploads, double budget_ms)
{
    if (!async_enabled_ || max_uploads <= 0 || !device_) return false;
    bool redraw = false;
    int uploads = 0;
    LARGE_INTEGER start, now;
    bool timed = false;
    // Keep pixel buffers out of the lock and avoid copying them on batch growth.
    for (size_t n = 0; n < kMaxReady && uploads < max_uploads; ++n)
    {
        std::list<AsyncResult> batch;
        EnterCriticalSection(&async_cs_);
        if (completed_.empty())
        {
            LeaveCriticalSection(&async_cs_);
            break;
        }
        std::list<AsyncResult>::iterator next = completed_.begin();
        for (std::list<AsyncResult>::iterator it = next; it != completed_.end(); ++it)
        {
            if (pinned_keys_.count(it->request.key)) { next = it; break; }
        }
        batch.splice(batch.end(), completed_, next);
        LeaveCriticalSection(&async_cs_);
        SetEvent(worker_event_);

        if (!timed && frequency_.QuadPart > 0) timed = QueryPerformanceCounter(&start) != 0;
        AsyncResult& item = batch.front();
        CoverRequest& req = item.request;
        IDirect3DTexture9* texture = NULL;
        int w = 0, h = 0;
        if (!item.argb.empty())
        {
            ++uploads;
            w = h = kCoverTexSize;
            texture = CreateTextureFromArgb(&item.argb[0], w, h);
        }
        else if (!item.dds.empty())
        {
            ++uploads;
            texture = CreateTextureFromMemoryD3DX(&item.dds[0], item.dds.size(),
                                                 req.key.c_str(), &w, &h);
        }

        if (!texture && !item.dds.empty() && !req.png_path.empty())
        {
            // D3DX rejected the DDS. Retry PNG on the worker, never on this thread.
            ++stats_.fallbacks;
            req.dds_path.clear();
            const bool visible = pinned_keys_.count(req.key) != 0;
            EnterCriticalSection(&async_cs_);
            if (visible) pending_.push_front(req);
            else pending_.push_back(req);
            LeaveCriticalSection(&async_cs_);
            SetEvent(worker_event_);
        }
        else
        {
            ++stats_.miss;
            StoreEntry(req.key, texture, w, h);
            if (pinned_keys_.count(req.key)) redraw = true;
        }

        if (timed && QueryPerformanceCounter(&now))
        {
            double elapsed = 1000.0 * (now.QuadPart - start.QuadPart) / frequency_.QuadPart;
            if (elapsed > stats_.peak_pump_ms) stats_.peak_pump_ms = elapsed;
            if (elapsed >= budget_ms)
            {
                ++stats_.budget_stops;
                break;
            }
        }
    }
    if ((unsigned)uploads > stats_.peak_uploads) stats_.peak_uploads = uploads;
    return redraw;
}

void TextureLRUCache::CancelPendingAsync()
{
    std::list<AsyncResult> discarded;
    EnterCriticalSection(&async_cs_);
    pending_.clear();
    wanted_.clear();
    completed_.swap(discarded);
    LeaveCriticalSection(&async_cs_);
}

IDirect3DTexture9* TextureLRUCache::Get(const std::string& key,
                                        const std::string& dds_path,
                                        const std::string& png_path)
{
    std::map<std::string, Entry>::iterator it = entries_.find(key);
    if (it != entries_.end())
    {
        ++stats_.hit;
        Touch(it->second);
        return it->second.texture;
    }

    ++stats_.miss;

    int width = 0;
    int height = 0;
    IDirect3DTexture9* texture = NULL;

    texture = LoadCoverFileSync(dds_path, false, &width, &height);
    if (!texture)
        texture = LoadCoverFileSync(png_path, true, &width, &height);

    // Cache missing artwork too, bounded by the same LRU. A library refresh
    // invalidates both kinds of entry so newly copied artwork shows up.
    StoreEntry(key, texture, width, height);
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
    EnterCriticalSection(&async_cs_);
    stats.peak_ready = peak_ready_;
    stats.stale = stale_;
    LeaveCriticalSection(&async_cs_);
    return stats;
}

void TextureLRUCache::Clear()
{
    std::list<AsyncResult> discarded;
    EnterCriticalSection(&async_cs_);
    ++generation_;
    pending_.clear();
    wanted_.clear();
    reading_.clear();
    completed_.swap(discarded);
    LeaveCriticalSection(&async_cs_);
    if (worker_event_) SetEvent(worker_event_);

    for (std::map<std::string, Entry>::iterator it = entries_.begin();
         it != entries_.end(); ++it)
    {
        ReleaseEntry(it->second);
    }
    entries_.clear();
    order_.clear();
    pinned_keys_.clear();
}

void TextureLRUCache::Shutdown()
{
    async_enabled_ = false;
    StopWorker();
    Clear();
    device_ = NULL;
}
