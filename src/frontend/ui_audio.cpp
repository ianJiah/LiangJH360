#include "ui_audio.h"

#include "cross_platform_endian.h"
#include "log_util.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <vector>

#ifdef _XBOX
#include <xtl.h>
#include <xaudio2.h>
#else
#include <windows.h>
#include <mmsystem.h>
#endif

extern "C" {
#include <formats/rmp3.h>
}

namespace
{
static const double kPi = 3.14159265358979323846;
static const int kSfxSampleRate = 44100;
static const int kSfxRingCount = 4;
static const int kSfxMaxSamples = 4608;
static const int kBgmRingCount = 4;
static const int kBgmChunkFrames = 4096;
static const size_t kMp3InputWindow = 16384;
static const int kMp3DecodeFrames = 1152;
static const DWORD kMoveCooldownMs = 24;

enum BgmKind
{
    BGM_NONE = 0,
    BGM_MP3,
    BGM_WAV
};

double EnvelopeCosine(int index, int total, int attack_samples)
{
    if (total <= 0)
        return 0.0;
    double env = 1.0;
    if (index < attack_samples && attack_samples > 0)
        env = (double)index / (double)attack_samples;
    double t = (double)index / (double)total;
    return env * pow(1.0 - t, 1.8);
}

void BuildToneMove(std::vector<short>* out)
{
    const int samples = (kSfxSampleRate * 36) / 1000;
    out->resize(samples);
    double phase = 0.0;
    for (int i = 0; i < samples; ++i)
    {
        double progress = (double)i / (double)samples;
        double freq = 520.0 + 160.0 * progress;
        phase += 2.0 * kPi * freq / (double)kSfxSampleRate;
        double sample = sin(phase) * 0.85 + sin(phase * 2.0) * 0.15;
        double amp = 7800.0 * EnvelopeCosine(i, samples, (kSfxSampleRate * 3) / 1000);
        (*out)[i] = (short)(sample * amp);
    }
}

void BuildToneConfirm(std::vector<short>* out)
{
    const int samples = (kSfxSampleRate * 96) / 1000;
    const int split = (kSfxSampleRate * 38) / 1000;
    out->resize(samples);
    double phase1 = 0.0;
    double phase2 = 0.0;
    for (int i = 0; i < samples; ++i)
    {
        phase1 += 2.0 * kPi * 523.25 / (double)kSfxSampleRate;
        phase2 += 2.0 * kPi * 659.25 / (double)kSfxSampleRate;
        double v1 = (i < split + 800)
            ? sin(phase1) * EnvelopeCosine(i, split + 800, 120)
            : 0.0;
        double v2 = (i >= split)
            ? (sin(phase2) * 0.85 + sin(phase2 * 2.0) * 0.15) *
              EnvelopeCosine(i - split, samples - split, 120)
            : 0.0;
        (*out)[i] = (short)((v1 * 0.65 + v2 * 0.95) * 9000.0);
    }
}

void BuildToneBack(std::vector<short>* out)
{
    const int samples = (kSfxSampleRate * 72) / 1000;
    out->resize(samples);
    double phase = 0.0;
    for (int i = 0; i < samples; ++i)
    {
        double progress = (double)i / (double)samples;
        double freq = 540.0 - 150.0 * progress;
        phase += 2.0 * kPi * freq / (double)kSfxSampleRate;
        double sample = sin(phase) * 0.9 + sin(phase * 2.0) * 0.1;
        double amp = 8200.0 * EnvelopeCosine(i, samples, 120);
        (*out)[i] = (short)(sample * amp);
    }
}

bool ParseWavHeader(FILE* fp, unsigned int* out_rate, unsigned int* out_ch,
                    long* out_data_offset, unsigned long* out_data_bytes)
{
    unsigned char riff[12];
    if (fread(riff, 1, 12, fp) != 12)
        return false;
    if (memcmp(riff, "RIFF", 4) != 0 || memcmp(riff + 8, "WAVE", 4) != 0)
        return false;

    bool got_fmt = false;
    bool got_data = false;
    unsigned int format_tag = 0;
    unsigned int bits_per_sample = 0;
    unsigned int channels = 0;
    unsigned int sample_rate = 0;
    long data_offset = 0;
    unsigned long data_bytes = 0;

    for (int guard = 0; guard < 32; ++guard)
    {
        unsigned char chunk_hdr[8];
        if (fread(chunk_hdr, 1, 8, fp) != 8)
            break;

        unsigned long chunk_size = LJ_ReadLE32(chunk_hdr + 4);
        if (memcmp(chunk_hdr, "fmt ", 4) == 0 && chunk_size >= 16)
        {
            unsigned char fmt[16];
            if (fread(fmt, 1, 16, fp) != 16)
                return false;
            format_tag = LJ_ReadLE16(fmt);
            channels = LJ_ReadLE16(fmt + 2);
            sample_rate = (unsigned int)LJ_ReadLE32(fmt + 4);
            bits_per_sample = LJ_ReadLE16(fmt + 14);
            got_fmt = true;

            long remaining = (long)chunk_size - 16L;
            if (remaining > 0 && fseek(fp, remaining, SEEK_CUR) != 0)
                return false;
        }
        else if (memcmp(chunk_hdr, "data", 4) == 0)
        {
            data_offset = ftell(fp);
            data_bytes = chunk_size;
            got_data = true;
            break;
        }
        else
        {
            long skip = (long)(chunk_size + (chunk_size & 1u));
            if (fseek(fp, skip, SEEK_CUR) != 0)
                return false;
        }
    }

    if (!got_fmt || !got_data || format_tag != 1 || bits_per_sample != 16)
        return false;
    if ((channels != 1 && channels != 2) || sample_rate == 0 || data_bytes < 4)
        return false;

    if (fseek(fp, data_offset, SEEK_SET) != 0)
        return false;

    *out_rate = sample_rate;
    *out_ch = channels;
    *out_data_offset = data_offset;
    *out_data_bytes = data_bytes;
    return true;
}

void FillWaveFormat(WAVEFORMATEX* wfx, unsigned int rate, unsigned int channels)
{
    memset(wfx, 0, sizeof(WAVEFORMATEX));
    wfx->wFormatTag = WAVE_FORMAT_PCM;
    wfx->nChannels = (WORD)channels;
    wfx->nSamplesPerSec = (DWORD)rate;
    wfx->wBitsPerSample = 16;
    wfx->nBlockAlign = (WORD)(channels * 2);
    wfx->nAvgBytesPerSec = (DWORD)(rate * channels * 2);
}
} /* namespace */

