using System;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;
using System.Drawing;
using System.Drawing.Imaging;
using System.Drawing.Drawing2D;
using System.Windows.Forms;
using System.Collections.Generic;
using System.ComponentModel;
using System.Security.Cryptography;

class Organizer
{
    public static readonly string[] Platforms = {"nes","md","gb","gbc","gba","snes","arcade","psx","fba","mame","ngp","n64","sms","gg","sg1000","segacd","pce","sgx","pcecd"};
    public static readonly string[] CoreKeys = {"core_nes","core_sega","core_gba","core_gba","core_gba","core_snes","core_arcade","core_psx","core_fba","core_mame","core_ngp","core_n64","core_sega","core_sega","core_sega","core_sega","core_pce","core_pce","core_pce"};
    public static readonly string[] PlatformLabels = {"FC  /  NES","世嘉 MD","Game Boy","Game Boy Color","Game Boy Advance","SFC  /  SNES","街机  /  FBNeo","PlayStation","街机  /  FBA","街机  /  MAME 2003-Plus","Neo Geo Pocket / Color","Nintendo 64","Master System","Game Gear","SG-1000","Sega CD","PC Engine","SuperGrafx","PC Engine CD"};
    public static readonly string[] Formats = {"nes zip","md bin gen smd zip","gb zip","gbc zip","gba zip","sfc smc fig swc zip","zip","m3u cue chd pbp","zip","zip","ngp ngc ngpc npc","z64 v64 n64","sms zip","gg zip","sg zip","cue chd m3u","pce","sgx","cue chd m3u"};
    public static readonly UTF8Encoding Utf = new UTF8Encoding(false,true);
    static readonly StringComparer CI = StringComparer.OrdinalIgnoreCase;
    readonly Dictionary<string,string> names = new Dictionary<string,string>(CI);
    readonly HashSet<string> referenced = new HashSet<string>(CI);
    readonly Dictionary<string,string> documents = new Dictionary<string,string>(CI);
    readonly Dictionary<string,string> errors = new Dictionary<string,string>(CI);
    readonly List<string> additions = new List<string>();
    readonly HashSet<string> keys = new HashSet<string>(CI);
    readonly Action<string> log;
    readonly Dictionary<long,List<string>> pending=new Dictionary<long,List<string>>();
    readonly Dictionary<string,string> known=new Dictionary<string,string>();
    readonly HashSet<string> occupied=new HashSet<string>(CI);
    readonly bool importCheats;

    public static string CoreKeyFor(string system)
    {
        int i=Array.IndexOf(Platforms,system);
        return i>=0?CoreKeys[i]:system;
    }

    public static string CheatDirFor(string system)
    {
        // Platforms sharing a runner can have identical cartridge names.
        if(new[]{"gb","gbc","sms","gg","sg1000","segacd","sgx","pcecd"}.Contains(system)) return system;
        return CoreKeyFor(system);
    }

    public static string[] FormatsFor(string system)
    {
        int i=Array.IndexOf(Platforms,system);
        return i>=0?Formats[i].Split(' '):new string[0];
    }

    bool IsCollection(string file)
    {
        return Ext(file)=="zip" && Path.GetFileName(file).StartsWith("@") &&
            !IsArcade(platform) && !formats.Contains("m3u");
    }

    bool Accepts(string file) { return formats.Contains(Ext(file)) || IsCollection(file); }

    string PlanCartridge(string file)
    {
        long size=new FileInfo(file).Length;
        List<string> candidates;
        if(pending.TryGetValue(size,out candidates))
        {
            foreach(string existing in candidates)
            {
                string id=(IsCollection(existing)?"@":"")+DigestFile(existing);
                if(!known.ContainsKey(id)) known.Add(id,Path.GetFileName(existing));
            }
            pending.Remove(size);
        }
        string digest=DigestFile(file);
        string match, marker=IsCollection(file)?"@":"";
        if(known.TryGetValue(marker+digest,out match)) return match;
        string basis=marker+platform+"_"+digest.Substring(0,16);
        string key=basis;
        int suffix=1;
        while(!occupied.Add(key)) key=basis+"_"+(++suffix);
        return known[marker+digest]=key+"."+Ext(file);
    }

    public static bool IsArcade(string system)
    {
        return system=="arcade" || system=="fba" || system=="mame";
    }

    readonly string src, roms, covers, targetRoot, platform;
    readonly string[] formats;
    public static string Stem(string p) { return Path.GetFileNameWithoutExtension(p); }
    public static string Ext(string p) { return Path.GetExtension(p).TrimStart('.').ToLowerInvariant(); }

    public static string ReadTextAuto(string file)
    {
        byte[] data = File.ReadAllBytes(file);
        if(data.Length>=3 && data[0]==0xEF && data[1]==0xBB && data[2]==0xBF)
            return Encoding.UTF8.GetString(data,3,data.Length-3);
        if(data.Length>=2 && data[0]==0xFF && data[1]==0xFE)
            return Encoding.Unicode.GetString(data,2,data.Length-2);
        if(data.Length>=2 && data[0]==0xFE && data[1]==0xFF)
            return Encoding.BigEndianUnicode.GetString(data,2,data.Length-2);
        try { return Utf.GetString(data); }
        catch(DecoderFallbackException) {
            return Encoding.GetEncoding(936,EncoderFallback.ExceptionFallback,DecoderFallback.ExceptionFallback).GetString(data);
        }
    }

    static string Digest(Stream stream)
    {
        using(var sha = SHA256.Create())
            return BitConverter.ToString(sha.ComputeHash(stream)).Replace("-","").ToLowerInvariant();
    }
    static string DigestFile(string file)
    {
        using(var input = File.OpenRead(file)) return Digest(input);
    }

    public Organizer(string system,string source,string target,Action<string> report)
        : this(system,source,target,true,report) {}

    public Organizer(string system,string source,string target,bool withCheats,Action<string> report)
    {
        platform=system;
        formats=FormatsFor(system);
        targetRoot=Path.GetFullPath(target);
        src=Path.GetFullPath(source).TrimEnd('\\')+"\\";
        roms=Path.GetFullPath(Path.Combine(targetRoot,"Roms",system));
        covers=Path.GetFullPath(Path.Combine(targetRoot,"assets","covers",system));
        if(CI.Equals(src,roms+"\\") || CI.Equals(src,covers+"\\"))
            throw new IOException("请将原始文件放在独立的来源目录。");
        importCheats=withCheats;
        log=report;
    }

