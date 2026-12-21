// Data/FamAnim.json: Femme's animations and which one plays when.
// "anims": every DA_FamAnim_* data asset (class BCS_FamAnimationDataAsset):
//   movie  - its movie, as the pack keeps the game's Movie folder ("Fam/T_FAM_X"), or for a pair of flipbooks the movie made of them
//            ("Fam/" + the front flipbook's name with T_ for PF_/FP_ and without _FRONT);
//   loop   - the movie's Loop option / the flipbooks' bLooping;  script - the event script it starts;
//   off    - added to her place all along (BP_FamAnim_Offset's vector, or a one-key BP_FamAnim_Timeline curve);
//   slide  - X from, X to, seconds, again and again (a BP_FamAnim_Timeline curve with keys);
//   near   - DisplayTransform: from second, scale, X, Y, Z, how far towards the camera.
// "choose": the chooser table CT_MovieSource_Fam_V3: for each moment (its gameplay tag after the common prefix) the rows
//   {anim, alc [min,max] (AlcoholCurrent), level (CurrentGameLevel), ten (bIsMultipleOfTenRound: -1 any, 1, 0), phase (CurrentPhase)};
//   a nested table's rows with a deeper tag of their own are moments of their own ({anim} only).
// Project choices (names the app uses, small tweaks, a value the packages do not hold): FamAnimData.project.json.
using Newtonsoft.Json.Linq;
using CUE4Parse.UE4.Assets;
using CUE4Parse.UE4.Objects.Engine.Curves;
namespace Reflux;

public static class FamAnimData
{
    public static void Build(Ctx c)
    {
        var cfg = ProjectTable.Load("FamAnimData.project.json");
        var anims = Anims(c, cfg);
        var choose = Choose(c, cfg);
        c.Write("FamAnim.json", new JObject { ["anims"] = anims, ["choose"] = choose }.ToString(Newtonsoft.Json.Formatting.None));
        c.Log($"famanim: {anims.Count} anims, {choose.Count} moments");
        foreach (var (k, v) in choose) foreach (var r in (JArray)v!) if (anims[(string)r["anim"]!] == null) c.Log($"famanim: {k} names a missing animation {r["anim"]}");
    }

    /// <summary>The "anims" object. books, if given, gets each flipbook-pair movie's two flipbooks (object paths), for the films step.</summary>
    public static JObject Anims(Ctx c, JObject cfg, Dictionary<string, (string Front, string Back)>? books = null)
    {
        var movies = c.P.Files.Keys.Where(k => k.EndsWith(".mp4", StringComparison.OrdinalIgnoreCase) && k.Contains("/Content/")).ToList();
        var anims = new JObject();
        foreach (var da in AnimAssets.OfClass(c, "BCS_FamAnimationDataAsset").Where(a => a.Name.StartsWith(cfg["dataAssetPrefix"]!.ToString())).OrderBy(a => a.Name, StringComparer.Ordinal))
        {
            var exports = c.Json(da.File).OfType<JObject>().ToList();
            var me = exports.First(e => (string?)e["Name"] == da.Name); var p = (JObject)me["Properties"]!; var a = (JObject)p["FamAnimationData"]!;
            var e = new JObject();
            if (a["MediaSource"] is JObject ms)
            {
                var path = (string)ms["ObjectPath"]!; path = path[..path.LastIndexOf('.')]; // /Game/Bacchus/Movie/Fam/T_X
                // the media source's FilePath ("./Bacchus/Movie/Fam/T_X.mp4", from the Content folder)
                var src = c.Json(AnimAssets.FileOfObjectPath(c, path)).OfType<JObject>().First(x => (string?)x["Type"] == "FileMediaSource");
                var fp = ((string?)src["Properties"]?["FilePath"] ?? "").Replace('\\', '/').TrimStart('.', '/');
                var found = movies.FirstOrDefault(m => m.EndsWith("/Content/" + fp, StringComparison.OrdinalIgnoreCase));
                if (found == null) { c.Log($"famanim: no movie for {da.Name} ({path}: {fp})"); continue; }
                e["movie"] = found;
                e["loop"] = (string?)a["MediaPlayerOptions"]?["Loop"] is string l && l.EndsWith("::Enabled");
            }
            else
            {
                e["loop"] = (bool?)a["bLooping"] ?? false;
                var fp = (string)a["FlipbookFront"]!["AssetPathName"]!; var front = fp[(fp.LastIndexOf('.') + 1)..];
                e["movie"] = "Fam/" + System.Text.RegularExpressions.Regex.Replace(front, "^[PF]+_", "T_").Replace("_FRONT", "");
                if (books != null) books[(string)e["movie"]!] = (fp, (string)a["FlipbookBack"]!["AssetPathName"]!);
            }
            if (p["Script"]?["ObjectName"]?.ToString() is { } sc) e["script"] = sc[(sc.IndexOf('\'') + 1)..^1];
            Move(c, da, exports, p, e, cfg);
            anims[da.Name] = e;
        }
        // movies relative to the game's movie folder (the common folder of all of them)
        var root = CommonFolder(movies);
        foreach (var (_, v) in anims) if (((string)v!["movie"]!).Contains('/') && ((string)v["movie"]!).Contains(".mp4", StringComparison.OrdinalIgnoreCase))
            { var m = (string)v["movie"]!; v["movie"] = m[(root.Length + 1)..^4]; }
        // the puke tweak (project): she sits a little lower while puking, so that nothing below the picture's edge shows
        var tw = (JObject)cfg["offsetTweak"]!;
        foreach (var (_, v) in anims)
            if (((string)v!["movie"]!).Contains((string)tw["movieContains"]!) && v["off"] is JArray o && o.Select(x => (double)x!).SequenceEqual(tw["from"]!.Select(x => (double)x!))) v["off"] = tw["to"]!.DeepClone();
        return anims;
    }