struct UiAudio::Impl
{
    std::vector<short> tones[3];
    DWORD last_move_tick;

    /* 背景音乐流状态 */
    BgmKind bgm_kind;
    std::string bgm_path;
    FILE* bgm_file;
    unsigned int bgm_rate;
    unsigned int bgm_ch;
    long wav_data_offset;
    unsigned long wav_data_bytes;
    unsigned long wav_pos;

    rmp3_stream_t* mp3_stream;
    unsigned char mp3_in[kMp3InputWindow];
    size_t mp3_in_filled;
    short mp3_decode[kMp3DecodeFrames * 2];
    std::vector<short> bgm_pending;

    bool device_open;
    int sfx_cursor;
    std::vector<short> sfx_ring[kSfxRingCount];
    int bgm_cursor;
    std::vector<short> bgm_ring[kBgmRingCount];

#ifdef _XBOX
    IXAudio2* xa;
    IXAudio2MasteringVoice* master_voice;
    IXAudio2SourceVoice* sfx_voice;
    IXAudio2SourceVoice* bgm_voice;
#else
    HWAVEOUT sfx_wo;
    HWAVEOUT bgm_wo;
    WAVEHDR sfx_hdr[kSfxRingCount];
    WAVEHDR bgm_hdr[kBgmRingCount];
#endif

    Impl()
        : last_move_tick(0),
          bgm_kind(BGM_NONE),
          bgm_file(NULL),
          bgm_rate(0),
          bgm_ch(0),
          wav_data_offset(0),
          wav_data_bytes(0),
          wav_pos(0),
          mp3_stream(NULL),
          mp3_in_filled(0),
          device_open(false),
          sfx_cursor(0),
          bgm_cursor(0)
    {
        memset(mp3_in, 0, sizeof(mp3_in));
        memset(mp3_decode, 0, sizeof(mp3_decode));
        for (int i = 0; i < kSfxRingCount; ++i)
            sfx_ring[i].resize(kSfxMaxSamples, 0);
#ifdef _XBOX
        xa = NULL;
        master_voice = NULL;
        sfx_voice = NULL;
        bgm_voice = NULL;
#else
        sfx_wo = NULL;
        bgm_wo = NULL;
        memset(sfx_hdr, 0, sizeof(sfx_hdr));
        memset(bgm_hdr, 0, sizeof(bgm_hdr));
#endif
    }