    string Resolve(string parent,string reference,bool playlist)
    {
        string item=reference.Trim().Trim('"');
        string path=Path.GetFullPath(Path.Combine(Path.GetDirectoryName(parent),item));
        if(!path.StartsWith(src,StringComparison.OrdinalIgnoreCase) || Path.IsPathRooted(item)
            || item.Contains(":") || !File.Exists(path))
            throw new IOException("引用缺失或超出来源目录 "+item);
        string ext=Ext(path);
        if((playlist && platform!="psx" && ext=="pbp") || !(playlist ? new[]{"cue","chd","pbp"} : new[]{"bin","img","wav","iso"}).Contains(ext))
            throw new IOException("不支持的引用 "+item);
        referenced.Add(path);
        deps[parent].Add(path);
        return Plan(path);
    }

    string Plan(string file)
    {
        if(names.ContainsKey(file)) return names[file];
        string ext=Ext(file), key;
        if(IsArcade(platform))
        {
            key=Stem(file);
            if(key.Length>38 || !Regex.IsMatch(key,@"^[a-zA-Z0-9_-]+$"))
                throw new IOException("请保留街机原版英文集名");
        }
        else if(ext=="cue" || ext=="m3u")
        {
            if(new FileInfo(file).Length>1048576) throw new IOException("清单过大");
            deps[file]=new List<string>();
            bool playlist=ext=="m3u";
            var result=new StringBuilder();
            int count=0;
            foreach(string raw in Regex.Split(ReadTextAuto(file),@"\r\n|\n|\r"))
            {
                string line=raw.Trim();
                if(playlist && line.Length>0 && !line.StartsWith("#"))
                {
                    line=Resolve(file,line,true);
                    count++;
                }
                else if(!playlist && Regex.IsMatch(line,@"^FILE\b",RegexOptions.IgnoreCase))
                {
                    var m=Regex.Match(line,"^FILE\\s+(?:\"([^\"]+)\"|(\\S+))\\s+(\\w+)$",RegexOptions.IgnoreCase);
                    if(!m.Success) throw new IOException("无法解析 "+line);
                    line="FILE \""+Resolve(file,m.Groups[1].Value+m.Groups[2].Value,false)+"\" "+m.Groups[3].Value;
                    count++;
                }
                result.AppendLine(line);
            }
            if(count==0) throw new IOException("没有有效的光盘引用");
            documents[file]=result.ToString();
            using(var stream=new MemoryStream(Utf.GetBytes(documents[file])))
                key=platform+"_"+Digest(stream).Substring(0,16);
        }
        else if(platform!="psx" && platform!="segacd" && platform!="pcecd") return names[file]=PlanCartridge(file);
        else key=platform+"_"+DigestFile(file).Substring(0,16);
        names.Add(file,key+"."+ext);
        return names[file];
    }

    void SaveCover(string file,string key)
    {
        string dest=Path.Combine(covers,key+".png");
        if(File.Exists(dest)) return;
        foreach(string ext in new[]{".png",".jpg",".jpeg"})
        {
            string picture=Path.ChangeExtension(file,ext);
            if(!File.Exists(picture)) continue;
            using(var image=Image.FromFile(picture))
            using(var bmp=new Bitmap(256,256))
            {
                using(Graphics g=Graphics.FromImage(bmp))
                {
                    g.InterpolationMode=InterpolationMode.HighQualityBicubic;
                    float scale=Math.Max(256f/image.Width,256f/image.Height);
                    float w=image.Width*scale,h=image.Height*scale;
                    g.DrawImage(image,(256-w)/2,(256-h)/2,w,h);
                }
                using(var bytes=new MemoryStream())
                {
                    bmp.Save(bytes,ImageFormat.Png);
                    Publish(dest,bytes.ToArray(),null);
                }
            }
            break;
        }
    }

    void SaveSidecarCheat(string file,string key)
    {
        if(!importCheats) return;
        string cht=Path.ChangeExtension(file,".cht");
        if(!File.Exists(cht)) return;
        int skipped;
        string normalized=CheatImporter.NormalizeChtFile(cht,true,out skipped);
        if(normalized==null)
        {
            log("金手指跳过  "+Path.GetFileName(cht)+"  未找到有效条目");
            return;
        }
        string state=CheatImporter.WriteCheatFile(targetRoot,platform,key,normalized);
        log("金手指  "+Path.GetFileName(cht)+"  →  data\\cheats\\"+CheatDirFor(platform)+"\\"+key+".cht ("+state+(skipped>0?", 跳过 "+skipped:"")+")");
    }

    public static void Publish(string dest,byte[] bytes,string source)
    {
        Directory.CreateDirectory(Path.GetDirectoryName(dest));
        string temp=Path.Combine(Path.GetDirectoryName(dest),Guid.NewGuid().ToString("N")+".tmp");
        try
        {
            if(source==null) File.WriteAllBytes(temp,bytes);
            else File.Copy(source,temp);
            if(File.Exists(dest))
                File.Replace(temp,dest,dest+".bak");
            else
                File.Move(temp,dest);
        }
        finally { if(File.Exists(temp)) File.Delete(temp); }
    }

    bool CopyGame(string file)
    {
        string dest=Path.Combine(roms,names[file]);
        bool doc=documents.ContainsKey(file);
        if(File.Exists(dest))
        {
            if(doc ? ReadTextAuto(dest)!=documents[file] : DigestFile(file)!=DigestFile(dest))
                throw new IOException("目标有不同内容，已保留 "+names[file]);
            return false;
        }
        if(doc) Publish(dest,Utf.GetBytes(documents[file]),null);
        else Publish(dest,null,file);
        return true;
    }

