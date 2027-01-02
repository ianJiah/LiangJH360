#pragma once
#include <string>
#include <stdint.h>

// Platform + filename (including extension). ZIP entries use the same generated
// identifier as the save files, both before extraction and in the core.
struct PlayStats {
    enum { First, Hour, Saved, Favorite, TenHours, Clean, TwentyHours, Days,
           Marathon, Platinum, Count };
    unsigned total, sessions, longest, cleanBest, first, last, lastTime;
    unsigned dates[15], day[14], seconds[14], unlocked[Count];
    PlayStats();
    static unsigned Today(unsigned* hhmm = 0);
    static unsigned PreviousDay(unsigned date);
    static std::string Key(const char* platform, const std::string& path);
    bool Load(const std::string& data, const std::string& key);
    bool Write(const std::string& data, const std::string& key) const;
    static bool Compact(const std::string& data, size_t min_bytes = 131072);
    unsigned Mask() const;
    unsigned Progress(int id, unsigned& goal) const;
    void Update(unsigned date, bool saved, bool favorite);
    unsigned Daily(unsigned date) const;
    void Add(unsigned date, unsigned hhmm, unsigned delta, unsigned elapsed, bool clean);
};

class PlaySession {
    PlayStats record;
    std::string data, key;
    unsigned initial, elapsed, remainder, lastTick, checkpoint;
    bool running, clean, hasSaved;
public:
    enum { CheckpointSeconds = 60, MaxFrameStepMs = 5000 };
    PlaySession();
    void Begin(const std::string& dir, const std::string& id, uint32_t tick);
    void Pause() { running = false; }
    void Frame(uint32_t tick, bool cheating, bool saved = false);
    bool Finish(bool saved);
    unsigned Seconds() const { return elapsed; }
    unsigned NewAwards() const { return record.Mask() & ~initial; }
    bool Active() const { return !key.empty(); }
};