    public static string CommonFolder(List<string> files)
    {
        var parts = files.Select(f => f.Split('/')[..^1]).ToList(); int n = 0;
        while (parts.All(p => p.Length > n && p[n] == parts[0][n])) n++;
        return string.Join('/', parts[0][..n]);
    }

    /// <summary>The animation objects: an offset, a timeline curve, a display transform.</summary>
    static void Move(Ctx c, AnimAssets.Asset da, List<JObject> exports, JObject p, JObject e, JObject cfg)
    {
        if (p["AnimationObjects"] is not JArray objs) return;
        var pk = (IoPackage)c.P.LoadPackage(da.File);
        foreach (var o in objs)
        {
            var name = o["ObjectName"]!.ToString(); name = name[(name.LastIndexOf(':') + 1)..^1];
            var ex = exports.First(x => (string?)x["Name"] == name); var props = ex["Properties"] as JObject;
            if (props?["LocationOffset"] is JObject lo && props["ScaleMultiplier"] != null)
            {
                // DisplayTransform; how far towards the camera: its BringToFrontAmount, or the class's default (not in any package: project table)
                var by = props["BringToFrontAmount"] ?? cfg["bringToFrontDefault"]!;
                e["near"] = new JArray((double?)props["StartTime"] ?? 0, (double?)props["ScaleMultiplier"] ?? 1, (double)lo["X"]!, (double)lo["Y"]!, (double)lo["Z"]!, by);
                continue;
            }
            if (props is { Count: > 0 }) continue; // decoded objects with other settings are not moves
            // Blueprint objects (CUE4Parse cannot read their properties here): read the saved values themselves
            var raw = AnimAssets.RawExport(c, da.File, pk.GetExportIndex(name, StringComparison.Ordinal));
            var (hdr, at) = AnimAssets.Header(raw);
            if (hdr.Count == 1 && raw.Length - at >= 24 && !hdr[0].Zero)
            {
                // one vector: the offset
                var v = new[] { BitConverter.ToDouble(raw, at), BitConverter.ToDouble(raw, at + 8), BitConverter.ToDouble(raw, at + 16) };
                if (raw.Length - at == 24 || raw.Length - at == 28) { e["off"] = new JArray(v.Cast<object>().ToArray()); continue; }
            }
            if (hdr.Count >= 1 && !hdr[0].Zero && raw.Length - at >= 4)
            {
                // the first value an import: a vector curve
                int idx = BitConverter.ToInt32(raw, at);
                if (idx < 0 && -idx - 1 < pk.ImportMap.Length)
                {
                    var r = pk.ResolveObjectIndex(pk.ImportMap[-idx - 1]);
                    if (r?.Load() is UCurveVector cv) Curve(cv, e);
                }
            }
        }
    }

