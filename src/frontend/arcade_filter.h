#pragma once
#include "game_data_fields.h"
#include "rom_scanner.h"
#include <stdio.h>
#include <string.h>
#include <map>
#include <set>

struct ArcadeFilter
{
    struct Record {
        std::string maker, year, system;
        bool parent;
    };
    GameDataFields fields;
    std::map<std::string, Record> metadata;

    ArcadeFilter() { fields.onlyParents = false; }

    static bool Supports(SystemKey sys) {
        return sys == SYS_ARCADE || sys == SYS_FBA || sys == SYS_MAME;
    }

    static std::string Key(std::string name) {
        for (size_t i = 0; i < name.size(); ++i)
            if (name[i] >= 'A' && name[i] <= 'Z') name[i] += 'a' - 'A';
        return name;
    }

    void Load(const std::string& root, SystemKey sys, const std::vector<RomEntry>& roms) {
        metadata.clear();
        fields.clear();
        fields.onlyParents = false;
        if (roms.empty()) return;
        std::string path = root + "assets\\db\\" + (sys == SYS_MAME ? "mame.tsv" : "arcade.tsv");
        FILE* file = fopen(path.c_str(), "rb");
        if (!file) return;
        std::set<std::string> names, makers, years, systems;
        for (size_t i = 0; i < roms.size(); ++i) names.insert(Key(roms[i].short_name));
        char line[1024];
        while (fgets(line, sizeof(line), file)) {
            line[strcspn(line, "\r\n")] = 0;
            char* col[5] = {line};
            int n = 1;
            for (char* p = line; *p && n < 5; ++p)
                if (*p == '\t') { *p = 0; col[n++] = p + 1; }
            if (n != 5 || !names.count(line)) continue;
            Record& r = metadata[line];
            makers.insert(r.maker = col[1]);
            years.insert(r.year = col[2]);
            systems.insert(r.system = col[3]);
            r.parent = *col[4] == '1';
        }
        fclose(file);
        fields.manufacturers.assign(makers.begin(), makers.end());
        fields.years.assign(years.begin(), years.end());
        fields.systems.assign(systems.begin(), systems.end());
    }

    bool Active() { return fields.onlyParents || !fields.shouldInclude(); }

    bool Matches(const RomEntry& rom) {
        if (!Active()) return true;
        std::map<std::string, Record>::const_iterator it = metadata.find(Key(rom.short_name));
        if (it == metadata.end()) return false;
        const Record& r = it->second;
        return fields.filterParent(r.parent) && fields.filterYear(r.year) &&
               fields.filterManufacturer(r.maker) && fields.filterSystem(r.system);
    }
};
