// Data/Seq.json: the frame-by-frame animations (glasses, effects, souls, cut-ins), read from the game's PaperFlipbooks:
// { "<flipbook name>": [["/Game/Bacchus/<folder>/<drawing>", <second the drawing ends>], ...] }.
// Kept exactly as the old tool (Tools/62_sequences.py) made it from GIFs of the flipbooks:
// - the drawings are all textures in the folder of the flipbook's drawings, by name ('-' written '_', as the app's assets are named);
// - a frame lasts as the GIF showed it: runs of the same drawing are one GIF frame, of (run * round(1000 / fps)) ms cut to 10 ms;
// - if the folder has as many drawings as the GIF frames, drawing i ends where GIF frame i ends; else drawing i ends at
//   (number in the next drawing's name - 1) / 24 s (the last at (its number + 1) / 24 s).
// Not here: Femme's own flipbooks (those her animation data assets use, and any other flipbook in their folders): they become movies,
// and flipbooks whose drawings share a folder with other things (sheets of a temporary effect).
using Newtonsoft.Json.Linq;
namespace Reflux;

public static class SeqData
{
    public static void Build(Ctx c)
    {
        var assets = AnimAssets.All(c);
        var byFolder = assets.Where(a => a.Package.StartsWith("/Game/")).ToLookup(a => a.Package[..a.Package.LastIndexOf('/')]);
        // Femme's flipbooks: the ones her animation data assets play, and their folders
        var famFolders = new HashSet<string>();
        foreach (var da in AnimAssets.OfClass(c, "BCS_FamAnimationDataAsset"))
        {
            var d = c.Json(da.File).OfType<JObject>().FirstOrDefault(e => (string?)e["Type"] == "BCS_FamAnimationDataAsset")?["Properties"]?["FamAnimationData"];
            foreach (var k in new[] { "FlipbookFront", "FlipbookBack" })
                if (d?[k]?["AssetPathName"]?.ToString() is { Length: > 0 } p) { p = p[..p.LastIndexOf('.')]; famFolders.Add(p[..p.LastIndexOf('/')]); }
        }
        var outJ = new JObject();
        foreach (var fb in AnimAssets.OfClass(c, "PaperFlipbook").OrderBy(a => a.Package, StringComparer.Ordinal))
        {
            if (famFolders.Contains(fb.Package[..fb.Package.LastIndexOf('/')])) continue;
            var p = c.Json(fb.File).OfType<JObject>().First(e => (string?)e["Type"] == "PaperFlipbook")["Properties"]!;
            double fps = (double?)p["FramesPerSecond"] ?? 15.0;
            var keys = (p["KeyFrames"] as JArray ?? new JArray()).Select(k => ((string?)k["Sprite"]?["ObjectPath"], (int?)k["FrameRun"] ?? 1)).ToList();
            if (keys.Count == 0 || keys.Any(k => k.Item1 == null)) { c.Log($"seq: {fb.Name}: no keys"); continue; }
            // the folder of the drawings: the folder of its sprites' textures named after the flipbook (T_ for PF_), else the first sprite's
            string? TexOf(string spritePath)
            {
                var sp = c.Json(AnimAssets.FileOfObjectPath(c, spritePath)).OfType<JObject>().First(e => (string?)e["Type"] == "PaperSprite");
                var t = (string?)sp["Properties"]?["BakedSourceTexture"]?["ObjectPath"] ?? (string?)sp["BakedSourceTexture"]?["ObjectPath"] ?? (string?)sp["Properties"]?["SourceTexture"]?["ObjectPath"];
                return t == null ? null : t[..t.LastIndexOf('.')][..t.LastIndexOf('/')];
            }
            // (a sprite lies beside its texture: look at the sprites' folders first, and read a sprite only when none is named so)
            var want = System.Text.RegularExpressions.Regex.Replace(fb.Name, "^[A-Z]+_", "T_");
            var named = keys.Select(k => k.Item1!).Distinct().FirstOrDefault(sp => { var q = sp[..sp.LastIndexOf('/')]; return q[(q.LastIndexOf('/') + 1)..] == want; });
            var folder = named != null ? TexOf(named) : null;
            if (folder == null || folder[(folder.LastIndexOf('/') + 1)..] != want) folder = TexOf(keys[0].Item1!);
            if (folder == null) { c.Log($"seq: {fb.Name}: no texture"); continue; }
            var inFolder = byFolder[folder].ToList();
            if (inFolder.Any(a => a.Class is not ("Texture2D" or "PaperSprite" or "PaperFlipbook"))) { c.Log($"seq: {fb.Name}: {folder} has {string.Join(",", inFolder.Select(a => a.Class).Distinct())}"); continue; } // not a folder of drawings
            var pics = inFolder.Where(a => a.Class == "Texture2D").Select(a => a.Name.Replace('-', '_')).OrderBy(n => n, StringComparer.Ordinal).ToList();
            if (pics.Count == 0) continue;
            // the GIF's frames: runs of one drawing
            int ms = (int)Math.Round(1000 / fps, MidpointRounding.ToEven); var runs = new List<(string, int)>();
            foreach (var (s, r) in keys) for (int i = 0; i < r; i++) { if (runs.Count > 0 && runs[^1].Item1 == s) runs[^1] = (s, runs[^1].Item2 + 1); else runs.Add((s!, 1)); }
            var dur = runs.Select(x => x.Item2 * ms / 10 * 10 / 1000.0).ToList();
            var bas = "/Game/" + folder["/Game/".Length..].Replace('-', '_') + "/";
            var e = new JArray(); double t = 0;
            if (pics.Count == dur.Count)
                for (int i = 0; i < pics.Count; i++) { t += dur[i]; e.Add(new JArray(bas + pics[i], Py.Round(t, 3))); }
            else
            {
                var num = pics.Select(n => { var m = System.Text.RegularExpressions.Regex.Match(n, @"(\d+)$"); return m.Success ? int.Parse(m.Value) : 0; }).ToList();
                const double step = 24;
                for (int i = 0; i < pics.Count; i++) { t = i + 1 < pics.Count ? (num[i + 1] - 1) / step : (num[i] + 1) / step; e.Add(new JArray(bas + pics[i], Py.Round(t, 3))); }
            }
            outJ[fb.Name.Replace('-', '_')] = e;
        }
        c.Write("Seq.json", outJ.ToString(Newtonsoft.Json.Formatting.None));
        c.Log($"seq: {outJ.Count} animations");
    }
}
