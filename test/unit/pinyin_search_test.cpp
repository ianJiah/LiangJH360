#include "pinyin_initials.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <fstream>
#include <string>
#include <vector>

static int g_failed = 0;

static void ExpectTrue(bool cond, const char* msg)
{
    if (!cond)
    {
        fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failed;
    }
}

struct RealEntry
{
    std::string short_name;
    std::string user_title;
    int score;
};

static bool CompareRealEntry(const RealEntry& a, const RealEntry& b)
{
    return a.score > b.score;
}

int main()
{
    using namespace LiangJHPinyin;

    /* 1. Full pinyin, prefix, initials, mixed pinyin for Contra (Hun Dou Luo). */
    const std::string hdl = "\xE9\xAD\x82\xE6\x96\x97\xE7\xBD\x97";
    const std::string hdl_tagged = "\xE9\xAD\x82\xE6\x96\x97\xE7\xBD\x97(v2)(\xE7\xAE\x80)[Jixun](JP)[ACT](3Mb)";
    const std::string cj_hdl = "\xE8\xB6\x85\xE7\xBA\xA7\xE9\xAD\x82\xE6\x96\x97\xE7\xBD\x97(v2)";
    const std::string hdl_force = "\xE9\xAD\x82\xE6\x96\x97\xE7\xBD\x97\xE5\x8A\x9B\xE9\x87\x8F(v1.2)";

    ExpectTrue(ScoreTitleMatch(hdl, "HUN") > 0, "HUN matches HunDouLuo");
    ExpectTrue(ScoreTitleMatch(hdl, "HU") > 0, "HU prefix matches HunDouLuo");
    ExpectTrue(ScoreTitleMatch(hdl, "HDL") > 0, "HDL initials match HunDouLuo");
    ExpectTrue(ScoreTitleMatch(hdl, "HUNDL") > 0, "HUNDL mixed matches HunDouLuo");
    ExpectTrue(ScoreTitleMatch(hdl, "HDLUO") > 0, "HDLUO mixed matches HunDouLuo");
    ExpectTrue(ScoreTitleMatch(hdl, "HUNDOU") > 0, "HUNDOU matches HunDouLuo");
    ExpectTrue(ScoreTitleMatch(hdl, "HUNDOULUO") > 0, "HUNDOULUO full pinyin matches HunDouLuo");
    ExpectTrue(ScoreTitleMatch(hdl, "HUNDOUL") > 0, "HUNDOUL trailing prefix matches HunDouLuo");
    ExpectTrue(ScoreTitleMatch(hdl, "MARIO") == 0, "MARIO does not match HunDouLuo");

    /* 2. Relevance ordering: HunDouLuo > HunDouLuoLiLiang > ChaoJiHunDouLuo for HUN. */
    int s_hdl = ScoreTitleMatch(hdl_tagged, "HUN");
    int s_force = ScoreTitleMatch(hdl_force, "HUN");
    int s_cj = ScoreTitleMatch(cj_hdl, "HUN");
    ExpectTrue(s_hdl > s_force, "HunDouLuo ranks above HunDouLuoLiLiang for HUN");
    ExpectTrue(s_force > s_cj, "HunDouLuoLiLiang ranks above ChaoJiHunDouLuo for HUN");

    /* 3. Retroflex two-letter initials (zh/ch/sh). */
    const std::string sjl = "\xE5\x8F\x8C\xE6\x88\xAA\xE9\xBE\x99";
    ExpectTrue(ScoreTitleMatch(sjl, "SJL") > 0, "SJL matches ShuangJieLong");
    ExpectTrue(ScoreTitleMatch(sjl, "SHJL") > 0, "SHJL matches ShuangJieLong");
    ExpectTrue(ScoreTitleMatch(sjl, "SHUANG") > 0, "SHUANG matches ShuangJieLong");
    ExpectTrue(ScoreTitleMatch(sjl, "SHUANGJIELONG") > 0, "SHUANGJIELONG matches ShuangJieLong");

    /* 4. Polyphones & u-umlaut (v/u) variants. */
    const std::string zzjb = "\xE9\x87\x8D\xE8\xA3\x85\xE6\x9C\xBA\xE5\x85\xB5";
    const std::string cs = "\xE9\x87\x8D\xE7\x94\x9F";
    const std::string cc = "\xE9\x95\xBF\xE5\x9F\x8E";
    const std::string rzl = "\xE5\xBF\x8D\xE8\x80\x85\xE9\xBE\x99\xE5\x89\x91\xE4\xBC\xA0";
    const std::string lsbt = "\xE7\xBB\xBF\xE8\x89\xB2\xE5\x85\xB5\xE5\x9B\xA2";
    const std::string qx = "\xE6\xBD\x9C\xE8\xA1\x8C";
    const std::string yy = "\xE9\x9F\xB3\xE4\xB9\x90";
    ExpectTrue(ScoreTitleMatch(zzjb, "ZZJB") > 0 && ScoreTitleMatch(zzjb, "ZHONGZHUANG") > 0, "ZhongZhuangJiBing matches ZZJB/ZHONGZHUANG");
    ExpectTrue(ScoreTitleMatch(cs, "CS") > 0 && ScoreTitleMatch(cs, "CHONGSHENG") > 0, "ChongSheng matches CS/CHONGSHENG");
    ExpectTrue(ScoreTitleMatch(cc, "CC") > 0 && ScoreTitleMatch(cc, "CHANGCHENG") > 0 && ScoreTitleMatch(cc, "ZHANG") > 0, "ChangCheng polyphone");
    ExpectTrue(ScoreTitleMatch(rzl, "RZLJZ") > 0 && ScoreTitleMatch(rzl, "RZLJC") > 0 && ScoreTitleMatch(rzl, "ZHUAN") > 0, "RenZheLongJianZhuan zhuan/chuan");
    ExpectTrue(ScoreTitleMatch(lsbt, "LVSE") > 0 && ScoreTitleMatch(lsbt, "LUSE") > 0 && ScoreTitleMatch(lsbt, "LSBT") > 0, "LvSeBingTuan lv/lu");
    ExpectTrue(ScoreTitleMatch(qx, "QIANXING") > 0 && ScoreTitleMatch(qx, "QX") > 0, "QianXing xing");
    ExpectTrue(ScoreTitleMatch(yy, "YINYUE") > 0 && ScoreTitleMatch(yy, "YY") > 0, "YinYue yue");

    /* 5. Full-width numbers & Roman numerals & mixed English/Chinese. */
    const std::string hdl_fw2 = "\xE9\xAD\x82\xE6\x96\x97\xE7\xBD\x97\xEF\xBC\x92";
    const std::string hdl_rom2 = "\xE9\xAD\x82\xE6\x96\x97\xE7\xBD\x97\xE2\x85\xA1";
    const std::string fcyr = "FC\xE5\x8E\x9F\xE4\xBA\xBA";
    ExpectTrue(ScoreTitleMatch(hdl_fw2, "HDL2") > 0 && ScoreTitleMatch(hdl_fw2, "HUNDOULUO2") > 0, "Full-width 2 matches HDL2");
    ExpectTrue(ScoreTitleMatch(hdl_rom2, "HDL2") > 0 && ScoreTitleMatch(hdl_rom2, "HUNDOULUO2") > 0, "Roman II matches HDL2");
    ExpectTrue(ScoreTitleMatch(fcyr, "FCYR") > 0 && ScoreTitleMatch(fcyr, "FCYUANREN") > 0, "Mixed ASCII+CJK FCYuanRen");

    /* 6. English word initials (KOF97 -> The King of Fighters '97). */
    ExpectTrue(ScoreTitleMatch("The King of Fighters '97", "KOF97") > 0, "KOF97 matches The King of Fighters '97");

    /* 7. games.txt mapping behavior:
     *    - English file mapped to Chinese via games.txt MUST match Chinese query
     *    - Raw English/hash filename MUST NOT cause false-positive matches when user_title is set. */
    ExpectTrue(IsGeneratedHashShortName("nes_337da04607a8a25c"), "Detect Organizer hash short_name");
    ExpectTrue(!IsGeneratedHashShortName("contra"), "Do not misclassify contra as hash");

    int s_mapped_zh = ScoreRomMatch(hdl_tagged, hdl_tagged, "", "contra", true, "HUN");
    ExpectTrue(s_mapped_zh > 8000, "games.txt mapped contra=HunDouLuo matches HUN with high score");

    const std::string mario_zh = "\xE8\xB6\x85\xE7\xBA\xA7\xE9\xA9\xAC\xE9\x87\x8C\xE5\xA5\xA5";
    int s_raw_english_noise = ScoreRomMatch(mario_zh, mario_zh, "", "hunter_demo", true, "HUN");
    ExpectTrue(s_raw_english_noise == 0, "games.txt mapped hunter_demo=SuperMario must NOT match HUN");

    int s_hash_noise = ScoreRomMatch(hdl_tagged, hdl_tagged, "", "nes_337da04607a8a25c", true, "NES");
    ExpectTrue(s_hash_noise == 0, "Organizer hash nes_337da04607a8a25c must NOT match NES");

    /* Unmapped English ROM still searchable by English name. */
    int s_unmapped = ScoreRomMatch("Super_Mario", "", "", "Super_Mario", false, "MARIO");
    ExpectTrue(s_unmapped > 0, "Unmapped English ROM still matches MARIO");

    /* 8. Real-world test against build/bin/Xbox360/Release/Roms/nes/games.txt if present. */
    std::ifstream fin("f:\\ljh\\projects\\LiangJH360-remake\\build\\bin\\Xbox360\\Release\\Roms\\nes\\games.txt");
    if (fin.is_open())
    {
        std::vector<RealEntry> entries;
        std::string line;
        while (std::getline(fin, line))
        {
            if (!line.empty() && line[line.size() - 1] == '\r')
                line.erase(line.size() - 1);
            if (line.empty() || line[0] == '#') continue;
            size_t eq = line.find('=');
            if (eq == std::string::npos) continue;
            RealEntry e;
            e.short_name = line.substr(0, eq);
            e.user_title = line.substr(eq + 1);
            e.score = 0;
            entries.push_back(e);
        }
        printf("Loaded %u real NES games.txt entries\n", (unsigned)entries.size());

        std::vector<RealEntry> hits;
        for (size_t i = 0; i < entries.size(); ++i)
        {
            int sc = ScoreRomMatch(entries[i].user_title, entries[i].user_title, "",
                                   entries[i].short_name, true, "HUN");
            if (sc > 0)
            {
                RealEntry h = entries[i];
                h.score = sc;
                hits.push_back(h);
            }
        }
        std::stable_sort(hits.begin(), hits.end(), CompareRealEntry);
        printf("Query 'HUN' matched %u games; top 5 scores:\n", (unsigned)hits.size());
        for (size_t i = 0; i < hits.size() && i < 5; ++i)
        {
            printf("  [%d] score=%d file=%s\n",
                   (int)i, hits[i].score, hits[i].short_name.c_str());
        }
        ExpectTrue(hits.size() >= 18, "Real NES games.txt 'HUN' matches all HunDouLuo variants");
        ExpectTrue(!hits.empty() && hits[0].user_title.compare(0, hdl.size(), hdl) == 0,
                   "Top hit for 'HUN' starts with HunDouLuo");

        int nes_hits = 0;
        for (size_t i = 0; i < entries.size(); ++i)
        {
            if (ScoreRomMatch(entries[i].user_title, entries[i].user_title, "",
                              entries[i].short_name, true, "NES") > 0)
                ++nes_hits;
        }
        printf("Query 'NES' matched %d games (should NOT match all 364 nes_* hashes)\n", nes_hits);
        ExpectTrue(nes_hits < 20, "Query 'NES' does not falsely match all nes_* hash files");
    }

    if (g_failed == 0)
    {
        printf("ALL PINYIN SEARCH TESTS PASSED!\n");
        return 0;
    }
    printf("FAILED %d test(s)\n", g_failed);
    return 1;
}
