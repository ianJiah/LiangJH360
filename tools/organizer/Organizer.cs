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
    public static readonly string[] Platforms = {"nes","md","gb","gbc","gba","snes","arcade","psx","fba","mame","ngp","n64"};
    static readonly string[] Formats = {"nes zip","md bin gen smd zip","gb zip","gbc zip","gba zip","sfc smc fig swc zip","zip","m3u cue chd pbp","zip","zip","ngp ngc ngpc npc","z64 v64 n64"};
    static readonly UTF8Encoding Utf = new UTF8Encoding(false,true);
    static readonly StringComparer CI = StringComparer.OrdinalIgnoreCase;
    readonly Dictionary<string,string> names = new Dictionary<string,string>(CI);
    readonly HashSet<string> referenced = new HashSet<string>(CI);
    readonly Dictionary<string,string> documents = new Dictionary<string,string>(CI);
    readonly Dictionary<string,string> errors = new Dictionary<string,string>(CI);
    readonly List<string> additions = new List<string>();
    readonly HashSet<string> keys = new HashSet<string>(CI);
    readonly Action<string> log;
    // Only hash old files whose sizes occur in this import.
    readonly Dictionary<long,List<string>> pending=new Dictionary<long,List<string>>();
    readonly Dictionary<string,string> known=new Dictionary<string,string>();
    readonly HashSet<string> occupied=new HashSet<string>(CI);

    string PlanCartridge(string file)
    {
        long size=new FileInfo(file).Length;
        List<string> candidates;
        if(pending.TryGetValue(size,out candidates))
        {
            foreach(string existing in candidates)
            {
                string id=DigestFile(existing);
                if(!known.ContainsKey(id)) known.Add(id,Path.GetFileName(existing));
            }
            pending.Remove(size);
        }
        string digest=DigestFile(file);
        string match;
        if(known.TryGetValue(digest,out match)) return match;
        string basis=platform+"_"+digest.Substring(0,16);
        string key=basis;
        int suffix=1;
        while(!occupied.Add(key)) key=basis+"_"+(++suffix);
        return known[digest]=key+"."+Ext(file);
    }
    public static bool IsArcade(string system)
    {
        return system=="arcade" || system=="fba" || system=="mame";
    }

    readonly string src, roms, covers, platform;
    readonly string[] formats;
    static string Stem(string p) { return Path.GetFileNameWithoutExtension(p); }
    static string Ext(string p) { return Path.GetExtension(p).TrimStart('.').ToLowerInvariant(); }
    static string Read(string file)
    {
        byte[] data = File.ReadAllBytes(file);
        try { return Utf.GetString(data).TrimStart('\uFEFF'); }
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
    {
        platform=system;
        formats=Formats[Array.IndexOf(Platforms,system)].Split(' ');
        src=Path.GetFullPath(source).TrimEnd('\\')+"\\";
        roms=Path.GetFullPath(Path.Combine(target,"Roms",system));
        covers=Path.GetFullPath(Path.Combine(target,"assets","covers",system));
        if(CI.Equals(src,roms+"\\") || CI.Equals(src,covers+"\\"))
            throw new IOException("请将原始文件放在独立的来源目录。");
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
        if(!(playlist ? new[]{"cue","chd","pbp"} : new[]{"bin","img","wav","iso"}).Contains(ext))
            throw new IOException("不支持的引用 "+item);
        referenced.Add(path);
        deps[parent].Add(path);
        return Plan(path);
    }

    // Plan a complete disc set before copying anything. M3U -> CUE -> tracks.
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
            foreach(string raw in Regex.Split(Read(file),@"\r\n|\n|\r"))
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
        else if(platform!="psx") return names[file]=PlanCartridge(file);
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

    static void Publish(string dest,byte[] bytes,string source)
    {
        string temp=Path.Combine(Path.GetDirectoryName(dest),Guid.NewGuid().ToString("N")+".tmp");
        try
        {
            if(source==null) File.WriteAllBytes(temp,bytes);
            else File.Copy(source,temp);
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
            if(doc ? Read(dest)!=documents[file] : DigestFile(file)!=DigestFile(dest))
                throw new IOException("目标有不同内容，已保留 "+names[file]);
            return false;
        }
        if(doc) Publish(dest,Utf.GetBytes(documents[file]),null);
        else Publish(dest,null,file);
        return true;
    }

    public int Run()
    {
        string[] inputs=Directory.GetFiles(src).Where(f=>formats.Contains(Ext(f)))
            .OrderBy(f=>Ext(f)=="m3u"?0:Ext(f)=="cue"?1:2).ThenBy(f=>f,CI).ToArray();
        if(inputs.Length==0) throw new IOException("来源目录中没有该平台的游戏，请检查平台和目录。");
        Directory.CreateDirectory(roms);
        Directory.CreateDirectory(covers);
        string index=Path.Combine(roms,"games.txt");
        string old=File.Exists(index)?Read(index):"";
        foreach(string line in old.Split('\n'))
        {
            var parts=line.Split(new[]{'=','＝'},2);
            if(parts.Length!=2 || line.TrimStart().StartsWith("#") || parts[1].Trim()=="") continue;
            string k=parts[0].Trim();
            keys.Add(formats.Contains(Ext(k))?Stem(k):k);
        }
        occupied.UnionWith(keys);
        if(!IsArcade(platform) && platform!="psx")
        {
            foreach(string path in Directory.GetFiles(roms).OrderBy(p=>p,CI))
            {
                if(!formats.Contains(Ext(path))) continue;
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
                if(Read(index)!=old) throw new IOException("整理期间 games.txt 已被修改，请重新整理。");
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
        if(args.Length==4 && args[0]=="--import")
        {
            Console.SetOut(new StreamWriter(Console.OpenStandardOutput(),Utf){AutoFlush=true});
            Console.SetError(new StreamWriter(Console.OpenStandardError(),Utf){AutoFlush=true});
            try { return new Organizer(args[1],args[2],args[3],Console.WriteLine).Run()==0?0:1; }
            catch(Exception e) { Console.Error.WriteLine(e.Message); return 2; }
        }
        Application.EnableVisualStyles();
        Application.Run(new Window());
        return 0;
    }
}

class Window : Form
{
    TextBox Folder(string label,int y,string hint)
    {
        Controls.Add(new Label{Text=label,Left=26,Top=y,AutoSize=true});
        var box=new TextBox{Left=26,Top=y+28,Width=488};
        var browse=new Button{Left=524,Top=y+26,Width=106,Height=30,Text="选择目录"};
        browse.Click+=delegate {
            using(var dialog=new FolderBrowserDialog{Description=hint,SelectedPath=box.Text})
                if(dialog.ShowDialog(this)==DialogResult.OK) box.Text=dialog.SelectedPath;
        };
        Controls.AddRange(new Control[]{box,browse});
        return box;
    }
    public Window()
    {
        Text="LiangJH360  ·  游戏整理工具";
        Font=new Font("Microsoft YaHei UI",10);
        AutoScaleMode=AutoScaleMode.Dpi;
        ClientSize=new Size(658,554);
        FormBorderStyle=FormBorderStyle.FixedSingle;
        MaximizeBox=false;
        BackColor=Color.White;
        StartPosition=FormStartPosition.CenterScreen;
        var systems=new ComboBox{Left=26,Top=32,Width=188,DropDownStyle=ComboBoxStyle.DropDownList};
        systems.Items.AddRange(new[]{"FC  /  NES","世嘉 MD","Game Boy","Game Boy Color","Game Boy Advance","SFC  /  SNES","街机  /  FBNeo","PlayStation","街机  /  FBA","街机  /  MAME 2003-Plus","Neo Geo Pocket / Color","Nintendo 64"});
        systems.SelectedIndex=0;
        Controls.Add(systems);
        var hint=new Label{Left=228,Top=35,Width=414,Height=42,ForeColor=Color.DarkSlateGray};
        Action update=delegate {
            string p=Organizer.Platforms[systems.SelectedIndex];
            hint.Text=Organizer.IsArcade(p)?"请选择对应核心的 ROM 集，保留原始 ZIP 文件名。":
                p=="psx"?"支持 CHD、PBP、CUE 和 M3U。请带齐关联文件。":
                p=="ngp"?"支持 NGP / NGPC（.ngp/.ngc/.ngpc/.npc），请先解压后放入来源文件夹。":
                p=="n64"?"支持 N64（.z64/.v64/.n64），请先解压后放入来源文件夹。":
                "将中文游戏和同名 PNG 或 JPG 封面放在一起。";
        };
        systems.SelectedIndexChanged+=delegate { update(); };
        update();
        Controls.Add(hint);
        var source=Folder("游戏来源  ·  只读取这一层的游戏",84,"选择存放原始游戏的文件夹");
        var target=Folder("目标目录  ·  选择 LiangJH360 根目录或空文件夹",164,"选择包含 Roms 的上级目录");
        var start=new Button{Text="开始整理",Left=26,Top=248,Width=146,Height=44,FlatStyle=FlatStyle.Flat,BackColor=Color.FromArgb(22,90,168),ForeColor=Color.White};
        var status=new Label{Text="原文件保留，已有标题和封面优先。",Left=190,Top=260,Width=450,Height=38};
        var output=new TextBox{Left=26,Top=310,Width=604,Height=220,Multiline=true,ScrollBars=ScrollBars.Vertical,ReadOnly=true,BackColor=Color.WhiteSmoke};
        Controls.AddRange(new Control[]{start,status,output});
        var worker=new BackgroundWorker{WorkerReportsProgress=true};
        worker.ProgressChanged+=delegate(object s,ProgressChangedEventArgs e){output.AppendText(e.UserState+"\r\n");};
        worker.DoWork+=delegate(object s,DoWorkEventArgs e){e.Result=((Organizer)e.Argument).Run();};
        worker.RunWorkerCompleted+=delegate(object s,RunWorkerCompletedEventArgs e){
            foreach(Control c in Controls) c.Enabled=true;
            status.Text=e.Error!=null?"未完成，请检查下方提示。":(int)e.Result==0?"整理完成，可以打开目标目录查看。":"部分项目需检查，请查看下方记录。";
            if(e.Error!=null) output.AppendText(e.Error.Message);
        };
        FormClosing+=delegate(object s,FormClosingEventArgs e){e.Cancel=worker.IsBusy;};
        start.Click+=delegate {
            try {
                if(!Directory.Exists(source.Text) || String.IsNullOrWhiteSpace(target.Text))
                    throw new IOException("请选择来源和目标目录。");
                if(String.Equals(Path.GetFileName(target.Text.TrimEnd('\\')),"Roms",StringComparison.OrdinalIgnoreCase))
                    throw new IOException("请选择 Roms 的上一级目录。");
                var importer=new Organizer(Organizer.Platforms[systems.SelectedIndex],source.Text,target.Text,m=>worker.ReportProgress(0,m));
                output.Clear();
                foreach(Control c in Controls) c.Enabled=c==output || c==status;
                status.Text="正在整理，请等待文件写入完成…";
                worker.RunWorkerAsync(importer);
            } catch(Exception ex) { MessageBox.Show(this,ex.Message); }
        };
    }
}
