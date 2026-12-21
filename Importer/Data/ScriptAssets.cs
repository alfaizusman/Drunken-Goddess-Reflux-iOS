// Game version 1.0.2 and later ship the scene scripts without their source text; what is left is the list of command objects the
// studio's compiler made from it. This turns those objects into the same flat op list ScriptCompiler makes from the text.
// Checked with version 1.0.1, which has both: the same commands, jumps and conditions in all 126 scripts, the same values.
using System.Globalization;
using System.Text.RegularExpressions;
using Newtonsoft.Json.Linq;
namespace Reflux;

sealed class ScriptAssets(JArray exports)
{
    // A command's arguments by place, "=": the value the game uses when the object does not store one. After "|": arguments only given by name.
    static readonly Dictionary<string, (string Name, JToken? Def)[][]> Args = Table("""
        AcceptDialogue Text=""; AchieveEnding EndingID; Achievement AchievementId; AddCoin Amount; AddGlass DrinkID; AdvanceChallengeRounds Count=5
        CallFunction FunctionName; CameraShake Rig,Duration; ChangeComicImage Image; ChoiceDialogue Text=""; ComicBlackOut Duration=0.5
        CountUpFamAlcoholMax |Duration=1; DestroyActor Name; Dialogue Text=""; DialogueNoVoice Text=""; EnableDrunkEffect Enabled=false
        FadeIn Duration=1; FadeOut Duration=1; HideBoard Speed=1; HideComicBlackOut Duration=0.5; HideSubLevel Level; LockInput Seconds; Log Text
        MarkPaintingSeen PaintingID; MoveComicImage |Ease="Smooth"; PlayBGM Sound|FadeInTime=1,FadeOutTime=1; PlayFamAnim Anim
        PlayFamAnimKeepCamera Anim; PlayFamAnimNoVoice Anim; PlayFamTrickCutIn Table; PlayFullscreenFlipbook Flipbook; PlayFullscreenMovie Movie
        PlayMovie Movie; PlayPlayerAnim Anim; PlaySE Sound; PlaySearchFamAnim Anim; PlaySequence Sequence; PlaySkillMovie Movie; PlayStaffRoll Data
        PreloadClass Class; PreloadFamAnim |Wait=true; PreloadFamTrickCutIn Table; PreloadMovie Movie; RadialBlur Strength=0.8|In=0.05
        ResetCameraOffset Duration=0; ResetDepthOfField Duration; ResetScreenDark Duration; ResetVignette Duration=0.5; RunScript Script
        SetActorTexture Name,Texture; SetBGMVolume Volume=1,Duration=0.5; SetCameraFOV FOV=0; SetCameraOffset Location={"X":0.0,"Y":0.0,"Z":0.0}
        SetChallengeBGMLevel Level; SetDepthOfField Target; SetDrunkEffectLevel Level=0; SetFamInRoom bInRoom=false; SetFamRoomDocumentsRead bRead
        SetGlassLabel DrinkID; SetGoddessFragmentDisplayHidden bHidden=true; SetKeyItemDisplayHidden bHidden=true; SetPlayerInFamRoom bInRoom=false
        SetPlayerLocation Location; SetPlayerRotation Rotation; SetPresentationLevel |Level=1; SetScreenDark DarkAdd|Duration=0.5
        SetVignette Intensity|Duration=0.5; ShowBlackBelt Text; ShowBoard Speed=1; ShowBoardPlayerAlcoholMaxPreview |Duration=1
        ShowComicChromaKey Image; ShowComicFlipbook Flipbook|Angle=0; ShowComicImageOverlay Image|FadeSeconds=0.3; ShowDeathCall Text; ShowEnding Image
        ShowGlowImage Image; ShowInputGuide Action="Move",Text; ShowMainGameHud |ZOrder=0; ShowOverkillBonus Text; ShowRabbitMemo |Text=""
        ShowScreenImage Image; ShowSubLevel Level; ShowTipsList WidgetClass; SpawnActor ActorClass,Location,Rotation,Name
        StartSearchMode |Win=true; StopBGM FadeOutTime=1; StopEffect Name; StopEffectImmediate Name; StopSE Name,FadeOutTime; VanishActor Name
        VoiceSyncDialogue Text; Wait Seconds; WaitChoice Choices; WaitChoiceWithHelp Choices; WaitConfirm Message; WaitEvent Tag; WaitMovieTime Seconds
        WaitPickKeyItems Items; WaitScriptTime Seconds; WaitSelectGlass Remove=false; WarpPlayer Point; WhiteOut Duration
        """);
    // Conditions that compare a value, with the value they use when the object does not store one
    static readonly Dictionary<string, string> Compared = new()
    {
        ["ArgInt"] = "0", ["ChallengeBGMLevel"] = "1", ["CurrentPhase"] = "1", ["CurrentTurn"] = "1", ["FamAlcoholPercent"] = "50",
        ["FamTableLevel"] = "1", ["FamTrickCutIn"] = "None", ["GameLevel"] = "1", ["RemainLife"] = "1", ["ResultIndex"] = "1",
    };

