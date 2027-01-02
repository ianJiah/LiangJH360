#include "play_stats.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <io.h>
#include <map>
#ifdef _XBOX
#include <xtl.h>
#else
#include <windows.h>
#endif

PlayStats::PlayStats() { memset(this, 0, sizeof(*this)); }

unsigned PlayStats::Today(unsigned* hhmm) {
    SYSTEMTIME now;
    GetLocalTime(&now);
    if (hhmm) *hhmm = now.wHour * 100 + now.wMinute;
    return now.wYear * 10000 + now.wMonth * 100 + now.wDay;
}

unsigned PlayStats::PreviousDay(unsigned date) {
    if (date % 100 > 1) return date - 1;
    unsigned y = date / 10000, m = date / 100 % 100;
    if (!m || m > 12) return 0;
    if (--m == 0) { m = 12; --y; }
    const int days[] = {0,31,28,31,30,31,30,31,31,30,31,30,31};
    return y*10000 + m*100 + days[m] + (m == 2 && !(y%4) && (y%100 || !(y%400)));
}

static size_t MultibyteStep(const std::string& s, size_t i) {
    unsigned char c = (unsigned char)s[i];
    if (c < 0x80) return 1;
    if ((c & 0xE0) == 0xC0 && i + 1 < s.size() && ((unsigned char)s[i + 1] & 0xC0) == 0x80) return 2;
    if ((c & 0xF0) == 0xE0 && i + 2 < s.size() &&
        ((unsigned char)s[i + 1] & 0xC0) == 0x80 && ((unsigned char)s[i + 2] & 0xC0) == 0x80) return 3;
    if ((c & 0xF8) == 0xF0 && i + 3 < s.size() &&
        ((unsigned char)s[i + 1] & 0xC0) == 0x80 && ((unsigned char)s[i + 2] & 0xC0) == 0x80 &&
        ((unsigned char)s[i + 3] & 0xC0) == 0x80) return 4;
    if (c >= 0x81 && c <= 0xFE && i + 1 < s.size()) {
        unsigned char t = (unsigned char)s[i + 1];
        if (t >= 0x40 && t <= 0xFE && t != 0x7F) return 2;
    }
    return 1;
}

std::string PlayStats::Key(const char* platform, const std::string& path) {
    size_t base = 0;
    for (size_t i = 0; i < path.size(); ) {
        size_t step = MultibyteStep(path, i);
        if (step == 1 && (path[i] == '\\' || path[i] == '/' || path[i] == '|'))
            base = i + 1;
        i += step;
    }
    std::string id = std::string(platform) + "/" + path.substr(base);
    for (size_t i = 0; i < id.size(); ) {
        size_t step = MultibyteStep(id, i);
        if (step == 1) {
            unsigned char c = (unsigned char)id[i];
            if (c < 32) return "";
            if (c >= 'A' && c <= 'Z') id[i] = (char)(c + ('a' - 'A'));
        }
        i += step;
    }
    return id;
}

// Append complete snapshots. A partial final row cannot replace the last
// valid checkpoint. Only read the matching game, never scan on wall paging.
static bool ReadValues(char*& p, unsigned* values, unsigned count) {
    for (unsigned i=0; i<count; ++i) {
        if (*p++ != '\t' || *p < '0' || *p > '9') return false;
        char* end = 0;
        errno = 0;
        values[i] = strtoul(p, &end, 10);
        if (errno == ERANGE) return false;
        p = end;
    }
    return true;
}

static bool ParseRowTail(char* p, PlayStats& row) {
    unsigned v[7];
    if (!ReadValues(p,v,7) || !ReadValues(p,row.dates,15) || !ReadValues(p,row.day,14) ||
        !ReadValues(p,row.seconds,14) || !ReadValues(p,row.unlocked,PlayStats::Count) ||
        (strcmp(p,"\tv1\n") && strcmp(p,"\tv1\r\n")) || v[2]>v[0] || v[3]>v[2])
        return false;
    row.total=v[0]; row.sessions=v[1]; row.longest=v[2]; row.cleanBest=v[3];
    row.first=v[4]; row.last=v[5]; row.lastTime=v[6];
    return true;
}