    public int Run()
    {
        string[] inputs=Directory.GetFiles(src).Where(Accepts)
            .OrderBy(f=>Ext(f)=="m3u"?0:Ext(f)=="cue"?1:2).ThenBy(f=>f,CI).ToArray();
        if(inputs.Length==0) throw new IOException("来源目录中没有该平台的游戏，请检查平台和目录。");
        Directory.CreateDirectory(roms);
        Directory.CreateDirectory(covers);
        string index=Path.Combine(roms,"games.txt");
        string old=File.Exists(index)?ReadTextAuto(index):"";
        foreach(string line in old.Split('\n'))
        {
            var parts=line.Split(new[]{'=','＝'},2);
            if(parts.Length!=2 || line.TrimStart().StartsWith("#") || parts[1].Trim()=="") continue;
            string k=parts[0].Trim();
            keys.Add(Accepts(k)?Stem(k):k);
        }
        occupied.UnionWith(keys);
        if(!IsArcade(platform) && platform!="psx" && platform!="segacd" && platform!="pcecd")
        {
            foreach(string path in Directory.GetFiles(roms).OrderBy(p=>p,CI))
            {
                if(!Accepts(path)) continue;
                occupied.Add(Stem(path));
                long size=new FileInfo(path).Length;
                if(!pending.ContainsKey(size)) pending[size]=new List<string>();
                pending[size].Add(path);
            }
        }
        int failed=0,done=0,reused=0;
        foreach(string file in inputs)
        {
            log("检查  "+Path.GetFileName(file));
            try { Plan(file); }
            catch(Exception e) { errors[file]=e.Message; }
        }
        foreach(string file in inputs)
        {
            if(errors.ContainsKey(file))
            {
                log("跳过  "+Path.GetFileName(file)+"  "+errors[file]);
                failed++;
                continue;
            }
            if(referenced.Contains(file)) continue;
            try
            {
                if(documents.ContainsKey(file)) CopyDependencies(file);
                bool created=CopyGame(file);
                if(!created) reused++;
                string key=Stem(names[file]);
                if(!IsArcade(platform) && keys.Add(key)) additions.Add(key+"="+Stem(file).Trim());
                done++;
                log((created?"新增  ":"沿用  ")+Path.GetFileName(file)+"  →  "+names[file]);
                try { SaveCover(file,key); }
                catch(Exception e) { failed++; log("封面失败  "+e.Message); }
                try { SaveSidecarCheat(file,key); }
                catch(Exception e) { failed++; log("金手指失败  "+e.Message); }
            }
            catch(Exception e) { failed++; log("跳过  "+Path.GetFileName(file)+"  "+e.Message); }
        }
        if(additions.Count>0)
        {
            string temp=Path.Combine(roms,"titles_"+Guid.NewGuid().ToString("N").Substring(0,12)+".tmp");
            string content=old+(old.Length>0 && !old.EndsWith("\n")?"\r\n":"")+String.Join("\r\n",additions)+"\r\n";
            File.WriteAllText(temp,content,Utf);
            if(File.Exists(index))
            {
                if(ReadTextAuto(index)!=old) throw new IOException("整理期间 games.txt 已被修改，请重新整理。");
                File.Replace(temp,index,index+".bak");
            }
            else File.Move(temp,index);
        }
        log(String.Format("新增 {0} 款，沿用 {1} 项，新增 {2} 条标题，{3} 项需检查",done-reused,reused,additions.Count,failed));
        return failed;
    }

    readonly Dictionary<string,List<string>> deps=new Dictionary<string,List<string>>(CI);
    void CopyDependencies(string file)
    {
        foreach(string child in deps[file])
        {
            if(documents.ContainsKey(child)) CopyDependencies(child);
            CopyGame(child);
        }
    }

    [STAThread]
    static int Main(string[] args)
    {
        if(args.Length>=4 && args[0]=="--import")
        {
            Console.SetOut(new StreamWriter(Console.OpenStandardOutput(),Utf){AutoFlush=true});
            Console.SetError(new StreamWriter(Console.OpenStandardError(),Utf){AutoFlush=true});
            try { return new Organizer(args[1],args[2],args[3],true,Console.WriteLine).Run()==0?0:1; }
            catch(Exception e) { Console.Error.WriteLine(e.Message); return 2; }
        }
        if(args.Length>=4 && args[0]=="--import-cheats")
        {
            Console.SetOut(new StreamWriter(Console.OpenStandardOutput(),Utf){AutoFlush=true});
            Console.SetError(new StreamWriter(Console.OpenStandardError(),Utf){AutoFlush=true});
            try {
                bool translate=!args.Any(a=>a=="--no-translate");
                int unmatched=new CheatImporter(args[1],args[2],args[3],translate,Console.WriteLine).Run();
                return unmatched>=0?0:1;
            }
            catch(Exception e) { Console.Error.WriteLine(e.Message); return 2; }
        }
        if(args.Length>=2 && args[0]=="--translate-cheats")
        {
            Console.SetOut(new StreamWriter(Console.OpenStandardOutput(),Utf){AutoFlush=true});
            Console.SetError(new StreamWriter(Console.OpenStandardError(),Utf){AutoFlush=true});
            try {
                bool backup=args.Any(a=>a=="--backup");
                bool overwriteZh=args.Any(a=>a=="--overwrite-zh");
                CheatTranslator.TranslatePath(args[1],backup,overwriteZh,Console.WriteLine);
                return 0;
            }
            catch(Exception e) { Console.Error.WriteLine(e.Message); return 2; }
        }
        Application.EnableVisualStyles();
        Application.Run(new Window());
        return 0;
    }
}

class CheatImporter
{
    static readonly StringComparer CI = StringComparer.OrdinalIgnoreCase;
    readonly string platformFilter; // "all" or a key in Organizer.Platforms
    readonly string sourcePath;
    readonly string targetRoot;
    readonly bool translateCheats;
    readonly Action<string> log;

    class RomEntry
    {
        public string Platform;
        public string ShortName;
        public List<string> Aliases = new List<string>();
    }

    class MatchedCheat
    {
        public string SourceFile;
        public int Score;
        public string Content;
        public int ValidCount;
        public int SkippedCount;
    }

    public CheatImporter(string platform,string source,string target,Action<string> report)
        : this(platform,source,target,true,report) {}

    public CheatImporter(string platform,string source,string target,bool translate,Action<string> report)
    {
        platformFilter=String.IsNullOrWhiteSpace(platform)?"all":platform.Trim().ToLowerInvariant();
        sourcePath=Path.GetFullPath(source);
        targetRoot=Path.GetFullPath(target);
        translateCheats=translate;
        log=report;
    }

    static string StripBracketTags(string name)
    {
        if(name==null) return "";
        string s=Regex.Replace(name,@"\s*[\(\[（【][^)\]）】]*[\)\]）】]"," ");
        return s.Trim();
    }

