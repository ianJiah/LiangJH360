#include "poster_wall.h"
#include "core_identity.h"
#include "text_encoding.h"
#include <algorithm>
#include <stdio.h>
#include <string.h>

namespace {
typedef std::string Str;
const D3DCOLOR ink=0xff1a1a1a, muted=0xff595954, green=0xff107c10, white=0xffffffff;
const D3DCOLOR pale=0xffe6f4e7, paper=0xfff7f6f2, line=0xffe7e5df, red=0xffcf3945;

struct Award { const char *zh,*en,*ruleZh,*ruleEn; int pts; };
const Award awards[PlayStats::Count]={
    {"初次启程","First Launch","首次启动本游戏","Play for the first time",10},
    {"渐入佳境","Getting Into It","累计游玩 1 小时","Play for 1 hour total",15},
    {"稳扎稳打","Safe Keeper","保存首个即时存档","Create a save state",10},
    {"心头挚爱","Hall of Favorites","将本游戏加入收藏","Add to favorites",10},
    {"经典常客","Classic Regular","累计游玩 10 小时","Play for 10 hours total",25},
    {"纯净挑战","Pure Run","不用金手指单局玩满 30 分钟","30 min without cheats",25},
    {"怀旧大师","Retro Veteran","累计游玩 20 小时","Play for 20 hours total",50},
    {"时光陪伴","Dedicated Fan","在 15 个不同日期游玩","Play on 15 different days",25},
    {"马拉松玩家","Marathon","单局游玩 3 小时","Play 3 hours in one session",40},
    {"白金收藏家","Completionist","解锁其余全部 9 项成就","Unlock all 9 other milestones",100}
};

Str number(unsigned n) { char b[20]; sprintf(b,"%u",n); return b; }
Str dateText(unsigned date) {
    if (!date) return "--";
    char b[28]; sprintf(b,"%04u-%02u-%02u",date/10000,date/100%100,date%100); return b;
}
Str duration(unsigned sec,bool en) {
    if (sec<60) return number(sec)+(en?"s":"秒");
    Str s;
    if (sec>=3600) s=number(sec/3600)+(en?"h ":"小时 ");
    return s+number(sec/60%60)+(en?"m":"分钟");
}
int filterAwards(const PlayStats& stats,int filter,int* ids) {
    int count=0;
    for (int i=0;i<PlayStats::Count;++i)
        if (!filter || (filter==1)==(stats.unlocked[i]!=0)) ids[count++]=i;
    return count;
}

const char* coreName(SystemKey sys) {
    switch (sys) {
    case SYS_NES: return "Nestopia";
    case SYS_SNES: return "Snes9x";
    case SYS_GBA: case SYS_GB: case SYS_GBC: return "mGBA";
    case SYS_ARCADE: return "FBNeo";
    case SYS_FBA: return "FB Alpha";
    case SYS_MAME: return "MAME 2003-Plus";
    case SYS_PSX: return "PCSXR-360";
    case SYS_NGP: return "Beetle NeoPop";
    case SYS_N64: return "Xbox64";
    case SYS_PCE: case SYS_PCECD: case SYS_SGX: return "Beetle PCE";
    default: return "Genesis Plus GX";
    }
}

bool isGeneratedShortName(const Str& s) {
    size_t us = s.find('_');
    if (us == Str::npos || us == 0 || us > 12) return false;
    for (size_t i = 0; i < us; ++i) {
        unsigned char c = (unsigned char)s[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')))
            return false;
    }
    size_t tail = s.size() - us - 1;
    if (tail < 8) return false;
    for (size_t i = us + 1; i < s.size(); ++i) {
        unsigned char c = (unsigned char)s[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')))
            return false;
    }
    return true;
}

// Read only the local cheat index. Never load a core or calculate a disc CRC on entry.
int cheatCount(const Str& app,const DisplayCard& card,const SystemPlatformSpec& spec) {
    const Str file = card.short_name + ".cht";
    std::vector<Str> dirs = CoreIdentity::GetCandidateDataDirs(app);
    std::vector<Str> paths;
    for (size_t d = 0; d < dirs.size(); ++d) {
        const Str base = dirs[d] + "\\cheats\\";
        paths.push_back(base + coreName(card.sys) + "\\" + file);
        paths.push_back(base + spec.sys_dir + "\\" + file);
        paths.push_back(base + spec.core_key + "\\" + file);
    }
    if (card.full_path.find('|') == Str::npos)
        paths.push_back(card.full_path.substr(0, card.full_path.find_last_of("\\/") + 1) + file);

    for (size_t i = 0; i < paths.size(); ++i) {
        FILE* fp = fopen(paths[i].c_str(), "rb");
        if (!fp) continue;
        char buf[1024];
        std::set<int> ids;
        bool first_line = true;
        while (fgets(buf, sizeof(buf), fp)) {
            char* p = buf;
            if (first_line && (unsigned char)p[0] == 0xEF &&
                (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF)
                p += 3;
            first_line = false;
            while (*p == ' ' || *p == '\t') ++p;
            if (strncmp(p, "cheat", 5) != 0) continue;
            char* end = 0;
            long idx = strtol(p + 5, &end, 10);
            if (end != p + 5 && idx >= 0 && (*end == '_')) ids.insert((int)idx);
        }
        fclose(fp);
        return (int)ids.size();
    }
    return 0;
}
}

void PosterWall::ReadDetailStats(const DisplayCard& card,bool notify) {
    Str dir=CoreIdentity::ResolveWritableDataDir(app_dir_);
    Str key=PlayStats::Key(PlatformForSys(card.sys).sys_dir,card.full_path);
    PlayStats& stats=detail_.stats;
    bool ok=stats.Load(dir,key);
    unsigned old=stats.Mask();
    if (ok) {
        stats.Update(PlayStats::Today(),card.has_save,card.favorite);
        if (old!=stats.Mask()) ok=stats.Write(dir,key);
    }
    if (!ok) {
        toast_=T("游玩记录读写失败，请检查存储设备","Cannot access play history. Check storage.");
        toast_timer_=3;
    } else if (notify && !(old&(1<<PlayStats::Favorite)) && stats.unlocked[PlayStats::Favorite]) {
        toast_=T("已收藏 · 解锁成就「心头挚爱」","Favorited · Hall of Favorites unlocked");
        toast_timer_=3;
    }
}

void PosterWall::ReturnSummary(const LaunchContext& ctx) {
    if (!ctx.stats_status) return;
    if (ctx.stats_status==2) toast_=T("游玩记录保存失败，请检查存储设备","Could not save play history");
    else {
        toast_=Str(T("本次游玩 ","Session "))+duration(ctx.played_seconds,language_!=0);
        for (int i=PlayStats::Count-1;i>=0;--i) if (ctx.unlocked_mask&(1<<i)) {
            toast_+=Str(T("  ·  解锁 ","  ·  Unlocked "))+T(awards[i].zh,awards[i].en);
            break;
        }
    }
    toast_timer_=3;
}

void PosterWall::SelectGame() {
    if (details_first_ && FocusedCard().has_rom && FocusedCard().full_path!="@bios-only") OpenDetails();
    else TriggerLaunch();
}

void PosterWall::OpenDetails(int tab) {
    const DisplayCard& card=FocusedCard();
    if (!card.has_rom || card.full_path=="@bios-only") return;
    detail_=DetailState();
    detail_.open=true;
    detail_.tab=tab;
    in_sidebar_=false;
    LoadSaveSlots();
    ReadDetailStats(card,false);
    const RomEntry& rom=(*roms_)[page_*8+focus_];
    OfflineTitle title;
    if (OfflineIndex::Instance().Resolve(rom,&title)) detail_.subtitle=language_?title.title_zh:title.title_en;
    if ((detail_.subtitle.empty() || detail_.subtitle==card.title) && !isGeneratedShortName(card.display_name))
        detail_.subtitle=card.display_name;
    if (detail_.subtitle==card.title) detail_.subtitle.clear();
    detail_.core=coreName(card.sys);
    detail_.cheats=cheatCount(app_dir_,card,PlatformForSys(card.sys));
    Str file=rom.full_path.substr(0,rom.full_path.find('|'));
    detail_.path=Str(PlatformForSys(card.sys).sys_dir)+"\\"+SanitizeToUtf8(file.substr(file.find_last_of("\\/")+1));
    if (!rom.zip_member.empty()) detail_.path+=" | "+SanitizeToUtf8(rom.zip_member);
    if (rom.crc32) {
        char buf[16]; sprintf(buf,"%08lX",rom.crc32); detail_.crc=buf;
    }
    const ArcadeFilter& filter=filters_[card.sys];
    std::map<Str,ArcadeFilter::Record>::const_iterator it=filter.metadata.find(ArcadeFilter::Key(card.short_name));
    if (it!=filter.metadata.end()) {
        detail_.maker=it->second.maker;
        detail_.year=it->second.year;
    }
    // Optional per-platform metadata. Only open it on entry, never while paging.
    FILE* meta=fopen((file.substr(0,file.find_last_of("\\/")+1)+"details.tsv").c_str(),"rb");
    if (meta) {
        char buf[2048];
        while (fgets(buf,sizeof(buf),meta)) {
            Str fields[5], row=SanitizeToUtf8(buf);
            if (row.compare(0,3,"\xEF\xBB\xBF")==0) row.erase(0,3);
            size_t pos=0;
            for (int i=0;i<5 && pos<row.size();++i) {
                size_t end=row.find_first_of("\t\r\n",pos);
                fields[i]=row.substr(pos,end-pos);
                if (end==Str::npos || row[end]!='\t') break;
                pos=end+1;
            }
            if (ArcadeFilter::Key(fields[0])!=ArcadeFilter::Key(SanitizeToUtf8(card.short_name))) continue;
            if (!fields[1].empty()) detail_.maker=fields[1];
            if (!fields[2].empty()) detail_.year=fields[2];
            detail_.genre=language_ && !fields[4].empty()?fields[4]:fields[3];
            break;
        }
        fclose(meta);
    }
    Invalidate();
}

void PosterWall::LaunchDetails(bool fresh) {
    int slot=fresh ? -1 : (detail_.tab==2 ? save_sel_ : detail_.latest);
    TriggerLaunch(slot>=0 && save_slot_exists_[slot] ? (uint8_t)slot : 0xff);
}

void PosterWall::DetailAction(int action) {
    Invalidate();
    switch (action) {
    case DT_BACK: detail_.open=false; ui_audio_.PlaySfx(UI_SFX_BACK); return;
    case DT_PLAY: LaunchDetails(); return;
    case DT_NEW_GAME:
        if (detail_.latest>=0) { LaunchDetails(true); return; }
        detail_.tab=2; break;
    case DT_FAV: ToggleFavorite(); return;
    case DT_QUICK:
        if (detail_.tab==1) { detail_.filter=(detail_.filter+1)%3; detail_.page=0; }
        else if (detail_.latest>=0) { TriggerLaunch((uint8_t)detail_.latest); return; }
        else { detail_.tab=2; toast_=T("暂无即时存档","No save states yet"); toast_timer_=2; }
        break;
    case DT_PREV_TAB: case DT_NEXT_TAB:
        detail_.tab=(detail_.tab+(action==DT_NEXT_TAB?1:3))%4;
        break;
    case DT_SLOT_LEFT: case DT_SLOT_RIGHT:
        if (detail_.tab!=2) return;
        save_sel_=(save_sel_+(action==DT_SLOT_RIGHT?1:9))%10;
        break;
    case DT_PREV_PAGE: case DT_NEXT_PAGE:
        if (detail_.tab==1) {
            int ids[PlayStats::Count];
            int count=filterAwards(detail_.stats,detail_.filter,ids);
            if (action==DT_NEXT_PAGE && (detail_.page+1)*4<count) ++detail_.page;
            if (action==DT_PREV_PAGE && detail_.page>0) --detail_.page;
        } else if (detail_.tab==2) save_sel_=((save_sel_/3+(action==DT_NEXT_PAGE?1:3))%4)*3;
        else return;
        break;
    }
    ui_audio_.PlaySfx(UI_SFX_MOVE);
}

void PosterWall::ClickDetails(int x,int y) {
    Invalidate();
    if (y<54 && x<430) DetailAction(DT_BACK);
    else if (x>=56 && x<376 && y>=418 && y<483) DetailAction(DT_PLAY);
    else if (x>=56 && x<376 && y>=490 && y<552) DetailAction(x<216?DT_NEW_GAME:DT_FAV);
    else if (x>=66 && x<110 && y>=90 && y<134) DetailAction(DT_FAV);
    else if (y>=644 && y<703 && x>=644 && x<1244) {
        int actions[]={DT_PLAY,DT_FAV,DT_QUICK,DT_BACK};
        DetailAction(actions[(x-644)/150]);
    } else if (x>=424 && x<1244 && y>=270 && y<318) {
        if (x<474 || x>=1194) DetailAction(x<474?DT_PREV_TAB:DT_NEXT_TAB);
        else detail_.tab=(x-474)/180;
    } else if (x>=424 && x<1244 && y>=330 && y<630) {
        if (detail_.tab==0 && x>=848) detail_.tab=y<495?1:2;
        else if (detail_.tab==1 && y<385 && x>=440 && x<830) {
            detail_.filter=(x-440)/130; detail_.page=0;
        } else if ((detail_.tab==1||detail_.tab==2) && y<385 && x>=1050) {
            DetailAction(x<1147?DT_PREV_PAGE:DT_NEXT_PAGE);
        } else if (detail_.tab==2 && y>=390 && y<592 && x>=444 && x<1224) {
            int slot=save_sel_/3*3+(x-444)/260;
            if (slot==save_sel_) LaunchDetails();
            else if (slot<10) save_sel_=slot;
        }
    }
}

// Keep the prototype's 1280x720 geometry in one place. Data loading and
// achievement evaluation never run in the drawing path.
namespace {
struct Layout {
    D3D9Canvas& c;
    bool en;
    Layout(D3D9Canvas& canvas,bool english):c(canvas),en(english){}
    const char* tr(const char* zh,const char* english) { return en?english:zh; }
    void box(int x,int y,int w,int h,D3DCOLOR color,int r=12) {
        c.FillRoundedRect((float)x,(float)y,(float)w,(float)h,(float)r,color);
    }
    void panel(int x,int y,int w,int h,int r=18) {
        c.FillSoftShadowRect((float)x+1,(float)y+4,(float)w-2,(float)h-2,(float)r,8,0x1e000000);
        box(x,y,w,h,white,r);
    }
    void text(int x,int y,int w,int h,const Str& s,int size=20,D3DCOLOR color=ink,UINT align=DT_LEFT) {
        if (s.empty()) return;
        RECT rc={x,y,x+w,y+h};
        Str clipped=PosterWall::TruncateTitleByWidth(s,w*100/size);
        c.DrawText(size,clipped.c_str(),rc,color,align|DT_VCENTER|DT_SINGLELINE);
    }
    void center(int x,int y,int w,int h,const Str& s,int size=20,D3DCOLOR color=ink) {
        text(x,y,w,h,s,size,color,DT_CENTER);
    }
    void bar(int x,int y,int w,unsigned pct,D3DCOLOR color) {
        box(x,y,w,8,line,4);
        int width=(int)(w*pct/100);
        if (width>0) box(x,y,width,8,color,width<8?width/2:4);
    }
    void medal(int x,int y,int id,bool earned) {
        int pts=awards[id].pts;
        D3DCOLOR color=!earned?0xff78716c:pts>=100?green:pts>=40?0xffa16207:pts>=25?0xff0369a1:0xffb45309;
        D3DCOLOR bg=!earned?0xffeceae4:pts>=100?pale:pts>=40?0xfffef9c3:pts>=25?0xffe0f2fe:0xfffef3c7;
        y+=13;
        box(x-21,y-21,42,42,bg,11);
        c.DrawRoundedRectOutline(x-21.f,y-21.f,42,42,11,2,color);
        switch (id) {
        case PlayStats::First:
            box(x-9,y-12,3,25,color,1); box(x-6,y-11,15,12,color,1);
            c.FillTriangle(x+10.f,y-11.f,x+5.f,y-5.f,x+10.f,y+1.f,bg); break;
        case PlayStats::Hour:
            c.DrawRoundedRectOutline(x-11.f,y-11.f,22,22,11,3,color);
            box(x-1,y-7,3,9,color,1); box(x,y,7,3,color,1); break;
        case PlayStats::Saved:
            box(x-10,y-11,20,22,color,3); box(x-5,y-10,10,6,bg,1);
            box(x-6,y+1,12,8,bg,1); break;
        case PlayStats::Favorite:
            box(x-11,y-9,13,13,color,6); box(x-2,y-9,13,13,color,6);
            c.FillTriangle(x-10.f,y+1.f,x+10.f,y+1.f,(float)x,y+11.f,color); break;
        case PlayStats::TenHours:
            box(x-9,y-6,18,18,color,9);
            c.FillTriangle(x-1.f,y-14.f,x-6.f,y+4.f,x+9.f,y+2.f,color);
            c.FillTriangle(x-7.f,y-9.f,x-9.f,y+2.f,(float)x,(float)y,color); break;
        case PlayStats::Clean:
            box(x-10,y-9,20,15,color,3);
            c.FillTriangle(x-10.f,y+2.f,x+10.f,y+2.f,(float)x,y+13.f,color);
            c.FillTriangle(x-10.f,y-8.f,x+10.f,y-8.f,(float)x,y-12.f,color);
            box(x-1,y-6,3,11,bg,1); break;
        case PlayStats::TwentyHours:
            c.DrawRoundedRectOutline(x-12.f,y-8.f,24,10,5,2,color);
            box(x-7,y-11,14,15,color,5); box(x-1,y,3,10,color,1);
            box(x-6,y+8,12,3,color,1); break;
        case PlayStats::Days:
            c.DrawRoundedRectOutline(x-11.f,y-9.f,22,19,3,2,color);
            box(x-6,y-12,3,8,color,1); box(x+3,y-12,3,8,color,1);
            box(x-10,y-3,20,2,color,0); box(x-5,y+2,4,4,color,1); break;
        case PlayStats::Marathon:
            c.FillTriangle(x+3.f,y-13.f,x-10.f,y+2.f,x+1.f,y+2.f,color);
            c.FillTriangle(x-3.f,y+13.f,x+10.f,y-2.f,x-1.f,y-2.f,color); break;
        case PlayStats::Platinum:
            box(x-11,y+2,22,7,color,1);
            c.FillTriangle(x-13.f,y-7.f,x-11.f,y+7.f,x+1.f,y+5.f,color);
            c.FillTriangle(x+13.f,y-7.f,x+11.f,y+7.f,x-1.f,y+5.f,color);
            c.FillTriangle((float)x,y-11.f,x-9.f,y+4.f,x+9.f,y+4.f,color); break;
        }
        if (!earned) {
            box(x+5,y+5,19,19,color,9);
            c.DrawRoundedRectOutline(x+11.f,y+9.f,7,8,3,2,white);
            box(x+10,y+14,9,6,white,1);
        }
    }
    void graph(const PlayStats& stats,unsigned today) {
        text(444,343,234,32,tr("近 7 日游玩时长","Last 7 days"),24);
        unsigned d=today, val[7], dates[7], sum=0, peak=0;
        for (int i=6;i>=0;--i) {
            dates[i]=d; val[i]=stats.Daily(d); sum+=val[i];
            if (val[i]>peak) peak=val[i];
            d=PlayStats::PreviousDay(d);
        }
        text(674,343,150,32,stats.sessions?duration(sum,en):Str(tr("暂无记录","No data")),20,stats.sessions?green:muted,DT_RIGHT);
        if (!stats.sessions) {
            center(443,408,380,46,tr("尚未开始游玩","Ready for your first run"),26);
            center(443,467,380,32,tr("按 A 开始，暂停菜单不计时","Press A to play. Pauses excluded."),20,muted);
        } else {
            for (int j=0;j<4;++j) box(446,416+j*42,374,1,line,0);
            for (int i=0;i<7;++i) {
                int x=445+i*54;
                unsigned scale=peak>3600?peak:3600;
                int h=val[i]?8+(int)(118.0*val[i]/scale):4;
                box(x+11,542-h,28,h,!val[i]?line:(val[i]==peak?green:0xff55ad53),4);
                if (val[i]) center(x-2,512-h,54,28,val[i]<60?"<1":number(val[i]/60),20,muted);
                center(x-2,547,54,28,i==6?tr("今","Now"):number(dates[i]%100),20,i==6?green:muted);
            }
        }
        text(444,582,186,34,Str(tr("平均 ","Avg "))+(stats.sessions?duration(stats.total/stats.sessions,en):Str("--")),20,muted);
        text(630,582,194,34,Str(tr("最长 ","Best "))+(stats.sessions?duration(stats.longest,en):Str("--")),20,muted,DT_RIGHT);
    }
    void achievements(const PlayStats& stats,int filter,int page) {
        int ids[PlayStats::Count], all[PlayStats::Count];
        int n=filterAwards(stats,filter,ids);
        const char* filters[]={tr("全部","All"),tr("已解锁","Earned"),tr("未解锁","Locked")};
        for (int i=0;i<3;++i) {
            int x=440+i*130;
            box(x,344,122,36,filter==i?green:paper,18);
            center(x,344,122,36,Str(filters[i])+" "+number(filterAwards(stats,i,all)),20,filter==i?white:ink);
        }
        center(838,344,208,36,tr("离线通用里程碑","Local milestones"),20,green);
        int pages=n?(n+3)/4:1;
        if(page>=pages) page=pages-1;
        center(1050,344,184,36,"LT   "+number(page+1)+" / "+number(pages)+"   RT");
        if (!n) center(444,420,780,140,tr("此筛选下暂无成就","No matching achievements"),24,muted);
        for (int i=0;i<4 && i+page*4<n;++i) {
            int id=ids[i+page*4],x=440+(i%2)*400,y=390+(i/2)*116;
            const Award& a=awards[id];
            bool got=stats.unlocked[id]!=0;
            box(x,y,388,108,got?0xfff0f8ef:paper);
            medal(x+30,y+35,id,got);
            text(x+58,y+6,234,30,tr(a.zh,a.en),20,got?green:ink);
            text(x+292,y+6,83,30,"+"+number(a.pts)+tr(" 分"," pts"),20,got?green:muted,DT_RIGHT);
            text(x+58,y+36,324,30,tr(a.ruleZh,a.ruleEn),20,muted);
            if (got) text(x+58,y+69,320,30,dateText(stats.unlocked[id])+tr("  已解锁","  Unlocked"),20,green);
            else {
                unsigned goal,cur=stats.Progress(id,goal);
                bar(x+58,y+82,166,(cur*100)/goal,green);
                Str unit;
                if (goal>=60) { goal/=60;cur/=60;unit=tr("分","m"); }
                text(x+224,y+68,152,34,number(cur)+"/"+number(goal)+unit,20,muted,DT_RIGHT);
            }
        }
    }
    void row(int x,int y,const char* label,const Str& value) {
        text(x,y,125,40,label,20,muted);
        text(x+125,y,245,40,value.empty()?"--":value,20,ink,DT_RIGHT);
    }
};
}

void PosterWall::RenderDetails(D3D9Canvas& canvas) {
    const DisplayCard& card=FocusedCard();
    const SystemPlatformSpec& spec=PlatformForSys(card.sys);
    const PlayStats& s=detail_.stats;
    bool en=language_!=0;
    Layout p(canvas,en);
    unsigned today=PlayStats::Today(),fortnight=0;
    for (unsigned d=today,i=0;i<14;++i,d=PlayStats::PreviousDay(d)) fortnight+=s.Daily(d);
    int recent[PlayStats::Count],earned=filterAwards(s,1,recent);
    int latest=detail_.latest, saves=0;
    for (int i=0;i<10;++i) if (save_slot_exists_[i]) ++saves;
    const Str ratio=DetailAspect(), shader=CurrentShaderLabel();
    const Str platform=T(spec.header_zh,spec.header_en);
    const Str cheats=detail_.cheats?number(detail_.cheats)+T(" 条金手指"," cheats"):T("未检测到金手指","No cheats found");
    Str maker=detail_.maker;
    if (!detail_.year.empty()) maker+=(maker.empty()?"":" / ")+detail_.year;
    const int slot=detail_.tab==2?save_sel_:latest;
    const bool has_slot=slot>=0 && save_slot_exists_[slot];
    Str play=has_slot?T("继续游玩","Resume"):T("开始游戏","Play Game");
    Str hint_play=play;
    if (detail_.tab==2) {
        play=has_slot?T("读取存档","Load Save"):T("从头开始","New Game");
        hint_play=has_slot?Str(T("读槽位 ","Load #"))+number(slot+1):T("从头开始","New Game");
    }
    p.box(0,0,1280,720,paper,0);
    p.text(36,10,780,42,Str("<  ")+platform+"   /   "+T("游戏详情","Game Details"),24);
    p.text(820,10,424,42,detail_.core+"    "+cheats,20,muted,DT_RIGHT);

    p.panel(36,60,360,570,20);
    IDirect3DTexture9* cover=DetailCover(canvas);
    if (cover) canvas.DrawTexture(cover,56,80,320,320,white);
    canvas.DrawRoundedCornerCutout(56,80,320,320,14,white);
    p.box(66,90,44,44,white,22);
    D3DCOLOR heart=card.favorite?red:0xffb1b1aa;
    p.box(75,102,15,15,heart,7); p.box(86,102,15,15,heart,7);
    canvas.FillTriangle(76,113,100,113,88,125,heart);
    p.box(68,352,106,36,0xd0181818,18);
    p.center(68,352,106,36,spec.name_en,20,white);
    if (saves) {
        p.box(258,352,106,36,green,18);
        p.center(258,352,106,36,Str(T("存档 ","SAV "))+number(saves),20,white);
    }
    canvas.DrawGlowRoundedRect(54,416,324,69,17,0.0f,0x8222c55e,3,2.5f);
    p.box(56,418,320,65,green,16);
    canvas.FillTriangle(82,439,82,462,101,450,white);
    p.text(116,418,156,65,play,26,white);
    p.box(272,433,90,35,0xff389337,17);
    p.center(272,433,90,35,has_slot?Str(T("槽位 ","Slot "))+number(slot+1):"A",20,white);
    p.box(56,497,155,52,paper);
    p.center(56,497,155,52,latest>=0?T("从头 [Start]","New [Start]"):T("存档 [Y]","Saves [Y]"));
    p.box(221,497,155,52,card.favorite?0xffffedef:paper);
    p.center(221,497,155,52,card.favorite?T("已收藏 [X]","Favorited [X]"):T("收藏 [X]","Fav [X]"),20,card.favorite?red:ink);
    p.center(56,562,320,48,(en && ratio.find("Classic ")==0?ratio.substr(8):ratio)+"  /  "+shader,20,muted);

    p.text(424,58,earned==10?610:820,52,card.title,34);
    if (earned==10) {
        p.box(1040,62,204,44,pale,22);
        canvas.DrawRoundedRectOutline(1040.0f,62.0f,204.0f,44.0f,22.0f,1.5f,green);
        p.center(1040,62,204,44,T("全成就达成","100% Complete"),20,green);
    }
    Str subtitle=detail_.subtitle;
    if (!maker.empty()) subtitle+=(subtitle.empty()?"":"   /   ")+maker;
    if (!detail_.genre.empty()) subtitle+=(subtitle.empty()?"":"   /   ")+detail_.genre;
    p.text(424,109,820,34,subtitle.empty()?platform:subtitle,20,muted);
    for (int i=0;i<3;++i) p.panel(424+i*279,154,262,102);
    p.text(440,159,130,27,T("累计游玩","Playtime"),20,muted);
    if (s.sessions) p.text(555,159,117,27,number(s.sessions)+T(" 次"," runs"),20,muted,DT_RIGHT);
    const bool played = (s.sessions > 0 || s.total > 0);
    p.text(440,185,238,39,played?duration(s.total,en):Str(T("0 分钟","0 min")),s.total>=36000?26:34,played?green:muted);
    p.text(440,225,238,27,s.sessions?Str(T("近两周 ","2 weeks  "))+duration(fortnight,en):T("开始游玩后自动计时","Auto-tracked on play"),20,muted);
    p.text(719,159,230,27,T("最近游玩","Last Played"),20,muted);
    Str last=T("尚未游玩","Not played");
    if (s.last) {
        char hm[20]; sprintf(hm," %02u:%02u",s.lastTime/100,s.lastTime%100);
        last=s.last==today?Str(T("今天","Today"))+hm:(s.last==PlayStats::PreviousDay(today)?Str(T("昨天","Yesterday"))+hm:dateText(s.last));
    }
    p.text(719,185,235,39,last,26);
    p.text(719,225,235,27,s.sessions?Str(T("单次最长 ","Longest "))+duration(s.longest,en):Str(T("首次体验本作品","New to your library")),20,muted);
    p.text(998,159,218,27,T("游戏成就","Achievements"),20,muted);
    p.text(998,185,155,39,number(earned)+" / 10",34);
    p.box(1154,186,74,34,pale,17);
    p.center(1154,186,74,34,T("离线","Local"),20,green);
    p.bar(998,233,230,earned*10,earned==10?green:0xfff59e0b);

    p.box(424,270,820,48,line,24);
    p.center(424,270,50,48,"LB",20,muted); p.center(1194,270,50,48,"RB",20,muted);
    Str tabs[]={T("概览与时长","Overview"),Str(T("游戏成就 ","Awards "))+number(earned)+"/10",
                Str(T("即时存档 ","Saves "))+number(saves)+"/10",T("档案与信息","Details")};
    for (int i=0;i<4;++i) {
        int x=474+i*180;
        if (i==detail_.tab) p.box(x,274,180,40,white,20);
        p.center(x,270,180,48,tabs[i],20,i==detail_.tab?green:muted);
    }
    p.panel(424,330,820,300);
    if (!detail_.tab) {
        p.graph(s,today);
        p.box(839,350,2,260,line,0);
        p.text(860,342,226,34,T("最近解锁成就","Recent Awards"),24);
        p.text(1086,342,138,34,T("RB 成就 >","RB Awards >"),20,muted,DT_RIGHT);
        for (int i=0;i<2 && i<earned;++i) {
            int best=i;
            for (int j=i+1;j<earned;++j) if (s.unlocked[recent[j]]>=s.unlocked[recent[best]]) best=j;
            std::swap(recent[i],recent[best]);
            int id=recent[i], y=380+i*54;
            p.medal(880,y+12,id,true);
            p.text(916,y,184,48,T(awards[id].zh,awards[id].en));
            p.text(1099,y,126,48,dateText(s.unlocked[id]),20,muted,DT_RIGHT);
        }
        if (!earned) {
            p.text(860,386,360,36,T("还没有解锁成就","No milestones yet"),24);
            p.text(860,426,364,42,T("启动游戏即可解锁「初次启程」","Play to unlock First Launch"),20,muted);
        }
        p.box(860,491,364,1,line,0);
        p.text(860,499,220,40,T("快速继续进度","Quick Resume"),24);
        p.text(1080,499,144,40,T("RB 10槽 >","RB Slots >"),20,muted,DT_RIGHT);
        if (latest>=0) {
            p.box(860,542,100,70,line,10);
            if (save_thumb_ok_[latest]) canvas.DrawTexture(save_thumbs_[latest].texture,860,542,100,70,white);
            else p.center(860,542,100,70,"#"+number(latest+1));
            p.text(975,540,248,36,Str(T("最近存档  ·  槽位 ","Latest  /  Slot "))+number(latest+1));
            p.text(975,576,248,36,save_slot_time_[latest]+"   Y "+T("直读","Load"),20,green);
        } else {
            p.text(860,541,365,36,T("暂无即时存档 (0 / 10)","No save states (0 / 10)"));
            p.text(860,578,365,36,T("可在游戏内菜单保存进度","Save via the in-game menu"),20,muted);
        }
    } else if (detail_.tab==1) p.achievements(s,detail_.filter,detail_.page);
    else if (detail_.tab==2) {
        int first=save_sel_/3*3;
        p.text(444,340,540,40,Str(T("即时存档槽位 ","Save slots "))+number(first+1)+" - "+number(first==9?10:first+3)+" / 10",24);
        p.center(1050,340,178,40,"LT   "+number(first/3+1)+" / 4   RT",20,green);
        for (int i=first;i<first+3 && i<10;++i) {
            int x=444+(i-first)*260;
            p.box(x,390,248,199,paper);
            if (i==save_sel_) canvas.DrawRoundedRectOutline((float)x,390,248,199,12,3,green);
            if (save_thumb_ok_[i]) canvas.DrawTexture(save_thumbs_[i].texture,(float)x+44,399,160,120,white);
            else p.center(x,399,248,120,save_slot_exists_[i]?T("无预览图","No thumbnail"):T("空槽位","Empty Slot"),24,muted);
            p.center(x,520,248,32,Str(T("槽位 ","Slot "))+number(i+1),24,i==save_sel_?green:ink);
            p.center(x,551,248,31,save_slot_exists_[i]?save_slot_time_[i]:T("按 A 从头开始","A  New Game"),20,muted);
        }
        for (int i=0;i<10;++i) p.box(710+i*25,602,i==save_sel_?20:11,11,i==save_sel_?green:save_slot_exists_[i]?0xff52a852:0xffccc8be,5);
    } else {
        p.box(835,350,2,260,line,0);
        p.text(444,347,380,42,T("ROM 与平台档案","ROM & Platform"),24);
        p.row(444,397,T("所属平台","Platform"),platform);
        p.row(444,439,T("厂商 / 年份","Maker / Yr"),maker);
        p.row(444,481,T("文件位置","ROM Path"),detail_.path);
        p.row(444,523,"CRC32",detail_.crc.empty()?T("未计算","Not calculated"):detail_.crc);
        p.row(444,565,T("首次游玩","First Play"),dateText(s.first));
        p.text(855,347,380,42,T("运行配置与数据","Settings & Data"),24);
        p.row(855,397,T("模拟器核心","Core"),detail_.core);
        p.row(855,439,T("画面比例","Aspect"),ratio);
        p.row(855,481,T("画面滤镜","Filter"),shader);
        p.row(855,523,T("金手指文件","Cheats"),cheats);
        p.row(855,565,T("时长数据","History"),"stats\\playtime.tsv");
    }
    p.text(36,644,605,58,latest>=0?T("LB/RB 切换    LT/RT 翻页    Start 从头开始    Back 设置","LB/RB Tabs  LT/RT Page  Start New  Back Settings"):
        T("LB/RB 切换    LT/RT 翻页    Back 设置","LB/RB Tabs   LT/RT Page   Back Settings"),20,muted);
    p.panel(644,644,600,58,29);
    Str actions[]={hint_play,card.favorite?T("取消收藏","Unfav"):T("收藏","Favorite"),detail_.tab==1?T("切筛选","Filter"):latest>=0?T("直读存档","Quick Load"):T("存档","Saves"),T("返回","Back")};
    const char* keys[]={"A","X","Y","B"};
    D3DCOLOR colors[]={green,0xff1f36e0,0xffe0c11f,red};
    for (int i=0;i<4;++i) {
        int x=655+150*i;
        DrawGuideBtnIcon(canvas,i,(float)x,656,34,keys[i],colors[i]);
        p.text(x+38,644,112,58,actions[i]);
    }
}