static void WriteRow(FILE* fp, const char* key, const PlayStats& s, bool leading_newline) {
    fprintf(fp, "%s%s\t%u\t%u\t%u\t%u\t%u\t%u\t%u",
            leading_newline ? "\n" : "", key,
            s.total, s.sessions, s.longest, s.cleanBest, s.first, s.last, s.lastTime);
    for (int i=0;i<15;++i) fprintf(fp,"\t%u",s.dates[i]);
    for (int i=0;i<14;++i) fprintf(fp,"\t%u",s.day[i]);
    for (int i=0;i<14;++i) fprintf(fp,"\t%u",s.seconds[i]);
    for (int i=0;i<PlayStats::Count;++i) fprintf(fp,"\t%u",s.unlocked[i]);
    fputs("\tv1\n",fp);
}

static bool FlushAndClose(FILE* fp) {
    bool ok = !ferror(fp) && fflush(fp) == 0;
    if (ok) (void)_commit(_fileno(fp));
    return fclose(fp) == 0 && ok;
}

bool PlayStats::Load(const std::string& data, const std::string& key) {
    *this = PlayStats();
    if (key.empty()) return false;
    std::string path = data + "\\stats\\playtime.tsv";
    FILE* fp = fopen(path.c_str(), "rb");
    if (!fp && errno == ENOENT) {
        std::string bak = path + ".bak";
        if (rename(bak.c_str(), path.c_str()) == 0)
            fp = fopen(path.c_str(), "rb");
        else {
            fp = fopen(bak.c_str(), "rb");
            if (!fp && errno == ENOENT) return true;
        }
    }
    if (!fp) return errno == ENOENT;
    char line[1536];
    bool bad = false, found = false;
    while (fgets(line, sizeof(line), fp)) {
        if (strncmp(line,key.c_str(),key.size()) || line[key.size()] != '\t') continue;
        PlayStats row;
        if (!ParseRowTail(line + key.size(), row)) { bad = true; continue; }
        *this = row;
        found = true;
    }
    bool ok = !ferror(fp) && (found || !bad);
    fclose(fp);
    return ok;
}

bool PlayStats::Write(const std::string& data, const std::string& key) const {
    if (key.empty()) return false;
    std::string dir = data+"\\stats";
    CreateDirectoryA(dir.c_str(), NULL);
    FILE* fp = fopen((dir+"\\playtime.tsv").c_str(),"ab");
    if (!fp) return false;
    // The leading newline separates a previous torn write.
    WriteRow(fp, key.c_str(), *this, true);
    return FlushAndClose(fp);
}

bool PlayStats::Compact(const std::string& data, size_t min_bytes) {
    std::string path = data + "\\stats\\playtime.tsv";
    FILE* fp = fopen(path.c_str(), "rb");
    if (!fp) return errno == ENOENT;
    if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); return false; }
    long size = ftell(fp);
    if (size < 0 || (size_t)size < min_bytes) { fclose(fp); return true; }
    rewind(fp);

    std::map<std::string, PlayStats> latest;
    char line[1536];
    while (fgets(line, sizeof(line), fp)) {
        char* tab = strchr(line, '\t');
        if (!tab || tab == line) continue;
        PlayStats row;
        if (!ParseRowTail(tab, row)) continue;
        latest[std::string(line, (size_t)(tab - line))] = row;
    }
    bool read_ok = !ferror(fp);
    fclose(fp);
    if (!read_ok || latest.empty()) return false;

    std::string tmp = path + ".tmp";
    std::string bak = path + ".bak";
    FILE* out = fopen(tmp.c_str(), "wb");
    if (!out) return false;
    for (std::map<std::string, PlayStats>::const_iterator it = latest.begin(); it != latest.end(); ++it)
        WriteRow(out, it->first.c_str(), it->second, false);
    if (!FlushAndClose(out)) {
        remove(tmp.c_str());
        return false;
    }

    remove(bak.c_str());
    if (rename(path.c_str(), bak.c_str()) != 0) {
        remove(tmp.c_str());
        return false;
    }
    if (rename(tmp.c_str(), path.c_str()) != 0) {
        rename(bak.c_str(), path.c_str());
        remove(tmp.c_str());
        return false;
    }
    remove(bak.c_str());
    return true;
}