    public static string NormalizeTitle(string name)
    {
        if(String.IsNullOrEmpty(name)) return "";
        string s=StripBracketTags(name);
        s=s.ToLowerInvariant();
        s=Regex.Replace(s,@"[\s\-_':,.!&/+·・：，。！]+","");
        return s;
    }

    static int VariantScore(string baseName,string romShortName,bool isExactShort)
    {
        if(isExactShort) return 2000;
        string low=baseName.ToLowerInvariant();
        if(low.Contains("game buster")) return -1;
        int score=100;
        if(low.Contains("gameshark")) score+=1000;
        else if(low.Contains("game genie")) score+=900;
        else if(low.Contains("action replay") || low.Contains("pro action")) score+=500;
        if(low.Contains("(usa)") || low.Contains("(world)")) score+=20;
        if(Regex.IsMatch(baseName,@"[\u4e00-\u9fff]")) score+=300;
        if(String.Equals(baseName,romShortName,StringComparison.OrdinalIgnoreCase)) score+=500;
        return score;
    }

    static bool TryParseKey(string key,out int idx,out string field)
    {
        idx=0; field="";
        if(!key.StartsWith("cheat",StringComparison.OrdinalIgnoreCase)) return false;
        int p=5;
        while(p<key.Length && key[p]>='0' && key[p]<='9') p++;
        if(p==5 || p>=key.Length || key[p]!='_') return false;
        idx=int.Parse(key.Substring(5,p-5));
        field=key.Substring(p+1).ToLowerInvariant();
        return true;
    }

    static string Unquote(string s)
    {
        string t=s.Trim();
        if(t.Length>=2 && t[0]=='"' && t[t.Length-1]=='"') return t.Substring(1,t.Length-2);
        return t;
    }

    class RawEntry
    {
        public string Desc="";
        public string DescZh="";
        public string DescEn="";
        public string Code="";
        public Dictionary<string,string> Extra = new Dictionary<string,string>(CI);
    }

    public static string NormalizeChtFile(string path,out int skipped)
    {
        return NormalizeChtFile(path,true,out skipped);
    }

    public static string NormalizeChtFile(string path,bool translate,out int skipped)
    {
        skipped=0;
        string text=Organizer.ReadTextAuto(path);
        var byIdx=new SortedDictionary<int,RawEntry>();
        foreach(string rawLine in Regex.Split(text,@"\r\n|\n|\r"))
        {
            string line=rawLine.Trim();
            if(line.Length==0 || line.StartsWith("#") || line.StartsWith(";") || line.StartsWith("[")) continue;
            int eq=line.IndexOf('=');
            if(eq<=0) continue;
            string key=line.Substring(0,eq).Trim();
            string val=line.Substring(eq+1).Trim();
            int idx; string field;
            if(!TryParseKey(key,out idx,out field)) continue;
            RawEntry e;
            if(!byIdx.TryGetValue(idx,out e)) byIdx[idx]=e=new RawEntry();
            if(field=="desc") e.Desc=Unquote(val);
            else if(field=="desc_zh") e.DescZh=Unquote(val);
            else if(field=="desc_en") e.DescEn=Unquote(val);
            else if(field=="code") e.Code=Unquote(val);
            else if(field=="handler" || field=="address" || field=="value" ||
                    field=="memory_search_size" || field=="big_endian" ||
                    field=="cheat_type" || field=="address_mask")
                e.Extra[field]=Unquote(val);
        }

        var valid=new List<RawEntry>();
        foreach(var kv in byIdx)
        {
            RawEntry e=kv.Value;
            bool hasCode=!String.IsNullOrWhiteSpace(e.Code);
            string h;
            bool hasMem=(e.Extra.TryGetValue("handler",out h) && h=="2" || !e.Extra.ContainsKey("handler"))
                && e.Extra.ContainsKey("address") && e.Extra.ContainsKey("value");
            if(!hasCode && !hasMem)
            {
                skipped++;
                continue;
            }
            valid.Add(e);
        }
        if(valid.Count==0) return null;
        var sb=new StringBuilder();
        sb.AppendLine("cheats = "+valid.Count);
        for(int i=0;i<valid.Count;i++)
        {
            RawEntry e=valid[i];
            string desc=String.IsNullOrWhiteSpace(e.Desc)?(e.Code.Length>0?e.Code:"RAM "+e.Extra["address"]):e.Desc;
            desc=CheatTranslator.DecodeHtmlEntities(desc).Trim().Replace("\"","'");
            string descZh=String.IsNullOrWhiteSpace(e.DescZh)?"":CheatTranslator.DecodeHtmlEntities(e.DescZh).Trim().Replace("\"","'");
            string descEn=String.IsNullOrWhiteSpace(e.DescEn)?"":CheatTranslator.DecodeHtmlEntities(e.DescEn).Trim().Replace("\"","'");
            if(translate && !CheatTranslator.ContainsChinese(desc) && !CheatTranslator.ContainsChinese(descZh))
            {
                string zh=CheatTranslator.Translate(desc).Replace("\"","'");
                if(CheatTranslator.ContainsChinese(zh)) descZh=zh;
            }
            sb.AppendLine("cheat"+i+"_desc = \""+desc+"\"");
            if(!String.IsNullOrWhiteSpace(descZh))
                sb.AppendLine("cheat"+i+"_desc_zh = \""+descZh+"\"");
            if(!String.IsNullOrWhiteSpace(descEn))
                sb.AppendLine("cheat"+i+"_desc_en = \""+descEn+"\"");
            if(!String.IsNullOrWhiteSpace(e.Code))
            {
                sb.AppendLine("cheat"+i+"_code = \""+e.Code.Replace("\"","'")+"\"");
            }
            else
            {
                sb.AppendLine("cheat"+i+"_handler = \"2\"");
                foreach(string k in new[]{"address","value","memory_search_size","big_endian","cheat_type","address_mask"})
                {
                    string v;
                    if(e.Extra.TryGetValue(k,out v))
                        sb.AppendLine("cheat"+i+"_"+k+" = \""+v+"\"");
                }
            }
        }
        return sb.ToString();
    }

