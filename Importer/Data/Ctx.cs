// What every converter gets: the player's game files (read-only) and the folder to write the pack's Data into.
using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Assets.Exports;
using Newtonsoft.Json.Linq;
namespace Reflux;

public sealed class Ctx
{
    public required DefaultFileProvider P { get; init; }
    /// <summary>The pack's Data folder (writes go here, e.g. Path.Combine(Out, "Scripts.json")).</summary>
    public required string Out { get; init; }
    public Action<string> Log { get; init; } = Console.WriteLine;

    /// <summary>Every package path under a folder of the game, e.g. Packages("PUKEY_GODDESS_SHOT_TRICK/Content/Bacchus/EventScript").</summary>
    public IEnumerable<string> Packages(string folder) =>
        P.Files.Keys.Where(k => k.StartsWith(folder, StringComparison.OrdinalIgnoreCase) && k.EndsWith(".uasset", StringComparison.OrdinalIgnoreCase)).Order(StringComparer.Ordinal);

    /// <summary>A package's exports, as CUE4Parse reads them.</summary>
    public IReadOnlyList<UObject> Exports(string package) => P.LoadPackage(package).GetExports().ToList();

    /// <summary>A package's exports as CUE4Parse's JSON (the same shape `RefluxImporter json` prints).</summary>
    public JArray Json(string package) => JArray.FromObject(Exports(package), Newtonsoft.Json.JsonSerializer.Create(new Newtonsoft.Json.JsonSerializerSettings { ReferenceLoopHandling = Newtonsoft.Json.ReferenceLoopHandling.Ignore }));

    public void Write(string rel, string text) { var f = Path.Combine(Out, rel); Directory.CreateDirectory(Path.GetDirectoryName(f)!); File.WriteAllText(f, text, new System.Text.UTF8Encoding(false)); }
    public void Write(string rel, byte[] bytes) { var f = Path.Combine(Out, rel); Directory.CreateDirectory(Path.GetDirectoryName(f)!); File.WriteAllBytes(f, bytes); }
}

public static class Converters
{
    /// <summary>Each piece of the pack's Data folder, by name. Each lives in its own file in Data/.</summary>
    public static readonly (string Name, Action<Ctx> Build)[] All =
    {
        ("game", GameData.Build),         // Data/Game/**.json: the game's data assets (tables, drinks, souls, cards ...)
        ("text", TextData.Build),         // Data/Text/*.json: every line of text in 15 languages
        ("fonts", FontData.Build),        // Data/Fonts/*.ttf
        ("ui", UiData.Build),             // Data/UI/*.json: the screens' layouts
        ("scripts", ScriptData.Build),    // Data/Scripts.json: the scene scripts, compiled
        ("fammouth", FamMouthData.Build), // Data/FamMouth.json
        ("famanim", FamAnimData.Build),   // Data/FamAnim.json
        ("seq", SeqData.Build),           // Data/Seq.json
        ("aura", AuraData.Build),         // Data/AuraPoints.json
        ("patches", Patches.Build),       // this project's own edits to the files above (Data/*.patches.json)
    };
    public static void Run(Ctx c, IEnumerable<string> names)
    {
        var want = names.ToHashSet();
        foreach (var (n, b) in All) if (want.Count == 0 || want.Contains(n)) { var sw = System.Diagnostics.Stopwatch.StartNew(); b(c); c.Log($"{n}: {sw.Elapsed.TotalSeconds:F1} s"); }
    }
}