unsigned PlayStats::Mask() const {
    unsigned mask=0;
    for (int i=0;i<Count;++i) if (unlocked[i]) mask |= 1u<<i;
    return mask;
}

unsigned PlayStats::Progress(int id, unsigned& goal) const {
    static const unsigned goals[Count]={1,3600,1,1,36000,1800,72000,15,10800,9};
    goal=goals[id];
    if (unlocked[id]) return goal;
    unsigned n=0;
    switch (id) {
    case First: return sessions;
    case Hour: case TenHours: case TwentyHours: return total;
    case Clean: return cleanBest;
    case Marathon: return longest;
    case Days: while (n<15 && dates[n]) ++n; break;
    case Platinum: for (int i=0;i<Platinum;++i) if (unlocked[i]) ++n; break;
    }
    return n;
}

void PlayStats::Update(unsigned date, bool saved, bool favorite) {
    if (saved && !unlocked[Saved]) unlocked[Saved]=date;
    if (favorite && !unlocked[Favorite]) unlocked[Favorite]=date;
    for (int i=0;i<Count;++i) {
        unsigned goal;
        unsigned value = Progress(i,goal);
        if (!unlocked[i] && value>=goal) unlocked[i]=date;
    }
}

unsigned PlayStats::Daily(unsigned date) const {
    for (int i=0;i<14;++i) if (day[i]==date) return seconds[i];
    return 0;
}

void PlayStats::Add(unsigned date, unsigned hhmm, unsigned delta, unsigned elapsed, bool clean) {
    if (!first) first=date;
    last=date; lastTime=hhmm;
    total+=delta;
    if (elapsed>longest) longest=elapsed;
    if (clean && elapsed>cleanBest) cleanBest=elapsed;
    for (int i=0;i<15;++i) {
        if (dates[i]==date) break;
        if (!dates[i]) { dates[i]=date; break; }
    }
    int index=0;
    for (int i=0;i<14;++i) {
        if (day[i]==date) { index=i; break; }
        if (day[i]<day[index]) index=i;
    }
    if (day[index]!=date) { day[index]=date; seconds[index]=0; }
    seconds[index]+=delta;
    Update(date,false,false);
}

PlaySession::PlaySession() : initial(0), elapsed(0), remainder(0), lastTick(0),
    checkpoint(0), running(false), clean(true), hasSaved(false) {}

void PlaySession::Begin(const std::string& dir, const std::string& id, uint32_t tick) {
    *this=PlaySession();
    if (!record.Load(dir,id)) return;
    data=dir; key=id;
    initial=record.Mask();
    ++record.sessions;
    unsigned hhmm;
    unsigned date=PlayStats::Today(&hhmm);
    record.Add(date,hhmm,0,0,true);
    lastTick=tick; running=true;
}

void PlaySession::Frame(uint32_t tick, bool cheating, bool saved) {
    if (cheating) clean=false;
    if (saved) hasSaved=true;
    if (running) {
        uint32_t gap = (uint32_t)(tick - lastTick);
        if (gap <= MaxFrameStepMs)
            remainder += gap;
    }
    lastTick=tick; running=true;
    if (remainder<1000) return;
    unsigned delta=remainder/1000;
    remainder%=1000;
    elapsed+=delta;
    unsigned hhmm;
    unsigned date=PlayStats::Today(&hhmm);
    record.Add(date,hhmm,delta,elapsed,clean);
    if (hasSaved) record.Update(date,true,false);
    if (elapsed-checkpoint>=CheckpointSeconds) {
        if (record.Write(data,key))
            checkpoint=elapsed;
    }
}

bool PlaySession::Finish(bool saved) {
    if (!Active()) return false;
    record.Update(PlayStats::Today(),saved || hasSaved,false);
    bool ok=record.Write(data,key);
    if (ok) PlayStats::Compact(data);
    key.clear();
    return ok;
}