    public static string WriteCheatFile(string targetRoot,string platform,string shortName,string content)
    {
        string cheatDir=Organizer.CheatDirFor(platform);
        string dest=Path.Combine(targetRoot,"data","cheats",cheatDir,shortName+".cht");
        if(File.Exists(dest))
        {
            string old="";
            try { old=Organizer.ReadTextAuto(dest); } catch {}
            if(old==content) return "已最新";
            Organizer.Publish(dest,Organizer.Utf.GetBytes(content),null);
            return "已更新(旧版已备份 .bak)";
        }
        Organizer.Publish(dest,Organizer.Utf.GetBytes(content),null);
        return "已新增";
    }

    static string DetectPlatformFromPath(string file)
    {
        string low=file.ToLowerInvariant();
        if(low.Contains("nintendo entertainment system") || low.Contains("\\nes\\") || low.Contains("famicom")) return "nes";
        if(low.Contains("super nintendo") || low.Contains("\\snes\\") || low.Contains("super famicom")) return "snes";
        if(low.Contains("game boy advance") || low.Contains("\\gba\\")) return "gba";
        if(low.Contains("game boy color") || low.Contains("\\gbc\\")) return "gbc";
        if(low.Contains("game boy") || low.Contains("\\gb\\")) return "gb";
        foreach(string sys in new[]{"sms","gg","sg1000","segacd","sgx","pcecd","pce"})
            if(low.Contains("\\"+sys+"\\")) return sys;
        if(low.Contains("mega drive") || low.Contains("genesis") || low.Contains("\\md\\")) return "md";
        if(low.Contains("playstation") || low.Contains("\\psx\\") || low.Contains("ps1")) return "psx";
        if(low.Contains("neo geo pocket") || low.Contains("\\ngp\\") || low.Contains("ngpc")) return "ngp";
        if(low.Contains("nintendo 64") || low.Contains("\\n64\\")) return "n64";
        if(low.Contains("mame") || low.Contains("core_mame")) return "mame";
        if(low.Contains("fbneo") || low.Contains("finalburn neo") || low.Contains("core_arcade")) return "arcade";
        if(low.Contains("\\fba\\") || low.Contains("core_fba") || low.Contains("fb alpha")) return "fba";
        return null;
    }

    List<RomEntry> ScanLibrary()
    {
        var result=new List<RomEntry>();
        var idxByShort=new Dictionary<string,List<string>>(CI);
        string indexDat=Path.Combine(targetRoot,"assets","db","games_index.dat");
        if(File.Exists(indexDat))
        {
            foreach(string raw in Regex.Split(Organizer.ReadTextAuto(indexDat),@"\r\n|\n|\r"))
            {
                string line=raw.Trim();
                if(line.Length==0 || line.StartsWith("#")) continue;
                string[] parts=line.Split(',');
                if(parts.Length<3) continue;
                string sn=parts[1].Trim();
                if(sn.Length==0) continue;
                List<string> names;
                if(!idxByShort.TryGetValue(sn,out names)) idxByShort[sn]=names=new List<string>();
                if(parts[2].Trim().Length>0) names.Add(parts[2].Trim());
                if(parts.Length>=4 && parts[3].Trim().Length>0) names.Add(parts[3].Trim());
            }
        }

        string[] targets=platformFilter=="all"?Organizer.Platforms:new[]{platformFilter};
        foreach(string p in targets)
        {
            string romDir=Path.Combine(targetRoot,"Roms",p);
            if(!Directory.Exists(romDir)) continue;
            string[] fmts=Organizer.FormatsFor(p);
            var titleMap=new Dictionary<string,List<string>>(CI);
            string gamesTxt=Path.Combine(romDir,"games.txt");
            if(File.Exists(gamesTxt))
            {
                foreach(string raw in Regex.Split(Organizer.ReadTextAuto(gamesTxt),@"\r\n|\n|\r"))
                {
                    string line=raw.Trim();
                    if(line.Length==0 || line.StartsWith("#")) continue;
                    string[] parts=line.Split(new[]{'=','＝'},2);
                    if(parts.Length!=2 || parts[1].Trim().Length==0) continue;
                    string k=parts[0].Trim();
                    if(fmts.Contains(Organizer.Ext(k))) k=Organizer.Stem(k);
                    List<string> list;
                    if(!titleMap.TryGetValue(k,out list)) titleMap[k]=list=new List<string>();
                    list.Add(parts[1].Trim());
                }
            }
            var seen=new HashSet<string>(CI);
            foreach(string f in Directory.GetFiles(romDir))
            {
                if(!fmts.Contains(Organizer.Ext(f))) continue;
                string sn=Organizer.Stem(f);
                if(!seen.Add(sn)) continue;
                var entry=new RomEntry{Platform=p,ShortName=sn};
                List<string> custom;
                if(titleMap.TryGetValue(sn,out custom)) entry.Aliases.AddRange(custom);
                List<string> built;
                if(idxByShort.TryGetValue(sn,out built)) entry.Aliases.AddRange(built);
                result.Add(entry);
            }
        }
        return result;
    }

    class MameGroup
    {
        public string Name;
        public List<string> Writes = new List<string>();
        public bool Valid = true;
    }