    static Dictionary<string, (string, JToken?)[][]> Table(string text)
    {
        static (string, JToken?)[] List(string s)
        {
            var r = new List<(string, JToken?)>(); int depth = 0, from = 0;
            for (int i = 0; i <= s.Length; i++)
            {
                if (i < s.Length) { if (s[i] == '{') depth++; else if (s[i] == '}') depth--; if (s[i] != ',' || depth > 0) continue; }
                var one = s[from..i]; from = i + 1; if (one.Length == 0) continue; int e = one.IndexOf('=');
                r.Add(e < 0 ? (one, null) : (one[..e], Norm(JToken.Parse(one[(e + 1)..]))));
            }
            return r.ToArray();
        }
        var t = new Dictionary<string, (string, JToken?)[][]>();
        foreach (var x in text.Split(new[] { ';', '\n' }, StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries))
        {
            int sp = x.IndexOf(' '); var p = x[(sp + 1)..].Split('|');
            t.Add(x[..sp], new[] { List(p[0]), p.Length > 1 ? List(p[1]) : Array.Empty<(string, JToken?)>() });
        }
        return t;
    }

    static readonly Regex EnumValue = new(@"^E\w+::(\w+)$", RegexOptions.CultureInvariant);
    readonly List<JArray> ops = new(); readonly Dictionary<string, int> labels = new(); readonly List<(int Op, string Label)> jumps = new();

    /// <summary>Whole numbers become "5.0" and floats their shortest form, as the text's numbers do.</summary>
    static JToken Norm(JToken v) => v.Type is JTokenType.Integer or JTokenType.Float ? new JValue(Number(v)) : v is JObject o ? new JObject(o.Properties().Select(p => new JProperty(p.Name, Norm(p.Value)))) : v.DeepClone();
    static double Number(JToken v) => ((JValue)v).Value is float f ? double.Parse(f.ToString("R", CultureInfo.InvariantCulture), CultureInfo.InvariantCulture) : Convert.ToDouble(((JValue)v).Value, CultureInfo.InvariantCulture);

    static JToken Value(JToken v)
    {
        if (v is JArray a) return new JArray(a.Select(Value));
        if (v is JObject o)
        {
            if (o["TableId"] != null) return new JObject { ["st"] = new JArray(o["TableId"]!.DeepClone(), o["Key"]!.DeepClone()) };
            if (o["Path"] is JObject path) { var n = ((string)path["AssetPathName"]!).Split('.')[^1].Split('/')[^1]; return new JObject { ["asset"] = n.EndsWith("_C", StringComparison.Ordinal) ? n[..^2] : n }; }
            if (o["Tag"] is JObject tag) return Value(tag);
            if (o["TagName"] != null) return o["TagName"]!.DeepClone();
            if (o["SourceString"] != null) return o["SourceString"]!.DeepClone();
            return new JObject(o.Properties().Where(p => p.Name != "Hex").Select(p => new JProperty(p.Name, Value(p.Value))));
        }
        if (v.Type == JTokenType.String && EnumValue.Match((string)v!) is { Success: true } m) return new JValue(m.Groups[1].Value);
        return Norm(v);
    }

    static JObject Props(JToken e) => e["Properties"] as JObject ?? new JObject();
    /// <summary>The objects a list property points at: "/Game/.../Name.12" is the package's export 12.</summary>
    IEnumerable<JToken> Refs(JObject p, string list) => (p[list] as JArray ?? new JArray()).Select(r => { var s = (string)r["ObjectPath"]!; return exports[int.Parse(s[(s.LastIndexOf('.') + 1)..], CultureInfo.InvariantCulture)]; });
    static string Name(string type, string prefix) => Regex.Replace(type.StartsWith("BP_", StringComparison.Ordinal) && type.EndsWith("_C", StringComparison.Ordinal) ? type[..^2] : type, $"^(?:BCS_Chobi|CBS_|BP_Chobi){prefix}_", "");