    ~Impl()
    {
        CloseDevices();
        CloseBgmStream();
    }

    void CloseBgmStream()
    {
        if (mp3_stream != NULL)
        {
            rmp3_stream_free(mp3_stream);
            mp3_stream = NULL;
        }
        if (bgm_file != NULL)
        {
            fclose(bgm_file);
            bgm_file = NULL;
        }
        mp3_in_filled = 0;
        bgm_pending.clear();
        bgm_kind = BGM_NONE;
        bgm_path.clear();
        bgm_rate = 0;
        bgm_ch = 0;
        wav_data_offset = 0;
        wav_data_bytes = 0;
        wav_pos = 0;
    }

    size_t FillMp3Input()
    {
        if (bgm_file == NULL || mp3_in_filled >= kMp3InputWindow)
            return 0;
        size_t space = kMp3InputWindow - mp3_in_filled;
        size_t got = fread(mp3_in + mp3_in_filled, 1, space, bgm_file);
        mp3_in_filled += got;
        return got;
    }

    bool RewindMp3()
    {
        if (bgm_file == NULL || mp3_stream == NULL)
            return false;
        if (fseek(bgm_file, 0, SEEK_SET) != 0)
            return false;
        rmp3_stream_reset(mp3_stream);
        rmp3_stream_set_out_s16(mp3_stream, mp3_decode, kMp3DecodeFrames);
        mp3_in_filled = 0;
        return true;
    }

    bool OpenBgmStream(const std::string& asset_dir)
    {
        CloseBgmStream();

        std::string mp3_path = asset_dir + "assets\\music\\menu.mp3";
        FILE* fp = fopen(mp3_path.c_str(), "rb");
        if (fp != NULL)
        {
            rmp3_stream_t* stream = rmp3_stream_new();
            if (stream != NULL)
            {
                bgm_file = fp;
                mp3_stream = stream;
                rmp3_stream_set_out_s16(mp3_stream, NULL, 0);
                mp3_in_filled = 0;
                FillMp3Input();

                unsigned int ch = 0;
                unsigned int hz = 0;
                for (int steps = 0; steps < 64; ++steps)
                {
                    size_t read = 0;
                    size_t wrote = 0;
                    rmp3_stream_set_in(mp3_stream, mp3_in, mp3_in_filled);
                    int r = rmp3_stream_process(mp3_stream, &read, &wrote);
                    if (read > 0 && read <= mp3_in_filled)
                    {
                        memmove(mp3_in, mp3_in + read, mp3_in_filled - read);
                        mp3_in_filled -= read;
                    }
                    if (rmp3_stream_info(mp3_stream, &ch, &hz) && hz > 0 && ch > 0)
                        break;
                    if (r == RMP3_STREAM_NEED_IN)
                    {
                        if (FillMp3Input() == 0 && feof(bgm_file))
                            rmp3_stream_set_eof(mp3_stream);
                    }
                    else if (r != RMP3_STREAM_OK)
                    {
                        break;
                    }
                }

                if (hz > 0 && (ch == 1 || ch == 2) && RewindMp3())
                {
                    bgm_kind = BGM_MP3;
                    bgm_path = mp3_path;
                    bgm_rate = hz;
                    bgm_ch = ch;
                    LJLog(LOG_LEVEL_INFO, "ui_audio", "menu BGM MP3: %s (%u Hz, %u ch)",
                          mp3_path.c_str(), bgm_rate, bgm_ch);
                    return true;
                }
            }
            else
            {
                fclose(fp);
            }
            CloseBgmStream();
        }

        std::string wav_path = asset_dir + "assets\\music\\menu.wav";
        fp = fopen(wav_path.c_str(), "rb");
        if (fp != NULL)
        {
            unsigned int hz = 0;
            unsigned int ch = 0;
            long data_off = 0;
            unsigned long data_bytes = 0;
            if (ParseWavHeader(fp, &hz, &ch, &data_off, &data_bytes))
            {
                bgm_file = fp;
                bgm_kind = BGM_WAV;
                bgm_path = wav_path;
                bgm_rate = hz;
                bgm_ch = ch;
                wav_data_offset = data_off;
                wav_data_bytes = data_bytes;
                wav_pos = 0;
                LJLog(LOG_LEVEL_INFO, "ui_audio", "menu BGM WAV: %s (%u Hz, %u ch)",
                      wav_path.c_str(), bgm_rate, bgm_ch);
                return true;
            }
            fclose(fp);
        }

        LJLog(LOG_LEVEL_INFO, "ui_audio", "no menu.mp3/menu.wav found, BGM disabled");
        return false;
    }