    int ImportMameDat(string datFile,Dictionary<string,RomEntry> mameRoms)
    {
        if(mameRoms.Count==0)
        {
            log("跳过  "+Path.GetFileName(datFile)+"  目标目录 Roms\\mame\\ 中暂无游戏");
            return 0;
        }
        var groups=new Dictionary<string,List<MameGroup>>(CI);
        var current=new Dictionary<string,MameGroup>(CI);
        foreach(string raw in Regex.Split(Organizer.ReadTextAuto(datFile),@"\r\n|\n|\r"))
        {
            if(raw.Length==0 || raw[0]==';' || raw[0]=='#') continue;
            int colon=raw.IndexOf(':');
            if(colon<=0) continue;
            string game=raw.Substring(0,colon).Trim();
            if(!mameRoms.ContainsKey(game)) continue;
            string[] fields=raw.Split(':');
            if(fields.Length<5)
            {
                MameGroup cur;
                if(current.TryGetValue(game,out cur)) cur.Valid=false;
                continue;
            }
            string type=fields[4];
            if(!Regex.IsMatch(type,@"^[56]\d\d$"))
            {
                current.Remove(game);
                if(type!="000" || fields.Length<6) continue;
                var g=new MameGroup{Name=fields[5].Trim()};
                List<MameGroup> list;
                if(!groups.TryGetValue(game,out list)) groups[game]=list=new List<MameGroup>();
                list.Add(g);
                current[game]=g;
            }
            else
            {
                MameGroup g;
                if(!current.TryGetValue(game,out g)) continue;
                if(type!="500") { g.Valid=false; continue; }
            }
            MameGroup target=current[game];
            int cpu;
            if(!Regex.IsMatch(fields[1],@"^[0-9]{1,2}$") ||
               !int.TryParse(fields[1],out cpu) ||
               !Regex.IsMatch(fields[2],@"^[0-9a-fA-F]{1,8}$") ||
               !Regex.IsMatch(fields[3],@"^[0-9a-fA-F]{1,2}$") ||
               target.Writes.Count>=32)
            {
                target.Valid=false;
                continue;
            }
            target.Writes.Add(cpu.ToString("X")+":"+fields[2].ToUpperInvariant()+":"+fields[3].ToUpperInvariant());
        }

        int exportedGames=0;
        foreach(var kv in groups)
        {
            var seenCodes=new HashSet<string>(CI);
            var valid=new List<MameGroup>();
            foreach(var g in kv.Value)
            {
                if(!g.Valid || g.Writes.Count==0) continue;
                string code=String.Join("+",g.Writes.ToArray());
                if(seenCodes.Add(code)) valid.Add(g);
            }
            if(valid.Count==0) continue;
            var sb=new StringBuilder();
            sb.AppendLine("cheats = "+valid.Count);
            for(int i=0;i<valid.Count;i++)
            {
                string desc=CheatTranslator.DecodeHtmlEntities(valid[i].Name).Trim().Replace("\"","'");
                sb.AppendLine("cheat"+i+"_desc = \""+desc+"\"");
                if(translateCheats && !CheatTranslator.ContainsChinese(desc))
                {
                    string zh=CheatTranslator.Translate(desc).Replace("\"","'");
                    if(CheatTranslator.ContainsChinese(zh))
                        sb.AppendLine("cheat"+i+"_desc_zh = \""+zh+"\"");
                }
                sb.AppendLine("cheat"+i+"_code = \""+String.Join("+",valid[i].Writes.ToArray())+"\"");
            }
            string state=WriteCheatFile(targetRoot,"mame",kv.Key,sb.ToString());
            log("MAME  "+kv.Key+".cht  ("+valid.Count+" 条, "+state+")");
            exportedGames++;
        }
        return exportedGames;
    }

    public int Run()
    {
        if(!File.Exists(sourcePath) && !Directory.Exists(sourcePath))
            throw new IOException("找不到金手指来源路径。");
        List<RomEntry> library=ScanLibrary();
        if(library.Count==0)
            throw new IOException("目标目录 Roms 中没有找到已导入的游戏，请先整理游戏。");

        var byExact=new Dictionary<string,List<RomEntry>>(CI);
        var byNorm=new Dictionary<string,List<RomEntry>>(CI);
        var mameRoms=new Dictionary<string,RomEntry>(CI);
        foreach(RomEntry r in library)
        {
            List<RomEntry> l;
            if(!byExact.TryGetValue(r.ShortName,out l)) byExact[r.ShortName]=l=new List<RomEntry>();
            l.Add(r);
            string nShort=NormalizeTitle(r.ShortName);
            if(nShort.Length>0)
            {
                if(!byNorm.TryGetValue(nShort,out l)) byNorm[nShort]=l=new List<RomEntry>();
                if(!l.Contains(r)) l.Add(r);
            }
            foreach(string alias in r.Aliases)
            {
                string n=NormalizeTitle(alias);
                if(n.Length==0) continue;
                if(!byNorm.TryGetValue(n,out l)) byNorm[n]=l=new List<RomEntry>();
                if(!l.Contains(r)) l.Add(r);
            }
            if(r.Platform=="mame") mameRoms[r.ShortName]=r;
        }

        var files=File.Exists(sourcePath)
            ? new[]{sourcePath}
            : Directory.GetFiles(sourcePath,"*.*",SearchOption.AllDirectories)
                .Where(f=>Organizer.Ext(f)=="cht" || Organizer.Ext(f)=="dat")
                .OrderBy(f=>f,CI).ToArray();
        if(files.Length==0)
            throw new IOException("来源中没有找到 .cht 或 .dat 金手指文件。");

        var bestMatch=new Dictionary<string,MatchedCheat>(CI);
        int unmatched=0, datImported=0;

        foreach(string file in files)
        {
            string ext=Organizer.Ext(file);
            if(ext=="dat")
            {
                if(platformFilter=="all" || platformFilter=="mame")
                {
                    log("解析 MAME 数据库  "+Path.GetFileName(file));
                    datImported+=ImportMameDat(file,mameRoms);
                }
                continue;
            }
            string baseName=Organizer.Stem(file);
            string hintPlat=platformFilter!="all"?platformFilter:DetectPlatformFromPath(file);
            List<RomEntry> cands=null;
            bool exact=false;
            if(byExact.TryGetValue(baseName,out cands)) exact=true;
            else
            {
                string norm=NormalizeTitle(baseName);
                if(norm.Length>0) byNorm.TryGetValue(norm,out cands);
            }
            if(cands==null || cands.Count==0)
            {
                unmatched++;
                if(files.Length<=30) log("未匹配  "+Path.GetFileName(file));
                continue;
            }
            if(hintPlat!=null)
            {
                var filtered=cands.Where(r=>r.Platform==hintPlat).ToList();
                if(filtered.Count>0) cands=filtered;
            }
            int skipped;
            string content=NormalizeChtFile(file,translateCheats,out skipped);
            if(content==null)
            {
                unmatched++;
                log("跳过  "+Path.GetFileName(file)+"  未找到有效金手指条目");
                continue;
            }
            int validCount=Regex.Matches(content,@"(?m)^cheat\d+_desc\s*=").Count;
            foreach(RomEntry r in cands)
            {
                int score=VariantScore(baseName,r.ShortName,exact);
                if(score<0) continue;
                string key=r.Platform+"|"+r.ShortName;
                MatchedCheat prev;
                if(!bestMatch.TryGetValue(key,out prev) || score>prev.Score)
                    bestMatch[key]=new MatchedCheat{SourceFile=file,Score=score,Content=content,ValidCount=validCount,SkippedCount=skipped};
            }
        }

        int imported=0;
        foreach(var kv in bestMatch.OrderBy(x=>x.Key,CI))
        {
            string[] parts=kv.Key.Split('|');
            string state=WriteCheatFile(targetRoot,parts[0],parts[1],kv.Value.Content);
            log("导入  "+Path.GetFileName(kv.Value.SourceFile)+"  →  data\\cheats\\"+Organizer.CheatDirFor(parts[0])+"\\"+parts[1]+".cht ("+kv.Value.ValidCount+" 条"+(kv.Value.SkippedCount>0?", 跳过 "+kv.Value.SkippedCount:"")+", "+state+")");
            imported++;
        }

        log(String.Format("完成：导入 {0} 款 .cht，MAME 数据库匹配 {1} 款，未匹配/跳过 {2} 个文件",imported,datImported,unmatched));
        return unmatched;
    }
}

