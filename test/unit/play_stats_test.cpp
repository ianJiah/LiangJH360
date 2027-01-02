#include "play_stats.h"
#include "launch_context.h"
#include <assert.h>
#include <stdio.h>
#include <string>

static void AdvanceSeconds(PlaySession& run, uint32_t& tick, unsigned sec, bool cheating, bool saved = false) {
    for (unsigned i = 0; i < sec; ++i) {
        tick += 1000u;
        run.Frame(tick, cheating, saved);
    }
}

int main(int argc, char** argv) {
    assert(argc==2 && sizeof(LaunchContext)==512);
    const std::string dir=argv[1], key="nes/test.nes";
    assert(PlayStats::Key("nes","Usb0:\\Roms\\nes\\TEST.nes")==key);
    assert(PlayStats::Key("gb","test.zip")!=PlayStats::Key("gbc","test.zip"));
    assert(PlayStats::Key("md","@set.zip|zip_0123.md")==PlayStats::Key("md","data\\zipcache\\md\\zip_0123.md"));
    // GBK multibyte trail bytes overlapping '\\' (0x5C) and 'A'..'Z' (0x41..0x5A) must remain intact.
    assert(PlayStats::Key("nes", "Roms\\nes\\\xB9\x5C\x81\x41.NES") == "nes/\xB9\x5C\x81\x41.nes");
    assert(PlayStats::PreviousDay(20270101)==20261231);
    assert(PlayStats::PreviousDay(20240301)==20240229);
    assert(PlayStats::PreviousDay(21000301)==21000228);

    PlayStats stats;
    assert(stats.Load(dir,key) && !stats.Mask());
    PlaySession run;
    assert(!run.Finish(false));

    // Clock wrap-around + pause exclusion + single-frame sleep/stall jump filter.
    uint32_t tick = 0xfffffff0u;
    run.Begin(dir, key, tick);
    tick = 984u; // wraps by exactly 1000ms
    run.Frame(tick, false);
    run.Pause();
    tick += 1000000u; // paused for 1000s in overlay -> excluded
    run.Frame(tick, false);
    assert(run.Seconds() == 1);

    // Unpaused huge stall (e.g. OS sleep / Xenia pause / window drag for 2 hours) -> discarded!
    tick += 7200000u;
    run.Frame(tick, false);
    assert(run.Seconds() == 1);

    // 60-second automatic checkpoint (with mid-session saved flag persisted!).
    AdvanceSeconds(run, tick, 58, false, true);
    assert(stats.Load(dir, key) && stats.total == 0); // not yet 60s
    AdvanceSeconds(run, tick, 1, false, true);
    assert(run.Seconds() == 60);
    assert(stats.Load(dir, key) && stats.total == 60 && stats.sessions == 1 && stats.unlocked[PlayStats::Saved]);

    // Continue cleanly to 300s, then enable cheats and run another 1801s.
    AdvanceSeconds(run, tick, 240, false, true);
    assert(stats.Load(dir, key) && stats.total == 300 && stats.sessions == 1);
    AdvanceSeconds(run, tick, 1, true, true);
    AdvanceSeconds(run, tick, 1800, false, true);
    assert(run.Finish(true) && !run.Finish(false));
    assert(stats.Load(dir, key) && stats.total == 2101 && stats.sessions == 1);
    assert(stats.cleanBest == 300 && !stats.unlocked[PlayStats::Clean]);
    assert(stats.unlocked[PlayStats::First] && stats.unlocked[PlayStats::Saved]);

    // Append torn row, then run a clean 1800s session.
    FILE* fp = fopen((dir+"\\stats\\playtime.tsv").c_str(), "ab");
    assert(fp);
    fputs("\nnes/test.nes\t9\t", fp);
    fclose(fp);
    tick = 200u;
    run.Begin(dir, key, tick);
    AdvanceSeconds(run, tick, 1800, false);
    assert(run.Finish(false));
    assert(stats.Load(dir, key) && stats.total == 3901 && stats.longest == 2101 && stats.sessions == 2);
    assert(stats.unlocked[PlayStats::Clean] && stats.unlocked[PlayStats::Hour]);
    assert(!stats.unlocked[PlayStats::Platinum]);

    // Verify CRLF line endings (e.g. edited on Windows) remain readable.
    {
        FILE* crlf = fopen((dir+"\\stats\\playtime.tsv").c_str(), "ab");
        assert(crlf);
        fprintf(crlf, "\n%s\t4000\t3\t2101\t1800\t20270102\t20270102\t1200", key.c_str());
        for (int i=0;i<15;++i) fputs(i==0?"\t20270102":"\t0", crlf);
        for (int i=0;i<14;++i) fputs(i==0?"\t20270102":"\t0", crlf);
        for (int i=0;i<14;++i) fputs(i==0?"\t4000":"\t0", crlf);
        for (int i=0;i<PlayStats::Count;++i) fputs(i==PlayStats::First?"\t20270102":"\t0", crlf);
        fputs("\tv1\r\n", crlf);
        fclose(crlf);
        PlayStats crlfStats;
        assert(crlfStats.Load(dir, key) && crlfStats.total == 4000 && crlfStats.sessions == 3);
    }

    // Verify compaction shrinks duplicate snapshots while preserving all games, and .bak auto-recovery.
    {
        PlayStats other;
        other.sessions = 1;
        other.Add(20270102, 1300, 120, 120, true);
        assert(other.Write(dir, "snes/mario.sfc"));
        std::string tsv = dir + "\\stats\\playtime.tsv";
        FILE* before = fopen(tsv.c_str(), "rb");
        assert(before && fseek(before, 0, SEEK_END) == 0);
        long size_before = ftell(before);
        fclose(before);

        assert(PlayStats::Compact(dir, 1));
        FILE* after = fopen(tsv.c_str(), "rb");
        assert(after && fseek(after, 0, SEEK_END) == 0);
        long size_after = ftell(after);
        fclose(after);
        assert(size_after > 0 && size_after < size_before);

        PlayStats checkA, checkB;
        assert(checkA.Load(dir, key) && checkA.total == 4000 && checkA.sessions == 3);
        assert(checkB.Load(dir, "snes/mario.sfc") && checkB.total == 120 && checkB.sessions == 1);

        // Simulate power loss after rename(playtime.tsv, playtime.tsv.bak): Load must recover from .bak.
        std::string bak = tsv + ".bak";
        assert(rename(tsv.c_str(), bak.c_str()) == 0);
        PlayStats recovered;
        assert(recovered.Load(dir, "snes/mario.sfc") && recovered.total == 120);
    }

    PlayStats milestones;
    milestones.sessions = 1;
    milestones.Update(20260401, true, true);
    for (unsigned d=20260401; d<=20260415; ++d) {
        milestones.Add(d, 1200, 10800, 10800, true);
        milestones.Add(d, 1201, 60, 10860, true);
        if (d<20260415) assert(!milestones.unlocked[PlayStats::Days]);
    }
    assert(milestones.Daily(20260401)==0 && milestones.Daily(20260402)==10860);
    assert(milestones.Mask()==1023 && milestones.unlocked[PlayStats::Platinum]==20260415);
    assert(milestones.unlocked[PlayStats::Favorite]==20260401);
    puts("PASS: keys, gbk, clock wrap, pause, jump filter, 60s checkpoint, torn row, crlf, compact, bak recovery, cheat use, dates, all milestones");
    return 0;
}