    string? Conditions(JObject p) => p["Conditions"] is JArray { Count: > 0 } ? string.Join(" && ", Refs(p, "Conditions").Select(Condition)) : null;
    static string Condition(JToken e)
    {
        var n = Name((string)e["Type"]!, "Condition"); var p = Props(e); string? arg = (string?)(p["Key"] ?? p["ID"] ?? p["KeyItemID"] ?? p["EndingID"]);
        var s = ((bool?)p["bNegate"] == true ? "!" : "") + n + (arg != null ? $"({arg})" : "");
        if (!Compared.TryGetValue(n, out var def)) return s;
        var op = ((string?)p["Op"])?.Split("::")[^1] switch { null => n == "FamAlcoholPercent" ? ">=" : "==", "Equal" => "==", "NotEqual" => "!=", "Greater" => ">", "GreaterOrEqual" => ">=", "Less" => "<", "LessOrEqual" => "<=", var x => throw new FormatException("unknown comparison " + x) };
        return $"{s} {op} {(p["Value"] is { } v ? ((string)v!).Split("::")[^1] : def)}";
    }

    int Emit(params JToken?[] x) { ops.Add(new JArray(x.Select(v => v ?? JValue.CreateNull()))); return ops.Count - 1; }
    void Block(JObject p, string list) { foreach (var e in Refs(p, list)) One(e); }
    void One(JToken e)
    {
        var type = (string)e["Type"]!; var p = Props(e);
        switch (type)
        {
            case "CBS_Command_Comment": return;
            case "CBS_Command_If":
                {
                    int open = Emit("unless", Conditions(p) ?? throw new FormatException("a condition is missing"), null); Block(p, "ThenCommands");
                    if (p["ElseCommands"] is JArray { Count: > 0 }) { int skip = Emit("goto", null); ops[open][2] = ops.Count; Block(p, "ElseCommands"); ops[skip][1] = ops.Count; }
                    else ops[open][2] = ops.Count;
                    return;
                }
            case "CBS_Command_Switch":
                {
                    var ends = new List<int>(); int? open = null; bool started = false;
                    foreach (var c in Refs(p, "Cases"))
                    {
                        if (started) ends.Add(Emit("goto", null));
                        if (open != null) ops[open.Value][2] = ops.Count;
                        open = Conditions(Props(c)) is { } when ? Emit("unless", when, null) : null; started = true; Block(Props(c), "Commands");
                    }
                    if (open != null) ops[open.Value][2] = ops.Count;
                    foreach (var g in ends) ops[g][1] = ops.Count;
                    return;
                }
            case "CBS_Command_Random":
                {
                    var ends = new List<int>(); var pick = new JArray(); int at = Emit("pick", pick); pick = (JArray)ops[at][1];
                    foreach (var c in Refs(p, "Candidates"))
                    {
                        if (pick.Count > 0) ends.Add(Emit("goto", null));
                        pick.Add(new JArray(Props(c)["Weight"] is { } w ? Number(w) : 1.0, ops.Count)); Block(Props(c), "Commands");
                    }
                    foreach (var g in ends) ops[g][1] = ops.Count;
                    return;
                }
            case "CBS_Command_Jump": jumps.Add((Emit("goto", null), (string)p["Label"]!)); return;
            case "CBS_Command_Label": labels[(string)p["Name"]!] = ops.Count; return;
        }
        var name = Name(type, "Command"); if (name == "HideCoinUI") name = "HideCoin"; // its blueprint is called differently
        var named = new JObject(p.Properties().Select(x => new JProperty(x.Name, Value(x.Value)))); var args = new JArray();
        if (Args.TryGetValue(name, out var known))
        {
            bool place = true;
            foreach (var (n, def) in known[0])
            {
                var v = named[n] ?? def; if (v == null) { place = false; continue; }
                named.Remove(n); if (place) args.Add(v.DeepClone()); else named[n] = v.DeepClone();
            }
            foreach (var (n, def) in known[1]) if (named[n] == null && def != null) named[n] = def.DeepClone();
        }
        Emit("do", name, args, named);
    }

    public static JArray Compile(JArray exports)
    {
        var s = new ScriptAssets(exports); s.Block(Props(exports.First(e => (string?)e["Type"] == "CBS_ScriptAsset")), "Commands");
        foreach (var (i, l) in s.jumps) s.ops[i][1] = s.labels.TryGetValue(l, out var to) ? to : throw new FormatException("no label " + l);
        return new JArray(s.ops);
    }
}