class Window : Form
{
    static TextBox AddFolderRow(Control parent,string label,int y,string hint,bool allowFiles)
    {
        parent.Controls.Add(new Label{Text=label,Left=20,Top=y,AutoSize=true});
        var box=new TextBox{Left=20,Top=y+26,Width=allowFiles?396:492,AllowDrop=true};
        WireDrop(box);
        parent.Controls.Add(box);
        if(allowFiles)
        {
            var pickFile=new Button{Left=424,Top=y+24,Width=88,Height=30,Text="选择文件"};
            pickFile.Click+=delegate {
                using(var dialog=new OpenFileDialog{Title=hint,Filter="金手指文件 (*.cht;*.dat)|*.cht;*.dat|所有文件 (*.*)|*.*"})
                    if(dialog.ShowDialog(parent)==DialogResult.OK) box.Text=dialog.FileName;
            };
            var pickDir=new Button{Left=520,Top=y+24,Width=92,Height=30,Text="选择文件夹"};
            pickDir.Click+=delegate {
                using(var dialog=new FolderBrowserDialog{Description=hint,SelectedPath=Directory.Exists(box.Text)?box.Text:""})
                    if(dialog.ShowDialog(parent)==DialogResult.OK) box.Text=dialog.SelectedPath;
            };
            parent.Controls.AddRange(new Control[]{pickFile,pickDir});
        }
        else
        {
            var browse=new Button{Left=520,Top=y+24,Width=92,Height=30,Text="选择目录"};
            browse.Click+=delegate {
                using(var dialog=new FolderBrowserDialog{Description=hint,SelectedPath=box.Text})
                    if(dialog.ShowDialog(parent)==DialogResult.OK) box.Text=dialog.SelectedPath;
            };
            parent.Controls.Add(browse);
        }
        return box;
    }

    static void WireDrop(TextBox box)
    {
        box.DragEnter+=delegate(object s,DragEventArgs e) {
            e.Effect=e.Data.GetDataPresent(DataFormats.FileDrop)?DragDropEffects.Copy:DragDropEffects.None;
        };
        box.DragDrop+=delegate(object s,DragEventArgs e) {
            string[] items=(string[])e.Data.GetData(DataFormats.FileDrop);
            if(items!=null && items.Length>0) box.Text=items[0];
        };
    }

