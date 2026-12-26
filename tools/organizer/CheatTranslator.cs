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
    static readonly Regex RxPlayerMidDash = new Regex(@"^(.+?)\s+(?:PL([1-4])|P([1-4])|([1-4])P)\s*[-:]\s*(.+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);

    static readonly Regex RxSoundTest = new Regex(@"^Sound\s+Test(?:\s*\([^)]*\))?\s*[-:]\s*(.+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxInventoryModSlot = new Regex(@"^Inventory\s+Modifier\s+(?:Slot\s+|#)(\d+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxItemModNum = new Regex(@"^Item\s+Mod(?:ifier)?\s+(?:Slot\s+|#)?(\d+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxEnemyModNum = new Regex(@"^Enemy\s+Mod(?:ifier)?\s+#?(\d+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxEnemyHealthMod = new Regex(@"^Enemy\s+Health\s+Mod(?:ifier)?\s+#?(\d+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxOneHitKill = new Regex(@"^(?:1|One)\s+Hit\s+(?:Kills?|to\s+kill)\s+(Boss(?:es)?|Enem(?:y|ies))(?:\s+Now!)?$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxRapidFireSub = new Regex(@"^Rapid\s+Fire\s*[-:]\s*(.+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxAlwaysMax = new Regex(@"^Always\s+(?:Max\.?|Maximum)\s+(.+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxTimerStartsAt = new Regex(@"^Timer\s+Starts\s+At\s+(\d+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxScoreAlways = new Regex(@"^Score\s+Always\s+(?:=\s*|set\s+to\s+)?(\d+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxExtraLifeEvery = new Regex(@"^Extra\s+Life\s+Every\s+(\d+)\s+(Coins?|Rings?|Points?|Stars?)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxDontLose = new Regex(@"^Don't\s+Lose\s+([A-Za-z ]+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxInfNote = new Regex(@"^(?:Infinite|Unlimited|Inf\.?)\s+([A-Za-z ]+?)\s*(?:'(ON|OFF|ALL)'|\(\s*(Single|Dual|2-Player\s+Game|VS\s+Game\s+Only|Turn\s+ON\s+in\s+Game\s+ONLY!)\s*\)|\[\s*(SOLO)\s*\])$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxStartAt = new Regex(@"^Start(?:ing)?\s+at\s+(Level|Stage|Area|Round|Floor|World|Mission|Scene)\s+(\d+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxSelectCatVal = new Regex(@"^Select\s+(.+?)\s*[-:]\s*(.+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxSelectOrdinalItem = new Regex(@"^(\d+)(?:st|nd|rd|th)\s+(Item|Character|Char|Weapon|Gem|Card)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxSelectCardNum = new Regex(@"^(Card|Power\s+Orb\s+Slot|Extra\s+Weapon)\s+(\d+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxSelectPermPrefix = new Regex(@"^(Perm|Temp)\.?\s+(.+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxSelectTagSuffix = new Regex(@"^(.+?)\s*\(\s*(Buggy!?|Display|For\s+Practice|Choose\s+Beginning\s+Ingame|Beginner|Incomplete|Leader|Partner|Tens|Units|Ones)\s*\)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxSelectNowSuffix = new Regex(@"^(.+?)\s+Now!$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxInfMax = new Regex(@"^(?:Infinite\s*(?:&|and)\s*Max\.?|Inf[-/]Max\.?|Max[-/]Inf(?:inite)?)\s+(.+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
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
    static readonly Regex RxMaxOrdinal = new Regex(@"^(?:Maximum|Max\.?)\s+([A-Za-z ]+?)\s+(\d+)(?:st|nd|rd|th)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxMaxParenOrdinal = new Regex(@"^(?:Maximum|Max\.?)\s+([A-Za-z ]+?)\s*\(\s*(\d+)(?:st|nd|rd|th)\s+Character\s*\)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxMaxBothWeapon = new Regex(@"^(?:Maximum|Max\.?)\s+Weapon\s+Power\s*[-:]\s*(.+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxNumLivesContinues = new Regex(@"^(\d+)\s+(Lives|Life|Continues?)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxOnPickup = new Regex(@"^(\d+)\s+(Bombs?|Throwing\s+Stars?|Hearts?|Coins?|Arrows?)\s+on\s+pick-?up$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxStartWithInfMax = new Regex(@"^Start(?:ing)?\s+with\s+(Infinite|Unlimited|Inf\.?|Max(?:imum)?)\s+(.+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxNeverLose = new Regex(@"^Never\s+Lose\s+(.+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxStartWithNumBoth = new Regex(@"^Start(?:ing)?\s+with\s+(\d+)\s+(.+?)\s*[-]\s*Both\s+Players$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxInfBothPlayers = new Regex(@"^(?:Infinite|Unlimited|Inf\.?)\s+([A-Za-z ]+?)\s*(?:[-]\s*|for\s+)?Both\s+Players$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxHigh = new Regex(@"^High\s+(.+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxStartWithNum = new Regex(@"^Start(?:ing)?\s+with\s+(\d+)\s+(.+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxStartOn = new Regex(@"^Start(?:ing)?\s+on\s+(Level|Stage|Area|Round|Floor|World|Mission|Scene)\s+(\d+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxStartOnWorld = new Regex(@"^Start\s+on\s+World\s+(\d+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxItemQtySlot = new Regex(@"^Item\s+Quantity\s+Slot\s+(\d+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxHaveNumMaxStat = new Regex(@"^Have\s+(\d+)\s+(?:Maximum|Max\.?)\s+([A-Za-z ]+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxHaveNumStat = new Regex(@"^Have\s+(\d+)\s+([A-Za-z ]+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxHaveMaxStat = new Regex(@"^Have\s+(?:Maximum|Max\.?)\s+([A-Za-z ]+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxStartWith = new Regex(@"^Start(?:ing)?\s+with\s+(.+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxLevelNum = new Regex(@"^Level\s+(\d+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxMagicTechNum = new Regex(@"^(Magic|Tech|Skill|Weapon|Extra\s+Weapon|Card)\s+(\d+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxStatOffset = new Regex(@"^([A-Za-z/ ]+?)\s+Offset$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxStatLevelNum = new Regex(@"^([A-Za-z() ]+?)\s+Level\s+(\d+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxEnableDisable = new Regex(@"^(Enable|Disable)\s+(.+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxAlways = new Regex(@"^Always\s+(.+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
    static readonly Regex RxNever = new Regex(@"^Never\s+(.+)$", RegexOptions.IgnoreCase | RegexOptions.Compiled);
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
        // 仅允许完整的常见英文复数后缀（且长度 > 3）做词级回退，避免短词误伤专有名词
        if (key.EndsWith("s", StringComparison.OrdinalIgnoreCase) && key.Length > 3 &&
            !key.EndsWith("ss", StringComparison.OrdinalIgnoreCase) &&
            !key.EndsWith("is", StringComparison.OrdinalIgnoreCase) &&
            !key.EndsWith("us", StringComparison.OrdinalIgnoreCase))
        {
            if (terms.TryGetValue(key.Substring(0, key.Length - 1), out mapped)) return mapped;
        }
        return null;
    }

    static string LookupSelectCat(string raw)
    {
        string key = raw.Trim();
        string mapped;
        if (selectCats.TryGetValue(key, out mapped)) return mapped;

        string prefix = "";
        string suffix = "";
        Match mp = RxSelectPermPrefix.Match(key);
        if (mp.Success)
        {
            string ptag = mp.Groups[1].Value.ToLowerInvariant();
            prefix = (ptag == "temp") ? "临时" : "永久";
            key = mp.Groups[2].Value.Trim();
            if (selectCats.TryGetValue(key, out mapped)) return prefix + mapped;
        }
        Match mn = RxSelectNowSuffix.Match(key);
        if (mn.Success)
        {
            suffix = "(当前)" + suffix;
            key = mn.Groups[1].Value.Trim();
            if (selectCats.TryGetValue(key, out mapped)) return prefix + mapped + suffix;
        }
        Match mt = RxSelectTagSuffix.Match(key);
        if (mt.Success)
        {
            string tag = mt.Groups[2].Value.ToLowerInvariant();
            if (tag.StartsWith("buggy")) suffix = "(有缺陷)" + suffix;
            else if (tag == "display") suffix = "(显示)" + suffix;
            else if (tag == "for practice") suffix = "(练习)" + suffix;
            else if (tag == "choose beginning ingame") suffix = "(开局选择)" + suffix;
            else if (tag == "beginner") suffix = "(新手)" + suffix;
            else if (tag == "incomplete") suffix = "(未完成)" + suffix;
            else if (tag == "leader") suffix = "(队长)" + suffix;
            else if (tag == "partner") suffix = "(搭档)" + suffix;
            else if (tag == "tens") suffix = "(十位)" + suffix;
            else if (tag == "units" || tag == "ones") suffix = "(个位)" + suffix;
            key = mt.Groups[1].Value.Trim();
            if (selectCats.TryGetValue(key, out mapped)) return prefix + mapped + suffix;
        }

        Match mo = RxSelectOrdinalItem.Match(key);
        if (mo.Success)
        {
            string noun = mo.Groups[2].Value.ToLowerInvariant();
            string nounZh = null;
            if (noun == "item") nounZh = "道具";
            else if (noun == "character" || noun == "char") nounZh = "角色";
            else if (noun == "weapon") nounZh = "武器";
            else if (noun == "gem") nounZh = "宝石";
            else if (noun == "card") nounZh = "卡牌";
            if (nounZh != null) return prefix + "第" + mo.Groups[1].Value + nounZh + suffix;
        }

        Match mc = RxSelectCardNum.Match(key);
        if (mc.Success)
        {
            string noun = mc.Groups[1].Value.ToLowerInvariant();
            string nounZh = noun.StartsWith("card") ? "卡牌 " :
                            noun.StartsWith("extra") ? "副武器 " : "能量珠槽位 ";
            return prefix + nounZh + mc.Groups[2].Value + suffix;
        }

        if (terms.TryGetValue(key, out mapped)) return prefix + mapped + suffix;
        return null;
    }

    static string LookupValue(string raw)
    {
        string key = raw.Trim();
        string mapped;
        if (values.TryGetValue(key, out mapped)) return mapped;
        if (terms.TryGetValue(key, out mapped)) return mapped;
        if (Regex.IsMatch(key, @"^[\d.\-/\s#%+,xX]+$")) return key;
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
            string catZh = LookupSelectCat(catKey);
            if (catZh != null)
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

        m = RxInfNote.Match(s);
        if (m.Success)
        {
            string t = LookupTerm(m.Groups[1].Value);
            if (t != null)
            {
                string rawNote = m.Groups[2].Success ? m.Groups[2].Value :
                                 m.Groups[3].Success ? m.Groups[3].Value : m.Groups[4].Value;
                string nl = rawNote.ToLowerInvariant();
                string noteZh = nl == "on" ? "开" :
                                nl == "off" ? "关" :
                                nl == "all" ? "全部" :
                                nl == "single" ? "单人" :
                                nl == "dual" ? "双人" :
                                nl == "solo" ? "单人" :
                                nl == "2-player game" ? "双人模式" :
                                nl == "vs game only" ? "仅对战模式" :
                                nl.StartsWith("turn on") ? "仅游戏内开启" : rawNote;
                return "无限" + t + " (" + noteZh + ")";
            }
        }

        m = RxInventoryModSlot.Match(s);
        if (m.Success) return "背包栏 " + m.Groups[1].Value + " 修改";

        m = RxItemModNum.Match(s);
        if (m.Success) return "道具修改 #" + m.Groups[1].Value;

        m = RxEnemyModNum.Match(s);
        if (m.Success) return "敌人修改 " + m.Groups[1].Value;

        m = RxEnemyHealthMod.Match(s);
        if (m.Success) return "敌人血量修改 " + m.Groups[1].Value;

        m = RxOneHitKill.Match(s);
        if (m.Success)
        {
            string tgt = m.Groups[1].Value.ToLowerInvariant();
            return "一击必杀" + (tgt.StartsWith("boss") ? "头目" : "敌人");
        }

        m = RxRapidFireSub.Match(s);
        if (m.Success)
        {
            string t = LookupTerm(m.Groups[1].Value);
            if (t != null) return "自动连发 - " + t;
        }

        m = RxAlwaysMax.Match(s);
        if (m.Success)
        {
            string t = LookupTerm(m.Groups[1].Value);
            if (t != null) return "始终最大" + t;
        }

        m = RxTimerStartsAt.Match(s);
        if (m.Success) return "计时器初始值 " + m.Groups[1].Value;

        m = RxScoreAlways.Match(s);
        if (m.Success) return "分数始终为 " + m.Groups[1].Value;

        m = RxExtraLifeEvery.Match(s);
        if (m.Success)
        {
            string t = LookupTerm(m.Groups[2].Value);
            if (t != null) return "每 " + m.Groups[1].Value + " " + t + "加一命";
        }

        m = RxDontLose.Match(s);
        if (m.Success)
        {
            string t = LookupTerm(m.Groups[1].Value);
            if (t != null) return "不损失" + t;
        }

        m = RxStartAt.Match(s);
        if (m.Success)
        {
            string unit = m.Groups[1].Value.ToLowerInvariant();
            string num = m.Groups[2].Value;
            if (unit == "world") return "从第 " + num + " 大关开始";
            if (unit == "level" || unit == "stage") return "从第 " + num + " 关开始";
            if (unit == "area") return "从第 " + num + " 区域开始";
            if (unit == "round") return "从第 " + num + " 回合开始";
            if (unit == "floor") return "从第 " + num + " 层开始";
            if (unit == "mission") return "从第 " + num + " 任务开始";
            if (unit == "scene") return "从第 " + num + " 场景开始";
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

        m = RxInfBothPlayers.Match(s);
        if (m.Success)
        {
            string t = LookupTerm(m.Groups[1].Value);
            if (t != null) return "双方无限" + t;
        }

        m = RxMaxOrdinal.Match(s);
        if (m.Success)
        {
            string t = LookupTerm(m.Groups[1].Value);
            if (t != null) return "最大" + t + " (第" + m.Groups[2].Value + "位)";
        }

        m = RxMaxParenOrdinal.Match(s);
        if (m.Success)
        {
            string t = LookupTerm(m.Groups[1].Value);
            if (t != null) return "最大" + t + " (第" + m.Groups[2].Value + "角色)";
        }

        m = RxMaxBothWeapon.Match(s);
        if (m.Success)
        {
            string t = LookupTerm(m.Groups[1].Value);
            if (t != null) return "最大武器威力 - " + t;
        }

        m = RxNumLivesContinues.Match(s);
        if (m.Success)
        {
            string u = m.Groups[2].Value.ToLowerInvariant();
            return u.StartsWith("cont") ? (m.Groups[1].Value + " 次续关") : (m.Groups[1].Value + " 条生命");
        }

        m = RxOnPickup.Match(s);
        if (m.Success)
        {
            string t = LookupTerm(m.Groups[2].Value);
            if (t != null) return "拾取获得 " + m.Groups[1].Value + " " + t;
        }

        m = RxStartWithNumBoth.Match(s);
        if (m.Success)
        {
            string t = LookupTerm(m.Groups[2].Value);
            if (t != null) return "双方开局拥有 " + m.Groups[1].Value + " " + t;
        }

        m = RxStartWithInfMax.Match(s);
        if (m.Success)
        {
            string t = LookupTerm(m.Groups[2].Value);
            if (t != null)
            {
                string mod = m.Groups[1].Value.StartsWith("Max", StringComparison.OrdinalIgnoreCase) ? "最大" : "无限";
                return "开局" + mod + t;
            }
        }

        m = RxNeverLose.Match(s);
        if (m.Success)
        {
            string t = LookupTerm(m.Groups[1].Value);
            if (t != null) return "永不失去" + t;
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

        m = RxStartOn.Match(s);
        if (m.Success)
        {
            string unit = m.Groups[1].Value.ToLowerInvariant();
            string num = m.Groups[2].Value;
            if (unit == "world") return "从第 " + num + " 大关开始";
            if (unit == "level") return "从第 " + num + " 关开始";
            if (unit == "stage") return "从第 " + num + " 关开始";
            if (unit == "area") return "从第 " + num + " 区域开始";
            if (unit == "round") return "从第 " + num + " 回合开始";
            if (unit == "floor") return "从第 " + num + " 层开始";
            if (unit == "mission") return "从第 " + num + " 任务开始";
            if (unit == "scene") return "从第 " + num + " 场景开始";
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

        m = RxHaveNumStat.Match(s);
        if (m.Success)
        {
            string t = LookupTerm(m.Groups[2].Value);
            if (t != null) return "拥有 " + m.Groups[1].Value + " " + t;
        }

        m = RxHaveMaxStat.Match(s);
        if (m.Success)
        {
            string t = LookupTerm(m.Groups[1].Value);
            if (t != null) return "拥有最大" + t;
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

        m = RxMagicTechNum.Match(s);
        if (m.Success)
        {
            string kind = m.Groups[1].Value.ToLowerInvariant();
            string kindZh = kind == "magic" ? "魔法 " :
                            kind == "tech" ? "特技 " :
                            kind == "skill" ? "技能 " :
                            kind == "weapon" ? "武器 " :
                            kind == "card" ? "卡牌 " : "副武器 ";
            return kindZh + m.Groups[2].Value;
        }

        m = RxStatOffset.Match(s);
        if (m.Success)
        {
            string t = LookupTerm(m.Groups[1].Value);
            if (t != null) return t + "偏移";
        }

        m = RxStatLevelNum.Match(s);
        if (m.Success)
        {
            string t = LookupTerm(m.Groups[1].Value);
            if (t != null) return t + "等级 " + m.Groups[2].Value;
        }

        m = RxEnableDisable.Match(s);
        if (m.Success)
        {
            string verb = m.Groups[1].Value.Equals("Enable", StringComparison.OrdinalIgnoreCase) ? "启用" : "禁用";
            string rest = m.Groups[2].Value.Trim();
            string mapped;
            if (phrases.TryGetValue(rest, out mapped) || terms.TryGetValue(rest, out mapped))
                return verb + mapped;
        }

        m = RxAlways.Match(s);
        if (m.Success)
        {
            string rest = m.Groups[1].Value.Trim();
            string mapped;
            if (phrases.TryGetValue(rest, out mapped))
                return "始终" + mapped;
        }

        m = RxNever.Match(s);
        if (m.Success)
        {
            string rest = m.Groups[1].Value.Trim();
            string mapped;
            if (phrases.TryGetValue(rest, out mapped))
                return "永不" + mapped;
        }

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
            playerNum = mm.Groups[2].Success ? mm.Groups[2].Value :
                        mm.Groups[3].Success ? mm.Groups[3].Value : mm.Groups[4].Value;
            body = mm.Groups[1].Value.Trim() + " - " + mm.Groups[5].Value.Trim();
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

        // 仅在剥离玩家或状态后缀后仍有完整译文时翻译；未匹配主体时保留原文防止误译
        if (!String.IsNullOrEmpty(suffixTag))
            return FormatPlayerPrefix(playerNum) + body + suffixTag;

        return DecodeHtmlEntities(rawDesc).Trim();
    }

    public static bool ContainsChinese(string s)
    {
        return !String.IsNullOrEmpty(s) && RxChinese.IsMatch(s);
    }

    public static int TranslateChtFile(string path, bool backup, out int totalEntries, out int changedEntries)
    {
        return TranslateChtFile(path, backup, false, out totalEntries, out changedEntries);
    }

    public static int TranslateChtFile(string path, bool backup, bool overwriteZh, out int totalEntries, out int changedEntries)
    {
        totalEntries = 0;
        changedEntries = 0;
        string text = Organizer.ReadTextAuto(path);
        var lines = Regex.Split(text, @"\r\n|\n|\r");
        var outLines = new List<string>(lines.Length + 16);
        var rxDesc = new Regex(@"^(\s*cheat(\d+)_desc\s*=\s*)""(.*)""(\s*)$", RegexOptions.IgnoreCase);
        var rxDescZh = new Regex(@"^(\s*cheat(\d+)_desc_zh\s*=\s*)""(.*)""(\s*)$", RegexOptions.IgnoreCase);

        // 先收集已有的 cheatN_desc_zh，默认保留（避免覆盖人工或离线精翻的中文描述）
        var existingZh = new Dictionary<int, string>();
        for (int i = 0; i < lines.Length; i++)
        {
            Match mz = rxDescZh.Match(lines[i]);
            if (mz.Success)
                existingZh[int.Parse(mz.Groups[2].Value)] = mz.Groups[3].Value;
        }

        // 双语更新计划：已有 cheatN_desc_zh 行则按索引原地更新，缺失则紧随 cheatN_desc 插入
        var zhUpdates = new Dictionary<int, string>();
        bool modified = false;
        for (int i = 0; i < lines.Length; i++)
        {
            string line = lines[i];
            if (i == lines.Length - 1 && line.Length == 0)
                continue;

            Match mz = rxDescZh.Match(line);
            if (mz.Success)
            {
                int zIdx = int.Parse(mz.Groups[2].Value);
                string oldZh = mz.Groups[3].Value;
                string newZh;
                if (zhUpdates.TryGetValue(zIdx, out newZh))
                {
                    if (newZh != oldZh)
                    {
                        line = mz.Groups[1].Value + "\"" + newZh + "\"" + mz.Groups[4].Value;
                        modified = true;
                    }
                    zhUpdates.Remove(zIdx);
                }
                else
                {
                    string cleanZh = DecodeHtmlEntities(oldZh).Trim().Replace("\"", "'");
                    if (cleanZh != oldZh)
                    {
                        line = mz.Groups[1].Value + "\"" + cleanZh + "\"" + mz.Groups[4].Value;
                        modified = true;
                    }
                }
                outLines.Add(line);
                continue;
            }

            Match m = rxDesc.Match(line);
            if (m.Success)
            {
                totalEntries++;
                int idx = int.Parse(m.Groups[2].Value);
                string orig = m.Groups[3].Value;
                string decoded = DecodeHtmlEntities(orig).Trim().Replace("\"", "'");
                if (decoded != orig)
                {
                    line = m.Groups[1].Value + "\"" + decoded + "\"" + m.Groups[4].Value;
                    modified = true;
                }
                outLines.Add(line);

                // 保留标准 cheatN_desc 为英文原文，译文写入 cheatN_desc_zh，实现中英双语且兼容 RetroArch
                if (!ContainsChinese(decoded))
                {
                    string curZh;
                    bool hasZh = existingZh.TryGetValue(idx, out curZh) && ContainsChinese(curZh);
                    if (!hasZh || overwriteZh)
                    {
                        string zh = Translate(decoded).Replace("\"", "'");
                        if (ContainsChinese(zh))
                        {
                            if (!existingZh.ContainsKey(idx))
                            {
                                outLines.Add("cheat" + idx + "_desc_zh = \"" + zh + "\"");
                                existingZh[idx] = zh;
                                changedEntries++;
                                modified = true;
                            }
                            else if (zh != existingZh[idx])
                            {
                                // 若旧的 desc_zh 行出现在后面，登记更新；若已出现在前面，直接回写
                                zhUpdates[idx] = zh;
                                changedEntries++;
                            }
                        }
                    }
                }
                else if (decoded != orig)
                {
                    changedEntries++;
                }
                continue;
            }
            outLines.Add(line);
        }

        // 若存在 cheatN_desc_zh 排在 cheatN_desc 之前的罕见情况，补做一次原地替换
        if (zhUpdates.Count > 0)
        {
            for (int i = 0; i < outLines.Count; i++)
            {
                Match mz = rxDescZh.Match(outLines[i]);
                if (!mz.Success) continue;
                int zIdx = int.Parse(mz.Groups[2].Value);
                string newZh;
                if (zhUpdates.TryGetValue(zIdx, out newZh))
                {
                    outLines[i] = mz.Groups[1].Value + "\"" + newZh + "\"" + mz.Groups[4].Value;
                    modified = true;
                    zhUpdates.Remove(zIdx);
                }
            }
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
        return TranslatePath(path, backup, false, log);
    }

    public static int TranslatePath(string path, bool backup, bool overwriteZh, Action<string> log)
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
            changedFiles += TranslateChtFile(f, backup, overwriteZh, out te, out ce);
            totalEntries += te;
            changedEntries += ce;
        }
        if (log != null)
            log(String.Format("双语处理完成：扫描 {0} 个文件，更新 {1} 个文件，条目 {2} / {3} 已写入/更新中文 (cheatN_desc_zh)",
                files.Length, changedFiles, changedEntries, totalEntries));
        return changedFiles;
    }
}