    size_t FillBgmBuffer(short* dst, size_t target_frames)
    {
        if (bgm_kind == BGM_NONE || bgm_file == NULL || bgm_ch == 0)
            return 0;

        const size_t target_samples = target_frames * bgm_ch;
        size_t written_samples = 0;

        if (bgm_kind == BGM_WAV)
        {
            unsigned char raw[4096];
            while (written_samples < target_samples)
            {
                unsigned long remaining_bytes = wav_data_bytes - wav_pos;
                if (remaining_bytes < 2)
                {
                    if (fseek(bgm_file, wav_data_offset, SEEK_SET) != 0)
                        break;
                    wav_pos = 0;
                    remaining_bytes = wav_data_bytes;
                }

                size_t want_bytes = (target_samples - written_samples) * 2;
                if (want_bytes > sizeof(raw))
                    want_bytes = sizeof(raw);
                if (want_bytes > remaining_bytes)
                    want_bytes = (size_t)remaining_bytes;
                want_bytes &= ~(size_t)1;
                if (want_bytes == 0)
                    break;

                size_t got = fread(raw, 1, want_bytes, bgm_file);
                if (got < 2)
                {
                    if (fseek(bgm_file, wav_data_offset, SEEK_SET) != 0)
                        break;
                    wav_pos = 0;
                    continue;
                }

                got &= ~(size_t)1;
                wav_pos += (unsigned long)got;
                size_t sample_cnt = got / 2;
                for (size_t i = 0; i < sample_cnt; ++i)
                {
                    short s = (short)LJ_ReadLE16(raw + i * 2);
                    dst[written_samples++] = (short)((int)s * 35 / 100);
                }
            }
            return written_samples / bgm_ch;
        }

        /* MP3 流式解码：先把上一轮剩余样本拷入，不足时继续喂 rmp3。 */
        if (!bgm_pending.empty())
        {
            size_t copy_samples = bgm_pending.size();
            if (copy_samples > target_samples)
                copy_samples = target_samples;
            memcpy(dst, &bgm_pending[0], copy_samples * sizeof(short));
            written_samples += copy_samples;
            if (copy_samples < bgm_pending.size())
            {
                memmove(&bgm_pending[0], &bgm_pending[copy_samples],
                        (bgm_pending.size() - copy_samples) * sizeof(short));
                bgm_pending.resize(bgm_pending.size() - copy_samples);
            }
            else
            {
                bgm_pending.clear();
            }
        }

        for (int guard = 0; guard < 48 && written_samples < target_samples; ++guard)
        {
            size_t read = 0;
            size_t wrote = 0;
            rmp3_stream_set_out_s16(mp3_stream, mp3_decode, kMp3DecodeFrames);
            rmp3_stream_set_in(mp3_stream, mp3_in, mp3_in_filled);
            int r = rmp3_stream_process(mp3_stream, &read, &wrote);

            if (read > 0 && read <= mp3_in_filled)
            {
                memmove(mp3_in, mp3_in + read, mp3_in_filled - read);
                mp3_in_filled -= read;
            }

            if (wrote > 0)
            {
                size_t dec_samples = wrote * bgm_ch;
                for (size_t i = 0; i < dec_samples; ++i)
                {
                    short scaled = (short)((int)mp3_decode[i] * 35 / 100);
                    if (written_samples < target_samples)
                        dst[written_samples++] = scaled;
                    else
                        bgm_pending.push_back(scaled);
                }
            }

            if (r == RMP3_STREAM_NEED_IN)
            {
                if (FillMp3Input() == 0 && feof(bgm_file))
                    rmp3_stream_set_eof(mp3_stream);
            }
            else if (r == RMP3_STREAM_END)
            {
                if (!RewindMp3())
                    break;
                FillMp3Input();
            }
            else if (r == RMP3_STREAM_ERROR)
            {
                break;
            }
        }

        return written_samples / bgm_ch;
    }