    static void Curve(UCurveVector cv, JObject e)
    {
        var k = cv.FloatCurves.Select(f => f?.Keys ?? Array.Empty<FRichCurveKey>()).ToArray();
        if (k.All(x => x.Length <= 1)) { e["off"] = new JArray(k.Select(x => (object)(double)(x.Length > 0 ? x[0].Value : 0f)).ToArray()); return; }
        var X = k[0]; e["slide"] = new JArray((double)X[0].Value, (double)X[^1].Value, (double)X[^1].Time);
    }

    static JObject Choose(Ctx c, JObject cfg)
    {
        var ct = AnimAssets.OfClass(c, "ChooserTable").First(a => a.Name == (string)cfg["chooser"]!);
        var ex = c.Json(ct.File).OfType<JObject>().ToList();
        var root = ex.First(e => (string?)e["Name"] == ct.Name)["Properties"]!;
        var tagCol = ((JArray)root["ColumnsStructs"]!).First(x => x["RowValues"] is JArray rv && rv.All(r => r is JArray));
        var rowTags = ((JArray)tagCol["RowValues"]!).Select(r => ((JArray)r).Select(t => (string)t!).ToList()).ToList();
        // the tags' common part (up to a dot) is left out of the moments' names
        var segs = rowTags.SelectMany(t => t).Select(t => t.Split('.')).ToList(); int n = 0;
        while (segs.All(x => x.Length > n + 1 && x[n] == segs[0][n])) n++;
        var prefix = string.Join('.', segs[0][..n]) + ".";
        string Key(string tag) { var k = tag[prefix.Length..]; return cfg["moments"]?[k]?.ToString() ?? k; }
        var res = (JArray)root["CookedResults"]!; var outJ = new JObject();
        for (int i = 0; i < res.Count; i++)
        {
            var tag = rowTags[i].OrderBy(t => t.Length).First();
            if (res[i]["Asset"] is JObject a)
                outJ[Key(tag)] = new JArray(new JObject { ["anim"] = Name(a), ["alc"] = new JArray(null, null), ["level"] = null, ["ten"] = -1 });
            else if (res[i]["Chooser"] is JObject ch)
            {
                var sub = ex.First(e => (string?)e["Name"] == ch["ObjectName"]!.ToString().Split(':')[^1].TrimEnd('\''))["Properties"]!;
                var sres = (JArray)sub["CookedResults"]!; var cols = (JArray)sub["ColumnsStructs"]!;
                JToken? Col(string bound) => cols.FirstOrDefault(x => x["InputValue"]?["Binding"]?["PropertyBindingChain"] is JArray b && b.Count == 1 && (string)b[0]! == bound);
                var alc = Col("AlcoholCurrent")?["RowValues"] as JArray; var lvl = Col("CurrentGameLevel")?["RowValues"] as JArray;
                var ten = Col("bIsMultipleOfTenRound")?["RowValuesWithAny"] as JArray; var ph = Col("CurrentPhase")?["RowValues"] as JArray;
                var stags = cols.FirstOrDefault(x => x["RowValues"] is JArray rv && rv.All(r => r is JArray))?["RowValues"] as JArray;
                var rows = new JArray();
                for (int r = 0; r < sres.Count; r++)
                {
                    var anim = Name(sres[r]["Asset"]!);
                    var own = stags != null ? ((JArray)stags[r]).Select(t => (string)t!).FirstOrDefault(t => t != tag && t.StartsWith(tag + ".")) : null;
                    if (own != null) { outJ[Key(own)] = new JArray(new JObject { ["anim"] = anim }); continue; }
                    var row = new JObject { ["anim"] = anim, ["alc"] = Range(alc?[r]), ["level"] = Range(lvl?[r])[0], ["ten"] = (string?)ten?[r] switch { { } s when s.EndsWith("MatchTrue") => 1, { } s when s.EndsWith("MatchFalse") => 0, _ => -1 } };
                    if (ph != null) row["phase"] = (int)(double)ph[r]!;
                    rows.Add(row);
                }
                outJ[Key(tag)] = rows;
            }
        }
        foreach (var (k, v) in (JObject)cfg["copies"]!) if (outJ[(string)v!] is { } src) outJ[k] = src.DeepClone();
        return outJ;
    }
    static string Name(JToken a) { var s = a["ObjectName"]!.ToString(); return s[(s.IndexOf('\'') + 1)..^1]; }
    static JArray Range(JToken? r) => r == null ? new JArray(null, null) : new JArray((bool)r["bNoMin"]! ? null : (double)r["Min"]!, (bool)r["bNoMax"]! ? null : (double)r["Max"]!);
}
