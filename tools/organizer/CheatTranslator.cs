using System;
using System.Collections.Generic;
using System.IO;
using System.Reflection;
using System.Text;
using System.Text.RegularExpressions;

static class CheatTranslator
{
    static readonly StringComparer CI = StringComparer.OrdinalIgnoreCase;
    static readonly Regex RxChinese = new Regex(@"[\u4e00-\u9fff]", RegexOptions.Compiled);
    static readonly Regex RxAltSuffix = new Regex(@"\s*\(\s*Alt\.?\s*(\d*)\s*\)\s*$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxMustBeOnSuffix = new Regex(@"\s*\(\s*Must Be On\s*\)\s*$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxOnlyOneMoney = new Regex(@"\s*\(\s*Only Use 1 ([^)]*?) Code At A Time\s*\)\s*$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxPlayerPrefix = new Regex(@"^(?:PL([1-4])|P([1-4])|([1-4])P|Player\s*([1-4]))\s*[-:]?\s+(.+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxPlayerSuffix = new Regex(@"^(.+?)\s*(?:[-:]\s*)?(?:PL([1-4])|P([1-4])|([1-4])P|\(\s*Player\s*([1-4])\s*\)|\(\s*PL([1-4])\s*\)|\(\s*P([1-4])\s*\))\s*$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxPlayerMidDash = new Regex(@"^(.+?)\s+(?:PL([1-4])|P([1-4]))\s*[-:]\s*(.+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);

    static readonly Regex RxSoundTest = new Regex(@"^Sound Test\s*[-:]\s*(.+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxSelectCatVal = new Regex(@"^Select\s+([A-Za-z ]+?)\s*[-:]\s*(.+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxInfMax = new Regex(@"^(?:Infinite\s*(?:&|and)\s*Max\.?|Inf[-/]Max\.?)\s+(.+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxInfinite = new Regex(@"^(?:Infinite|Unlimited|Inf\.?)\s+(.+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxMaxQtySlot = new Regex(@"^Max\.?\s+Qty\.?\s+Skill\s+Slot\s+(\d+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxSkillSlotMod = new Regex(@"^Skill\s+Slot\s+(\d+)\s+Modifier$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxTechSlot = new Regex(@"^Tech\s+Slot\s+(\d+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxItemWeaponSlot = new Regex(@"^Item\s+Or\s+Weapon\s+Slot\s+(\d+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxItemModSlot = new Regex(@"^Item\s+Modifier\s+Slot\s+(\d+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxSlotNum = new Regex(@"^Slot\s+(\d+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxCurrentStatVal = new Regex(@"^Current\s+([A-Za-z ]+?)\s+(\d+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxMaxStatVal = new Regex(@"^(?:Maximum|Max\.?)\s+([A-Za-z ]+?)\s+(\d+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxNumMaxStat = new Regex(@"^(\d+)\s+(?:Maximum|Max\.?)\s+([A-Za-z ]+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxNumCurStat = new Regex(@"^(\d+)\s+Current\s+([A-Za-z ]+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxMax = new Regex(@"^(?:Maximum|Max\.?)\s+(.+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxHigh = new Regex(@"^High\s+(.+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxStartWithNum = new Regex(@"^Start(?:ing)?\s+with\s+(\d+)\s+(.+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxStartOnWorld = new Regex(@"^Start\s+on\s+World\s+(\d+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxItemQtySlot = new Regex(@"^Item\s+Quantity\s+Slot\s+(\d+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxHaveNumMaxStat = new Regex(@"^Have\s+(\d+)\s+(?:Maximum|Max\.?)\s+([A-Za-z ]+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxStartWith = new Regex(@"^Start(?:ing)?\s+with\s+(.+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxLevelNum = new Regex(@"^Level\s+(\d+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxModifier = new Regex(@"^(.+?)\s+Modifier$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxAlwaysHave = new Regex(@"^Always\s+Have\s+(.+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxHaveAll = new Regex(@"^(?:Have|Get)\s+All\s+(.+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxUnlockAll = new Regex(@"^Unlock\s+All\s+(.+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxPerm = new Regex(@"^Perm\.\s+(.+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxNoThing = new Regex(@"^No\s+(.+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxBlink = new Regex(@"^Blink\s+([0-9.]+)x\s+Longer\s+After\s+Being\s+Hit$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxElementRes = new Regex(@"^(.+?)\s+Resistan(?:t|ce)?$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxInvOnOff = new Regex(@"^(Invincibility|Invincible)\s*['""]?(ON|OFF)['""]?$", RegexOptions.IgnoreCase | RegexOptions.Compiled);

    static bool loaded;
    static Dictionary<string, string> phrases = new Dictionary<string, string>(CI);
    static Dictionary<string, string> terms = new Dictionary<string, string>(CI);
    static Dictionary<string, string> selectCats = new Dictionary<string, string>(CI);
    static Dictionary<string, string> values = new Dictionary<string, string>(CI);

    static void EnsureLoaded()
    {
        if (loaded) return;
        loaded = true;
        string text = LoadDictText();
        if (String.IsNullOrEmpty(text)) return;

        Dictionary<string, string> cur = phrases;
        foreach (string rawLine in Regex.Split(text, @"\r\n|\n|\r"))
        {
            string line = rawLine.Trim();
            if (line.Length == 0 || line.StartsWith("#") || line.StartsWith(";")) continue;
            if (line.StartsWith("[") && line.EndsWith("]"))
            {
                string sec = line.Substring(1, line.Length - 2).Trim().ToLowerInvariant();
                if (sec == "phrases") cur = phrases;
                else if (sec == "terms") cur = terms;
                else if (sec == "select_cats") cur = selectCats;
                else if (sec == "values") cur = values;
                continue;
            }
            int eq = line.LastIndexOf('=');
            if (eq <= 0 || eq >= line.Length - 1) continue;
            string k = line.Substring(0, eq).Trim();
            string v = line.Substring(eq + 1).Trim();
            if (k.Length > 0 && v.Length > 0)
                cur[k] = v;
        }
    }

    static string LoadDictText()
    {
        try
        {
            string exeDir = Path.GetDirectoryName(Assembly.GetExecutingAssembly().Location);
            if (!String.IsNullOrEmpty(exeDir))
            {
                string external = Path.Combine(exeDir, "cheat_zh_dict.txt");
                if (File.Exists(external))
                    return Organizer.ReadTextAuto(external);
            }
        }
        catch {}

        try
        {
            Assembly asm = Assembly.GetExecutingAssembly();
            using (Stream s = asm.GetManifestResourceStream("cheat_zh_dict.txt"))
            {
                if (s != null)
                {
                    using (StreamReader sr = new StreamReader(s, Encoding.UTF8))
                        return sr.ReadToEnd();
                }
            }
        }
        catch {}
        return "";
    }

    public static string DecodeHtmlEntities(string s)
    {
        if (String.IsNullOrEmpty(s) || s.IndexOf('&') < 0) return s;
        return s.Replace("&amp;", "&")
                .Replace("&lt;", "<")
                .Replace("&gt;", ">")
                .Replace("&quot;", "\"")
                .Replace("&#39;", "'")
                .Replace("&#34;", "\"")
                .Replace("&apos;", "'")
                .Replace("&nbsp;", " ");
    }

    static string LookupTerm(string raw)
    {
        string key = raw.Trim();
        string mapped;
        if (terms.TryGetValue(key, out mapped)) return mapped;
        if (key.EndsWith("s", StringComparison.OrdinalIgnoreCase) && key.Length > 2)
        {
            if (terms.TryGetValue(key.Substring(0, key.Length - 1), out mapped)) return mapped;
        }
        return null;
    }

    static string LookupValue(string raw)
    {
        string key = raw.Trim();
        string mapped;
        if (values.TryGetValue(key, out mapped)) return mapped;
        if (terms.TryGetValue(key, out mapped)) return mapped;
        if (Regex.IsMatch(key, @"^[\d.\-/\s#]+$")) return key;
        return null;
    }

    static string FormatPlayerPrefix(string playerNum)
    {
        if (String.IsNullOrEmpty(playerNum)) return "";
        return "玩家" + playerNum + " ";
    }

    static string TranslateCore(string input)
    {
        string s = input.Trim();
        if (s.Length == 0) return s;

        string exact;
        if (phrases.TryGetValue(s, out exact)) return exact;

        Match m;
        m = RxSoundTest.Match(s);
        if (m.Success)
        {
            string val = m.Groups[1].Value.Trim();
            string vZh = LookupValue(val);
            return "音效测试 - " + (vZh ?? val);
        }

        m = RxSelectCatVal.Match(s);
        if (m.Success)
        {
            string catKey = m.Groups[1].Value.Trim();
            string val = m.Groups[2].Value.Trim();
            string catZh;
            if (selectCats.TryGetValue(catKey, out catZh))
            {
                string valZh = LookupValue(val);
                return "选择" + catZh + " - " + (valZh ?? val);
            }
        }

        m = RxInvOnOff.Match(s);
        if (m.Success)
            return m.Groups[2].Value.Equals("ON", StringComparison.OrdinalIgnoreCase) ? "无敌 (开)" : "无敌 (关)";

        m = RxInfMax.Match(s);
        if (m.Success)
        {
            string t = LookupTerm(m.Groups[1].Value);
            if (t != null) return "无限且最大" + t;
        }

        m = RxInfinite.Match(s);
        if (m.Success)
        {
            string rest = m.Groups[1].Value.Trim();
            string t = LookupTerm(rest);
            if (t != null) return "无限" + t;
            // e.g. "Infinite Lives (Player 1)" already stripped, try phrase fallback
            if (phrases.TryGetValue(rest, out exact)) return "无限" + exact;
        }

        m = RxMaxQtySlot.Match(s);
        if (m.Success) return "技能栏 " + m.Groups[1].Value + " 数量最大";

        m = RxSkillSlotMod.Match(s);
        if (m.Success) return "技能栏 " + m.Groups[1].Value + " 修改";

        m = RxTechSlot.Match(s);
        if (m.Success) return "特技栏 " + m.Groups[1].Value;

        m = RxItemWeaponSlot.Match(s);
        if (m.Success) return "道具/武器栏 " + m.Groups[1].Value;

        m = RxItemModSlot.Match(s);
        if (m.Success) return "道具栏 " + m.Groups[1].Value + " 修改";

        m = RxSlotNum.Match(s);
        if (m.Success) return "槽位 " + m.Groups[1].Value;

        m = RxCurrentStatVal.Match(s);
        if (m.Success)
        {
            string t = LookupTerm(m.Groups[1].Value);
            if (t != null) return "当前" + t + " " + m.Groups[2].Value;
        }

        m = RxMaxStatVal.Match(s);
        if (m.Success)
        {
            string t = LookupTerm(m.Groups[1].Value);
            if (t != null) return "最大" + t + " " + m.Groups[2].Value;
        }

        m = RxNumMaxStat.Match(s);
        if (m.Success)
        {
            string t = LookupTerm(m.Groups[2].Value);
            if (t != null) return "最大" + t + " " + m.Groups[1].Value;
        }

        m = RxNumCurStat.Match(s);
        if (m.Success)
        {
            string t = LookupTerm(m.Groups[2].Value);
            if (t != null) return "当前" + t + " " + m.Groups[1].Value;
        }

        m = RxMax.Match(s);
        if (m.Success)
        {
            string t = LookupTerm(m.Groups[1].Value);
            if (t != null) return "最大" + t;
        }

        m = RxHigh.Match(s);
        if (m.Success)
        {
            string t = LookupTerm(m.Groups[1].Value);
            if (t != null) return "高" + t;
        }

        m = RxStartWithNum.Match(s);
        if (m.Success)
        {
            string t = LookupTerm(m.Groups[2].Value);
            if (t != null) return "开局拥有 " + m.Groups[1].Value + " " + t;
        }

        m = RxStartOnWorld.Match(s);
        if (m.Success) return "从第 " + m.Groups[1].Value + " 大关开始";

        m = RxItemQtySlot.Match(s);
        if (m.Success) return "道具栏 " + m.Groups[1].Value + " 数量";

        m = RxHaveNumMaxStat.Match(s);
        if (m.Success)
        {
            string t = LookupTerm(m.Groups[2].Value);
            if (t != null) return "最大" + t + "设为 " + m.Groups[1].Value;
        }

        m = RxStartWith.Match(s);
        if (m.Success)
        {
            string rest = m.Groups[1].Value.Trim();
            string p;
            if (phrases.TryGetValue(rest, out p) || terms.TryGetValue(rest, out p))
                return "开局" + p;
        }

        m = RxLevelNum.Match(s);
        if (m.Success) return "等级 " + m.Groups[1].Value;

        m = RxModifier.Match(s);
        if (m.Success)
        {
            string t = LookupTerm(m.Groups[1].Value);
            if (t != null) return t + "修改";
        }

        m = RxAlwaysHave.Match(s);
        if (m.Success)
        {
            string rest = m.Groups[1].Value.Trim();
            string t = LookupTerm(rest);
            if (t != null) return "始终拥有" + t;
            if (phrases.TryGetValue(rest, out exact)) return "始终拥有" + exact;
        }

        m = RxHaveAll.Match(s);
        if (m.Success)
        {
            string t = LookupTerm(m.Groups[1].Value);
            if (t != null) return "拥有全部" + t;
        }

        m = RxUnlockAll.Match(s);
        if (m.Success)
        {
            string t = LookupTerm(m.Groups[1].Value);
            if (t != null) return "解锁全部" + t;
        }

        m = RxPerm.Match(s);
        if (m.Success)
        {
            string inner = TranslateCore(m.Groups[1].Value);
            if (inner != null) return "永久" + inner;
        }

        m = RxNoThing.Match(s);
        if (m.Success)
        {
            string t = LookupTerm(m.Groups[1].Value);
            if (t != null) return "无" + t;
        }

        m = RxBlink.Match(s);
        if (m.Success) return "受击后闪烁无敌延长 " + m.Groups[1].Value + " 倍";

        m = RxElementRes.Match(s);
        if (m.Success)
        {
            string t = LookupTerm(m.Groups[1].Value);
            if (t != null) return t + "抗性";
        }

        return null;
    }

    public static string Translate(string rawDesc)
    {
        if (String.IsNullOrEmpty(rawDesc)) return rawDesc;
        EnsureLoaded();

        string s = DecodeHtmlEntities(rawDesc).Trim();
        if (s.Length == 0 || RxChinese.IsMatch(s))
            return s;

        string exactFull;
        if (phrases.TryGetValue(s, out exactFull))
            return exactFull;

        string suffixTag = "";
        Match ma = RxAltSuffix.Match(s);
        if (ma.Success)
        {
            string altNum = ma.Groups[1].Value;
            suffixTag = String.IsNullOrEmpty(altNum) ? " (备选)" : (" (备选" + altNum + ")");
            s = s.Substring(0, ma.Index).Trim();
        }
        Match ms = RxMustBeOnSuffix.Match(s);
        if (ms.Success)
        {
            suffixTag = " (必开)" + suffixTag;
            s = s.Substring(0, ms.Index).Trim();
        }
        Match mo = RxOnlyOneMoney.Match(s);
        if (mo.Success)
        {
            suffixTag = " (同类仅开一条)" + suffixTag;
            s = s.Substring(0, mo.Index).Trim();
        }

        string playerNum = null;
        string body = s;

        Match mm = RxPlayerMidDash.Match(body);
        if (mm.Success)
        {
            playerNum = mm.Groups[2].Success ? mm.Groups[2].Value : mm.Groups[3].Value;
            body = mm.Groups[1].Value.Trim() + " - " + mm.Groups[4].Value.Trim();
        }
        else
        {
            Match mp = RxPlayerPrefix.Match(body);
            if (mp.Success)
            {
                for (int g = 1; g <= 4; g++)
                    if (mp.Groups[g].Success) { playerNum = mp.Groups[g].Value; break; }
                body = mp.Groups[5].Value.Trim();
            }
            else
            {
                Match msuf = RxPlayerSuffix.Match(body);
                if (msuf.Success)
                {
                    for (int g = 2; g <= 7; g++)
                        if (msuf.Groups[g].Success) { playerNum = msuf.Groups[g].Value; break; }
                    body = msuf.Groups[1].Value.Trim();
                }
            }
        }

        string translated = TranslateCore(body);
        if (translated != null)
            return FormatPlayerPrefix(playerNum) + translated + suffixTag;

        if (!String.IsNullOrEmpty(suffixTag))
            return FormatPlayerPrefix(playerNum) + body + suffixTag;

        return DecodeHtmlEntities(rawDesc).Trim();
    }

    public static int TranslateChtFile(string path, bool backup, out int totalEntries, out int changedEntries)
    {
        totalEntries = 0;
        changedEntries = 0;
        string text = Organizer.ReadTextAuto(path);
        var lines = Regex.Split(text, @"\r\n|\n|\r");
        var outLines = new List<string>(lines.Length);
        var rxDesc = new Regex(@"^(\s*cheat\d+_desc\s*=\s*)""(.*)""(\s*)$", RegexOptions.IgnoreCase);

        bool modified = false;
        for (int i = 0; i < lines.Length; i++)
        {
            string line = lines[i];
            if (i == lines.Length - 1 && line.Length == 0)
                continue;
            Match m = rxDesc.Match(line);
            if (m.Success)
            {
                totalEntries++;
                string orig = m.Groups[2].Value;
                string zh = Translate(orig).Replace("\"", "'");
                if (zh != orig)
                {
                    changedEntries++;
                    modified = true;
                    line = m.Groups[1].Value + "\"" + zh + "\"" + m.Groups[3].Value;
                }
            }
            outLines.Add(line);
        }

        if (modified)
        {
            string content = String.Join("\r\n", outLines.ToArray()) + "\r\n";
            if (backup)
            {
                Organizer.Publish(path, Organizer.Utf.GetBytes(content), null);
            }
            else
            {
                string tmp = Path.Combine(Path.GetDirectoryName(path), Guid.NewGuid().ToString("N") + ".tmp");
                try
                {
                    File.WriteAllBytes(tmp, Organizer.Utf.GetBytes(content));
                    if (File.Exists(path))
                    {
                        try
                        {
                            File.Replace(tmp, path, null);
                        }
                        catch (IOException)
                        {
                            System.Threading.Thread.Sleep(50);
                            File.Copy(tmp, path, true);
                        }
                    }
                    else
                    {
                        File.Move(tmp, path);
                    }
                }
                finally { if (File.Exists(tmp)) File.Delete(tmp); }
            }
            return 1;
        }
        return 0;
    }

    public static int TranslatePath(string path, bool backup, Action<string> log)
    {
        if (!File.Exists(path) && !Directory.Exists(path))
            throw new IOException("找不到金手指路径: " + path);

        string[] files = File.Exists(path)
            ? new[] { Path.GetFullPath(path) }
            : Directory.GetFiles(path, "*.cht", SearchOption.AllDirectories);
        Array.Sort(files, CI);

        int changedFiles = 0, totalEntries = 0, changedEntries = 0;
        foreach (string f in files)
        {
            int te, ce;
            changedFiles += TranslateChtFile(f, backup, out te, out ce);
            totalEntries += te;
            changedEntries += ce;
        }
        if (log != null)
            log(String.Format("翻译完成：扫描 {0} 个文件，更新 {1} 个文件，条目 {2} / {3} 已中文化/规范化",
                files.Length, changedFiles, changedEntries, totalEntries));
        return changedFiles;
    }
}