    bool OpenDevices()
    {
        if (device_open)
            return true;

        WAVEFORMATEX sfx_wfx;
        FillWaveFormat(&sfx_wfx, (unsigned int)kSfxSampleRate, 1);

#ifdef _XBOX
        if (FAILED(XAudio2Create(&xa, 0, XAUDIO2_DEFAULT_PROCESSOR)) || xa == NULL)
        {
            CloseDevices();
            return false;
        }
        if (FAILED(xa->CreateMasteringVoice(&master_voice,
                                            XAUDIO2_DEFAULT_CHANNELS,
                                            XAUDIO2_DEFAULT_SAMPLERATE,
                                            0, 0, NULL)) ||
            master_voice == NULL)
        {
            CloseDevices();
            return false;
        }
        if (FAILED(xa->CreateSourceVoice(&sfx_voice, &sfx_wfx, 0,
                                         XAUDIO2_DEFAULT_FREQ_RATIO, NULL, NULL, NULL)) ||
            sfx_voice == NULL)
        {
            CloseDevices();
            return false;
        }
        sfx_voice->SetVolume(0.90f);
        sfx_voice->Start(0, XAUDIO2_COMMIT_NOW);

        if (bgm_kind != BGM_NONE && bgm_rate > 0 && bgm_ch > 0)
        {
            WAVEFORMATEX bgm_wfx;
            FillWaveFormat(&bgm_wfx, bgm_rate, bgm_ch);
            if (SUCCEEDED(xa->CreateSourceVoice(&bgm_voice, &bgm_wfx, 0,
                                                XAUDIO2_DEFAULT_FREQ_RATIO,
                                                NULL, NULL, NULL)) &&
                bgm_voice != NULL)
            {
                for (int i = 0; i < kBgmRingCount; ++i)
                    bgm_ring[i].assign((size_t)kBgmChunkFrames * bgm_ch, 0);
                bgm_voice->SetVolume(1.0f);
                bgm_voice->Start(0, XAUDIO2_COMMIT_NOW);
            }
        }

        device_open = true;
        return true;
#else
        if (waveOutOpen(&sfx_wo, WAVE_MAPPER, &sfx_wfx, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR)
        {
            sfx_wo = NULL;
            return false;
        }

        for (int i = 0; i < kSfxRingCount; ++i)
        {
            memset(&sfx_hdr[i], 0, sizeof(WAVEHDR));
            sfx_hdr[i].lpData = (LPSTR)&sfx_ring[i][0];
            sfx_hdr[i].dwBufferLength = (DWORD)(kSfxMaxSamples * sizeof(short));
            sfx_hdr[i].dwFlags = WHDR_DONE;
        }

        if (bgm_kind != BGM_NONE && bgm_rate > 0 && bgm_ch > 0)
        {
            WAVEFORMATEX bgm_wfx;
            FillWaveFormat(&bgm_wfx, bgm_rate, bgm_ch);
            if (waveOutOpen(&bgm_wo, WAVE_MAPPER, &bgm_wfx, 0, 0, CALLBACK_NULL) == MMSYSERR_NOERROR)
            {
                for (int i = 0; i < kBgmRingCount; ++i)
                {
                    bgm_ring[i].assign((size_t)kBgmChunkFrames * bgm_ch, 0);
                    memset(&bgm_hdr[i], 0, sizeof(WAVEHDR));
                    bgm_hdr[i].lpData = (LPSTR)&bgm_ring[i][0];
                    bgm_hdr[i].dwBufferLength = (DWORD)(bgm_ring[i].size() * sizeof(short));
                    bgm_hdr[i].dwFlags = WHDR_DONE;
                }
            }
            else
            {
                bgm_wo = NULL;
            }
        }

        device_open = true;
        return true;
#endif
    }

    void CloseDevices()
    {
#ifdef _XBOX
        if (bgm_voice != NULL)
        {
            bgm_voice->Stop(0, XAUDIO2_COMMIT_NOW);
            bgm_voice->FlushSourceBuffers();
            bgm_voice->DestroyVoice();
            bgm_voice = NULL;
        }
        if (sfx_voice != NULL)
        {
            sfx_voice->Stop(0, XAUDIO2_COMMIT_NOW);
            sfx_voice->FlushSourceBuffers();
            sfx_voice->DestroyVoice();
            sfx_voice = NULL;
        }
        if (master_voice != NULL)
        {
            master_voice->DestroyVoice();
            master_voice = NULL;
        }
        if (xa != NULL)
        {
            xa->Release();
            xa = NULL;
        }
#else
        if (bgm_wo != NULL)
        {
            waveOutReset(bgm_wo);
            for (int i = 0; i < kBgmRingCount; ++i)
            {
                if (bgm_hdr[i].dwFlags & WHDR_PREPARED)
                    waveOutUnprepareHeader(bgm_wo, &bgm_hdr[i], sizeof(WAVEHDR));
                memset(&bgm_hdr[i], 0, sizeof(WAVEHDR));
            }
            waveOutClose(bgm_wo);
            bgm_wo = NULL;
        }
        if (sfx_wo != NULL)
        {
            waveOutReset(sfx_wo);
            for (int i = 0; i < kSfxRingCount; ++i)
            {
                if (sfx_hdr[i].dwFlags & WHDR_PREPARED)
                    waveOutUnprepareHeader(sfx_wo, &sfx_hdr[i], sizeof(WAVEHDR));
                memset(&sfx_hdr[i], 0, sizeof(WAVEHDR));
            }
            waveOutClose(sfx_wo);
            sfx_wo = NULL;
        }
#endif
        device_open = false;
    }

    void SubmitSfx(UiSfxId sfx)
    {
        int idx = (int)sfx;
        if (idx < 0 || idx > 2)
            return;
        const std::vector<short>& src = tones[idx];
        if (src.empty() || src.size() > (size_t)kSfxMaxSamples)
            return;

        DWORD now = GetTickCount();
        if (sfx == UI_SFX_MOVE && (now - last_move_tick) < kMoveCooldownMs)
            return;
        last_move_tick = now;

#ifdef _XBOX
        if (sfx_voice == NULL)
            return;

        XAUDIO2_VOICE_STATE st;
        sfx_voice->GetState(&st, 0);
        if (st.BuffersQueued >= (UINT32)(kSfxRingCount - 1))
        {
            sfx_voice->Stop(0, XAUDIO2_COMMIT_NOW);
            sfx_voice->FlushSourceBuffers();
            sfx_voice->Start(0, XAUDIO2_COMMIT_NOW);
        }

        int slot = sfx_cursor;
        sfx_cursor = (sfx_cursor + 1) % kSfxRingCount;
        memcpy(&sfx_ring[slot][0], &src[0], src.size() * sizeof(short));

        XAUDIO2_BUFFER buf;
        memset(&buf, 0, sizeof(buf));
        buf.Flags = XAUDIO2_END_OF_STREAM;
        buf.AudioBytes = (UINT32)(src.size() * sizeof(short));
        buf.pAudioData = (const BYTE*)&sfx_ring[slot][0];
        sfx_voice->SubmitSourceBuffer(&buf, NULL);
#else
        if (sfx_wo == NULL)
            return;

        int slot = -1;
        for (int n = 0; n < kSfxRingCount; ++n)
        {
            int cand = (sfx_cursor + n) % kSfxRingCount;
            if ((sfx_hdr[cand].dwFlags & WHDR_INQUEUE) == 0)
            {
                slot = cand;
                break;
            }
        }
        if (slot < 0)
        {
            waveOutReset(sfx_wo);
            slot = 0;
        }
        sfx_cursor = (slot + 1) % kSfxRingCount;

        if (sfx_hdr[slot].dwFlags & WHDR_PREPARED)
            waveOutUnprepareHeader(sfx_wo, &sfx_hdr[slot], sizeof(WAVEHDR));

        memcpy(&sfx_ring[slot][0], &src[0], src.size() * sizeof(short));
        memset(&sfx_hdr[slot], 0, sizeof(WAVEHDR));
        sfx_hdr[slot].lpData = (LPSTR)&sfx_ring[slot][0];
        sfx_hdr[slot].dwBufferLength = (DWORD)(src.size() * sizeof(short));
        if (waveOutPrepareHeader(sfx_wo, &sfx_hdr[slot], sizeof(WAVEHDR)) == MMSYSERR_NOERROR)
            waveOutWrite(sfx_wo, &sfx_hdr[slot], sizeof(WAVEHDR));
#endif
    }

    void PumpBgm()
    {
        if (bgm_kind == BGM_NONE || !device_open)
            return;

#ifdef _XBOX
        if (bgm_voice == NULL)
            return;

        for (int tries = 0; tries < kBgmRingCount; ++tries)
        {
            XAUDIO2_VOICE_STATE st;
            bgm_voice->GetState(&st, 0);
            if (st.BuffersQueued >= (UINT32)(kBgmRingCount - 1))
                break;

            int slot = bgm_cursor;
            size_t frames = FillBgmBuffer(&bgm_ring[slot][0], (size_t)kBgmChunkFrames);
            if (frames == 0)
                break;

            bgm_cursor = (bgm_cursor + 1) % kBgmRingCount;
            XAUDIO2_BUFFER buf;
            memset(&buf, 0, sizeof(buf));
            buf.AudioBytes = (UINT32)(frames * bgm_ch * sizeof(short));
            buf.pAudioData = (const BYTE*)&bgm_ring[slot][0];
            bgm_voice->SubmitSourceBuffer(&buf, NULL);
        }
#else
        if (bgm_wo == NULL)
            return;

        for (int i = 0; i < kBgmRingCount; ++i)
        {
            int slot = (bgm_cursor + i) % kBgmRingCount;
            if (bgm_hdr[slot].dwFlags & WHDR_INQUEUE)
                continue;

            if (bgm_hdr[slot].dwFlags & WHDR_PREPARED)
                waveOutUnprepareHeader(bgm_wo, &bgm_hdr[slot], sizeof(WAVEHDR));

            size_t frames = FillBgmBuffer(&bgm_ring[slot][0], (size_t)kBgmChunkFrames);
            if (frames == 0)
                break;

            memset(&bgm_hdr[slot], 0, sizeof(WAVEHDR));
            bgm_hdr[slot].lpData = (LPSTR)&bgm_ring[slot][0];
            bgm_hdr[slot].dwBufferLength = (DWORD)(frames * bgm_ch * sizeof(short));
            if (waveOutPrepareHeader(bgm_wo, &bgm_hdr[slot], sizeof(WAVEHDR)) == MMSYSERR_NOERROR)
                waveOutWrite(bgm_wo, &bgm_hdr[slot], sizeof(WAVEHDR));
            bgm_cursor = (slot + 1) % kBgmRingCount;
        }
#endif
    }
};

UiAudio::UiAudio()
    : impl_(NULL),
      enabled_(true),
      paused_(false),
      headless_(false)
{
}

UiAudio::~UiAudio()
{
    Shutdown();
}

void UiAudio::Init(const std::string& asset_dir, bool sound_enabled, bool headless)
{
    Shutdown();

    enabled_ = sound_enabled;
    paused_ = false;
    headless_ = headless;

    impl_ = new Impl();
    BuildToneMove(&impl_->tones[UI_SFX_MOVE]);
    BuildToneConfirm(&impl_->tones[UI_SFX_CONFIRM]);
    BuildToneBack(&impl_->tones[UI_SFX_BACK]);
    impl_->OpenBgmStream(asset_dir);

    if (enabled_ && !headless_)
        impl_->OpenDevices();
}

void UiAudio::Shutdown()
{
    if (impl_ != NULL)
    {
        delete impl_;
        impl_ = NULL;
    }
}

void UiAudio::Update()
{
    if (impl_ == NULL || !enabled_ || paused_ || headless_)
        return;

    if (!impl_->device_open && !impl_->OpenDevices())
        return;

    impl_->PumpBgm();
}

void UiAudio::PlaySfx(UiSfxId sfx)
{
    if (impl_ == NULL || !enabled_ || paused_ || headless_)
        return;

    if (!impl_->device_open && !impl_->OpenDevices())
        return;

    impl_->SubmitSfx(sfx);
}

void UiAudio::SetEnabled(bool enabled)
{
    if (enabled_ == enabled)
        return;
    enabled_ = enabled;

    if (impl_ == NULL)
        return;

    if (!enabled_)
        impl_->CloseDevices();
    else if (!paused_ && !headless_)
        impl_->OpenDevices();
}

void UiAudio::Pause(bool paused)
{
    if (paused_ == paused)
        return;
    paused_ = paused;

    if (impl_ == NULL)
        return;

    if (paused_)
        impl_->CloseDevices();
    else if (enabled_ && !headless_)
        impl_->OpenDevices();
}

bool UiAudio::HasBgm() const
{
    return impl_ != NULL && impl_->bgm_kind != BGM_NONE;
}
