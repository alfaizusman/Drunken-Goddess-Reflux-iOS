using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Versions;
using CUE4Parse.UE4.Objects.Core.Misc;
using CUE4Parse.Encryption.Aes;
using CUE4Parse.UE4.Assets.Exports.Texture;
using Reflux;

Reflux.MeshLods.Register(); // before anything is read
#if AOT_ROOTS
if (!System.Runtime.CompilerServices.RuntimeFeature.IsDynamicCodeSupported) Reflux.AotRoots.Keep(args.Length < 0); // native builds: see AotRoots.cs (generated)
#endif
if (args.Length == 0 || args[0].StartsWith("--") || args[0] == "import") { Environment.ExitCode = Reflux.Import.Run(args.SkipWhile(a => a == "import").ToArray()); return; }
var cmd = args[0];
if (Environment.GetEnvironmentVariable("CUE4LOG") == "1") Serilog.Log.Logger = new Serilog.LoggerConfiguration().MinimumLevel.Verbose().WriteTo.Sink(new ConsoleSink()).CreateLogger();
if (cmd == "unzip-game") // unzip-game <zip> <dest>: what the Android app does with a game zip (testing)
{
    var sw = System.Diagnostics.Stopwatch.StartNew(); var why = GameZip.Extract(args[1], args[2], Console.WriteLine);
    Console.WriteLine((why ?? "done") + $" in {sw.Elapsed.TotalSeconds:F1} s"); return;
}
if (cmd == "usmap") // usmap <exe> <out.usmap>
{
    var sw = System.Diagnostics.Stopwatch.StartNew(); var m = new Mappings(File.ReadAllBytes(args[1]));
    File.WriteAllBytes(args[2], m.ToUsmap()); Console.WriteLine($"{m.Classes.Count} classes, {m.Structs.Count} structs, {m.Enums.Count} enums in {sw.Elapsed.TotalSeconds:F1} s");
    return;
}
if (cmd == "json") // json <game folder> <usmap> <package paths...>: every export as CUE4Parse's JSON
{
    var p = Game.Open(args[1], args[2]);
    foreach (var path in args.Skip(3))
        try { var ex = p.LoadPackage(path).GetExports().ToList(); var j = Newtonsoft.Json.JsonConvert.SerializeObject(ex, Newtonsoft.Json.Formatting.Indented); Console.WriteLine($"== {path}: {ex.Count} exports, {j.Length} chars: {string.Join(" ", ex.Select(e => e.ExportType).Distinct())}"); Console.WriteLine(j[..Math.Min(j.Length, int.Parse(Environment.GetEnvironmentVariable("JLEN") ?? "900"))]); }
        catch (Exception e) { Console.WriteLine($"== {path}: FAILED {e.GetType().Name} {e.Message}"); }
    return;
}
if (cmd == "sound") // sound <game> <usmap> <package> <out.binka>
{
    var p = Game.Open(args[1], args[2]);
    var w = p.LoadPackage(args[3]).GetExports().OfType<CUE4Parse.UE4.Assets.Exports.Sound.USoundWave>().First();
    var b = Sound.Binka(w); if (b == null) { Console.WriteLine("not Bink Audio"); return; }
    File.WriteAllBytes(args[4], b); Console.WriteLine($"{b.Length} bytes, 0x9999 at {Array.IndexOf(b, (byte)0x99)}");
    return;
}
if (cmd == "data") // data <game> <usmap> <out Data folder> [converter names...]
{
    Converters.Run(new Ctx { P = Game.Open(args[1], args[2]), Out = args[3] }, args.Skip(4));
    return;
}
if (cmd == "texinfo") // texinfo <game> <usmap> <recipes.json>: the formats of every source picture
{
    var p = Game.Open(args[1], args[2]); var r = Recipes.Load(args[3]); var count = new Dictionary<string, int>(); var fails = 0;
    foreach (var x in r["tex"]) foreach (var src in x.Args.Where(a => a.Type == Newtonsoft.Json.Linq.JTokenType.String).Select(a => (string)a!))
        try
        {
            var t = p.LoadPackageObject<UTexture>(Recipe.Package(src)[..^7] + "." + src.Split('/')[^1]); var pd = t.PlatformData;
            var k = $"{t.GetType().Name} {pd.PixelFormat} slices {pd.GetNumSlices()} srgb {t.SRGB}"; count[k] = count.GetValueOrDefault(k) + 1;
        }
        catch (Exception e) { if (fails++ < 10) Console.WriteLine($"FAIL {src}: {e.Message}"); }
    foreach (var kv in count.OrderByDescending(k => k.Value)) Console.WriteLine($"{kv.Value,5} {kv.Key}"); Console.WriteLine($"{fails} failed");
    return;
}
if (cmd == "texdump") // texdump <game> <usmap> </Game/path> <out prefix>
{
    Tex.Dump(Game.Open(args[1], args[2]), args[3], args[4]); return;
}
if (cmd == "pack") // pack <game> <usmap> <recipes.json> <out folder> <mac|phone> [tex snd mesh ...]
{
    Pack.Build(Game.Open(args[1], args[2]), args[3], args[4], args[5] == "phone" ? Target.Phone : Target.Mac, args.Skip(6).ToHashSet(), Console.WriteLine); return;
}
if (cmd == "meshinfo") // meshinfo <game> <usmap> </Game/path>
{
    var p = Game.Open(args[1], args[2]); var g = args[3];
    var m = p.LoadPackageObject<Reflux.MeshLods>(Recipe.Package(g)[..^7] + "." + g.Split('/')[^1]);
    Console.WriteLine($"lods {m.Lods.Length}");
    foreach (var l in m.Lods) Console.WriteLine($"verts {l.PositionVertexBuffer?.Verts?.Length} uv {l.VertexBuffer?.UV?.Length} idx {l.IndexBuffer?.Length} sections {l.Sections?.Length} skip {l.SkipLod} inlined? {l.GetType().GetProperty("bBuffersInlined")?.GetValue(l)}");
    return;
}
if (cmd == "raw") // raw <game> <usmap> <package> <out>: the package file's bytes
{
    var p = Game.Open(args[1], args[2]); File.WriteAllBytes(args[4], p.Files[args[3]].Read()); return;
}
if (cmd == "glb") // glb <game> <usmap> </Game/path> <out>
{
    var p = Game.Open(args[1], args[2]); File.WriteAllBytes(args[4], Reflux.Mesh.Glb(p, args[3])); return;
}
if (cmd == "probe") // probe <game folder> <usmap> <object paths...>
{
    var p = Game.Open(args[1], args[2]);
    foreach (var path in args.Skip(3))
    {
        var t = p.LoadPackageObject<UTexture>(path); var pd = t.PlatformData;
        Console.WriteLine($"{path}: {t.GetType().Name} fmt {pd.PixelFormat} {pd.SizeX}x{pd.SizeY} mips {pd.Mips.Length} bytes {pd.Mips[0].BulkData?.Data?.Length} srgb {t.SRGB}");
    }
}
