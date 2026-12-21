// Writes the data pack: pictures (.dgt), sounds (.binka), models (.glb), films, data and the manifest.
using CUE4Parse.FileProvider;
namespace Reflux;
static class Pack
{
    public static void Build(DefaultFileProvider p, string recipesFile, string outDir, Target target, ISet<string> parts, Action<string> log)
    {
        var r = Recipes.Load(recipesFile); var kinds = Recipes.Kinds(recipesFile); int done = 0, failed = 0;
        void Step(string kind, IEnumerable<Recipe> list, string ext, Func<Recipe, byte[]?> make)
        {
            if (parts.Count > 0 && !parts.Contains(kind)) return;
            var sw = System.Diagnostics.Stopwatch.StartNew(); int n = 0; var items = list.ToList(); Progress.Begin(kind, items.Count);
            Parallel.ForEach(items, new ParallelOptions { MaxDegreeOfParallelism = Math.Max(2, Environment.ProcessorCount / 2) }, x =>
            {
                try
                {
                    var b = make(x) ?? throw new InvalidDataException("nothing made");
                    var f = Path.Combine(outDir, "Game", x.Pack["/Game/".Length..] + ext); Directory.CreateDirectory(Path.GetDirectoryName(f)!); File.WriteAllBytes(f, b);
                    Interlocked.Increment(ref n); Interlocked.Increment(ref done);
                }
                catch (Exception e) { Interlocked.Increment(ref failed); log($"FAILED {x.Pack}: {e.GetType().Name}: {e.Message}"); }
                Progress.Tick();
            });
            log($"{kind}: {n} in {sw.Elapsed.TotalSeconds:F1} s");
        }
        Step("tex", r["tex"], ".dgt", x => Tex.Make(p, x, kinds.GetValueOrDefault(x.Pack, ""), target));
        Step("snd", r["snd"], ".binka", x => Sound.Binka(p.LoadPackage(Recipe.Package(x.Src())).GetExports().OfType<CUE4Parse.UE4.Assets.Exports.Sound.USoundWave>().First()));
        Step("mesh", r["mesh"], ".glb", x => Mesh.Glb(p, x.Src()));
        if (parts.Count == 0 || parts.Contains("films")) { var (d, f) = Film.Build(p, outDir, target, log); done += d; failed += f; } // <out>/Movies
        if (parts.Count == 0 || parts.Contains("data"))
        {
            var sw = System.Diagnostics.Stopwatch.StartNew(); Progress.Begin("data", 1);
            try { Converters.Run(new Ctx { P = p, Out = Path.Combine(outDir, "Data"), Log = log }, Array.Empty<string>()); done++; }
            catch (Exception e) { failed++; log($"FAILED data: {e.Message}"); }
            log($"data: {sw.Elapsed.TotalSeconds:F1} s");
        }
        // what the app checks before using the pack: the layout, the asset index it was made for, and the picture formats
        if (failed == 0 && parts.Count == 0)
            File.WriteAllText(Path.Combine(outDir, "manifest.json"), new Newtonsoft.Json.Linq.JObject
            {
                ["format"] = 1, ["index_version"] = Recipes.Version(recipesFile), ["gpu"] = target == Target.Mac ? "bc" : "astc",
                ["made_by"] = "Reflux Importer " + typeof(Pack).Assembly.GetName().Version?.ToString(3), ["made"] = DateTime.UtcNow.ToString("yyyy-MM-dd"),
            }.ToString());
        else if (failed > 0) log("no manifest written: the app will not use a pack with missing parts");
        log($"{done} written, {failed} failed");
    }
}