    public Window()
    {
        Text="LiangJH360  ·  游戏与金手指整理工具";
        Font=new Font("Microsoft YaHei UI",9.5f);
        AutoScaleMode=AutoScaleMode.Dpi;
        ClientSize=new Size(660,590);
        FormBorderStyle=FormBorderStyle.FixedSingle;
        MaximizeBox=false;
        BackColor=Color.White;
        StartPosition=FormStartPosition.CenterScreen;

        var tabs=new TabControl{Left=12,Top=12,Width=636,Height=566};
        var tabGames=new TabPage("整理游戏"){BackColor=Color.White};
        var tabCheats=new TabPage("导入金手指"){BackColor=Color.White};
        tabs.TabPages.Add(tabGames);
        tabs.TabPages.Add(tabCheats);
        Controls.Add(tabs);

        // --- Tab 1: 整理游戏 ---
        var systems=new ComboBox{Left=20,Top=20,Width=196,DropDownStyle=ComboBoxStyle.DropDownList};
        systems.Items.AddRange(Organizer.PlatformLabels);
        systems.SelectedIndex=0;
        var hint=new Label{Left=228,Top=22,Width=390,Height=40,ForeColor=Color.DarkSlateGray};
        Action update=delegate {
            string p=Organizer.Platforms[systems.SelectedIndex];
            hint.Text=Organizer.IsArcade(p)?"请选择对应核心的 ROM 集，保留原始 ZIP 文件名。":
                p=="segacd" || p=="pcecd"?"支持 CHD、CUE 和 M3U。请带齐关联文件。":
                p=="psx"?"支持 CHD、PBP、CUE 和 M3U。请带齐关联文件。":
                p=="ngp"?"支持 NGP / NGPC（.ngp/.ngc/.ngpc/.npc）或 @ 开头的 ZIP 合集。":
                p=="n64"?"支持 N64（.z64/.v64/.n64）或 @ 开头的 ZIP 合集。":
                "将中文游戏和同名 PNG/JPG 封面（及可选 .cht 金手指）放一起。";
        };
        systems.SelectedIndexChanged+=delegate { update(); };
        update();
        var source=AddFolderRow(tabGames,"游戏来源  ·  支持直接拖拽文件夹到此",68,"选择存放原始游戏的文件夹",false);
        var target=AddFolderRow(tabGames,"目标目录  ·  LiangJH360 根目录或空文件夹",142,"选择包含 Roms 的上级目录",false);
        var withCheats=new CheckBox{Text="同时导入同名金手指 (.cht)",Left=20,Top=214,AutoSize=true,Checked=true};
        var start=new Button{Text="开始整理",Left=20,Top=248,Width=146,Height=42,FlatStyle=FlatStyle.Flat,BackColor=Color.FromArgb(22,90,168),ForeColor=Color.White};
        var status=new Label{Text="原文件保留，已有标题和封面优先。",Left=184,Top=258,Width=430,Height=34};
        var output=new TextBox{Left=20,Top=302,Width=592,Height=220,Multiline=true,ScrollBars=ScrollBars.Vertical,ReadOnly=true,BackColor=Color.WhiteSmoke};
        tabGames.Controls.AddRange(new Control[]{systems,hint,withCheats,start,status,output});

        var worker=new BackgroundWorker{WorkerReportsProgress=true};
        worker.ProgressChanged+=delegate(object s,ProgressChangedEventArgs e){output.AppendText(e.UserState+"\r\n");};
        worker.DoWork+=delegate(object s,DoWorkEventArgs e){e.Result=((Organizer)e.Argument).Run();};
        worker.RunWorkerCompleted+=delegate(object s,RunWorkerCompletedEventArgs e){
            tabs.Enabled=true;
            status.Text=e.Error!=null?"未完成，请检查下方提示。":(int)e.Result==0?"整理完成，可以打开目标目录查看。":"部分项目需检查，请查看下方记录。";
            if(e.Error!=null) output.AppendText(e.Error.Message);
        };
        start.Click+=delegate {
            try {
                if(!Directory.Exists(source.Text) || String.IsNullOrWhiteSpace(target.Text))
                    throw new IOException("请选择来源和目标目录。");
                if(String.Equals(Path.GetFileName(target.Text.TrimEnd('\\')),"Roms",StringComparison.OrdinalIgnoreCase))
                    throw new IOException("请选择 Roms 的上一级目录。");
                var importer=new Organizer(Organizer.Platforms[systems.SelectedIndex],source.Text,target.Text,withCheats.Checked,m=>worker.ReportProgress(0,m));
                output.Clear();
                tabs.Enabled=false;
                status.Text="正在整理，请等待文件写入完成…";
                worker.RunWorkerAsync(importer);
            } catch(Exception ex) { MessageBox.Show(this,ex.Message); }
        };

        // --- Tab 2: 导入金手指 ---
        var cheatPlat=new ComboBox{Left=20,Top=20,Width=206,DropDownStyle=ComboBoxStyle.DropDownList};
        cheatPlat.Items.Add("全部平台（自动匹配）");
        cheatPlat.Items.AddRange(Organizer.PlatformLabels);
        cheatPlat.SelectedIndex=0;
        var cheatHint=new Label{
            Left=236,Top=18,Width=384,Height=44,ForeColor=Color.DarkSlateGray,
            Text="支持 RetroArch .cht（单个或整个文件夹）及 MAME cheat.dat。\r\n自动按英文短名 / games.txt 中文名 / 索引匹配并转为 UTF-8。"
        };
        var cheatSrc=AddFolderRow(tabCheats,"金手指来源  ·  支持直接拖拽 .cht / .dat 文件或文件夹到此",68,"选择金手指文件或包含金手指的文件夹",true);
        var cheatTarget=AddFolderRow(tabCheats,"目标目录  ·  选择 LiangJH360 安装根目录（需已有 Roms）",142,"选择包含 Roms 的上级目录",false);
        var translateZh=new CheckBox{Text="自动将英文金手指描述翻译为中文",Left=20,Top=206,AutoSize=true,Checked=true};
        var cheatStart=new Button{Text="自动匹配并导入",Left=20,Top=238,Width=166,Height=42,FlatStyle=FlatStyle.Flat,BackColor=Color.FromArgb(16,124,16),ForeColor=Color.White};
        var cheatStatus=new Label{Text="自动识别 UTF-8 / GBK 编码，覆盖前自动备份 .cht.bak。",Left=202,Top=248,Width=412,Height=34};
        var cheatOutput=new TextBox{Left=20,Top=292,Width=592,Height=230,Multiline=true,ScrollBars=ScrollBars.Vertical,ReadOnly=true,BackColor=Color.WhiteSmoke};
        tabCheats.Controls.AddRange(new Control[]{cheatPlat,cheatHint,cheatSrc,cheatTarget,translateZh,cheatStart,cheatStatus,cheatOutput});

        // Keep target directories synced when switching tabs.
        tabs.SelectedIndexChanged+=delegate {
            if(tabs.SelectedIndex==1 && String.IsNullOrWhiteSpace(cheatTarget.Text) && !String.IsNullOrWhiteSpace(target.Text))
                cheatTarget.Text=target.Text;
            if(tabs.SelectedIndex==0 && String.IsNullOrWhiteSpace(target.Text) && !String.IsNullOrWhiteSpace(cheatTarget.Text))
                target.Text=cheatTarget.Text;
        };

        var cheatWorker=new BackgroundWorker{WorkerReportsProgress=true};
        cheatWorker.ProgressChanged+=delegate(object s,ProgressChangedEventArgs e){cheatOutput.AppendText(e.UserState+"\r\n");};
        cheatWorker.DoWork+=delegate(object s,DoWorkEventArgs e){e.Result=((CheatImporter)e.Argument).Run();};
        cheatWorker.RunWorkerCompleted+=delegate(object s,RunWorkerCompletedEventArgs e){
            tabs.Enabled=true;
            cheatStatus.Text=e.Error!=null?"未完成，请检查下方提示。":"金手指导入完成，请查看下方匹配记录。";
            if(e.Error!=null) cheatOutput.AppendText(e.Error.Message);
        };
        cheatStart.Click+=delegate {
            try {
                if(String.IsNullOrWhiteSpace(cheatSrc.Text) || String.IsNullOrWhiteSpace(cheatTarget.Text))
                    throw new IOException("请选择金手指来源和 LiangJH360 目标目录。");
                if(String.Equals(Path.GetFileName(cheatTarget.Text.TrimEnd('\\')),"Roms",StringComparison.OrdinalIgnoreCase))
                    throw new IOException("请选择 Roms 的上一级目录。");
                string plat=cheatPlat.SelectedIndex==0?"all":Organizer.Platforms[cheatPlat.SelectedIndex-1];
                var importer=new CheatImporter(plat,cheatSrc.Text,cheatTarget.Text,translateZh.Checked,m=>cheatWorker.ReportProgress(0,m));
                cheatOutput.Clear();
                tabs.Enabled=false;
                cheatStatus.Text="正在匹配并转换金手指，请稍候…";
                cheatWorker.RunWorkerAsync(importer);
            } catch(Exception ex) { MessageBox.Show(this,ex.Message); }
        };

        FormClosing+=delegate(object s,FormClosingEventArgs e){e.Cancel=worker.IsBusy || cheatWorker.IsBusy;};
    }
}
