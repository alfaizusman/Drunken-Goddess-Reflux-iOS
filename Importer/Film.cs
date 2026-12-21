// The pack's films (<out>/Movies, as the game's Movie folder):
//   1. the game's own .mp4 films, copied unchanged;
//   2. Femme's frame-by-frame animations (a pair of Paper2D flipbooks, back and front) made into films like the others:
//      every frame green (the colour the app keys out), the back drawing over it, the front drawing on top;
//   3. X_LOOP for every film a looping animation plays: X several times over (at least 8 s), so that the player has to
//      jump back rarely; the same pictures, not encoded again (Mp4.Loop).
// Which animations are flipbook pairs, their films' names and which films loop come from the famanim converter (FamAnimData.Anims).
// Phone pack: for now the same films as the Mac pack.
using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Assets.Exports.Texture;
using Newtonsoft.Json.Linq;
namespace Reflux;

static class Film
{
    const int W = 1920, H = 1080, StillFrames = 12; // a flipbook of one drawing still has to last long enough to be seen
    static readonly byte[] Key = { 0, 255, 0 };

    public static (int Done, int Failed) Build(DefaultFileProvider p, string outDir, Target target, Action<string> log)
    {
        // a phone has the game running beside the import and some of these films are large: only a few at once there
        static ParallelOptions Few(int Phone, int Else = -1) => new() { MaxDegreeOfParallelism = Video.OnPhone ? Phone : Else };
        var sw = System.Diagnostics.Stopwatch.StartNew(); int copied = 0, drawn = 0, loops = 0, failed = 0;
        var dir = Path.Combine(outDir, "Movies");
        string Out(string movie) { var f = Path.Combine(dir, movie + ".mp4"); Directory.CreateDirectory(Path.GetDirectoryName(f)!); return f; }
        void Try(string what, Action a) { try { a(); } catch (Exception e) { Interlocked.Increment(ref failed); log($"FAILED film {what}: {e.Message}"); } Progress.Tick(); }

        // 1. the game's own films
        var movies = p.Files.Keys.Where(k => k.EndsWith(".mp4", StringComparison.OrdinalIgnoreCase) && k.Contains("/Content/")).ToList();
        var root = FamAnimData.CommonFolder(movies); Progress.Begin("films-copy", movies.Count);
        Parallel.ForEach(movies, Few(2), m => Try(m, () => { File.WriteAllBytes(Out(m[(root.Length + 1)..^4]), p.Files[m].Read()); Interlocked.Increment(ref copied); }));

        // 2. the flipbook films
        var books = new Dictionary<string, (string Front, string Back)>();
        var cfg = ProjectTable.Load("FamAnimData.project.json"); var anims = FamAnimData.Anims(new Ctx { P = p, Out = outDir, Log = log }, cfg, books);
        var hold = (JObject)cfg["filmHold"]!; Progress.Begin("films-draw", books.Count);
        Parallel.ForEach(books, Few(1, 2), b => Try(b.Key, () =>
        {
            Draw(p, b.Value.Front, b.Value.Back, b.Key.Contains((string)hold["nameContains"]!) ? (int)hold["frames"]! : 0, Out(b.Key)); Interlocked.Increment(ref drawn);
        }));

        // 2b. phones: films above 1080 lines or level 4.2 are more than many phones' decoders take; made smaller first (loops are made from them)
        int shrunk = 0; var all = Directory.GetFiles(dir, "*.mp4", SearchOption.AllDirectories);
        if (target == Target.Phone) Progress.Begin("films-shrink", all.Length);
        if (target == Target.Phone)
            Parallel.ForEach(all, new ParallelOptions { MaxDegreeOfParallelism = Video.OnPhone ? 2 : 3 /* a phone has few video encoders */ }, f => Try(Path.GetFileName(f), () =>
            {
                var (h, level) = Mp4.Size(File.ReadAllBytes(f)); if (h <= 1080 && level <= 42) return;
                var tmp = f + ".small.mp4"; Video.Shrink(f, tmp, 1080); File.Move(tmp, f, true); Interlocked.Increment(ref shrunk);
            }));

        // 3. the loops
        var looping = anims.Properties().Select(a => a.Value).Where(a => (bool?)a["loop"] == true).Select(a => (string)a["movie"]!).Distinct().ToList(); Progress.Begin("films-loop", looping.Count);
        Parallel.ForEach(looping, Few(2), m => Try(m + "_LOOP", () =>
        {
            var f = Out(m); if (!File.Exists(f)) throw new FileNotFoundException("no film", m);
            var src = File.ReadAllBytes(f); File.WriteAllBytes(Out(m + "_LOOP"), Mp4.Loop(src, Mp4.Times(Mp4.Video(src)))); Interlocked.Increment(ref loops);
        }));
        // the game's own films that the app ends early (see filmHold) hold their last picture as the drawn ones do; not the looping ones
        var once = anims.Properties().Select(a => a.Value).Where(a => (bool?)a["loop"] != true).Select(a => (string)a["movie"]!).Where(m => m.Contains((string)hold["nameContains"]!) && !books.ContainsKey(m)).Distinct();
        Parallel.ForEach(once, Few(2), m => Try(m, () => { var f = Out(m); File.WriteAllBytes(f, Mp4.Hold(File.ReadAllBytes(f), (int)hold["frames"]!)); }));
        log($"films: {copied} copied, {drawn} drawn, {shrunk} made smaller for phones, {loops} loops in {sw.Elapsed.TotalSeconds:F1} s");
        return (copied + drawn + loops, failed);
    }

    /// <summary>A flipbook: its speed and, for every frame, its drawing (the sprite's source picture, as an object path).</summary>
    public static (double Fps, List<string> Frames) Book(DefaultFileProvider p, string objectPath)
    {
        var fb = Exports(p, objectPath).First(e => (string?)e["Type"] == "PaperFlipbook")["Properties"]!;
        var frames = new List<string>(); var sprites = new Dictionary<string, string>();
        foreach (var k in (JArray?)fb["KeyFrames"] ?? new JArray())
        {
            var sp = (string)k["Sprite"]!["ObjectPath"]!;
            if (!sprites.TryGetValue(sp, out var tex))
            {
                var pr = Exports(p, sp).First(e => (string?)e["Type"] == "PaperSprite")["Properties"]!;
                var t = (string)(pr["BakedSourceTexture"] ?? pr["SourceTexture"])!["ObjectPath"]!;
                sprites[sp] = tex = t[..t.LastIndexOf('.')] + "." + t[(t.LastIndexOf('/') + 1)..t.LastIndexOf('.')];
            }
            for (int i = 0; i < ((int?)k["FrameRun"] ?? 1); i++) frames.Add(tex);
        }
        return ((double?)fb["FramesPerSecond"] ?? 15, frames);
    }
    static JArray Exports(DefaultFileProvider p, string objectPath)
    {
        var pkg = objectPath[..objectPath.LastIndexOf('.')];
        return JArray.FromObject(p.LoadPackage(Recipe.Package(pkg)).GetExports().ToList(), Newtonsoft.Json.JsonSerializer.Create(new Newtonsoft.Json.JsonSerializerSettings { ReferenceLoopHandling = Newtonsoft.Json.ReferenceLoopHandling.Ignore }));
    }

    /// <summary>A flipbook pair as a film; its last picture held for hold more frames.</summary>
    static void Draw(DefaultFileProvider p, string front, string back, int hold, string outPath)
    {
        var (fps, F) = Book(p, front); var (_, B) = Book(p, back);
        int n = Math.Max(F.Count, B.Count), count = (n > 1 ? n : StillFrames) + hold;
        var pics = new Dictionary<string, byte[]>(); var made = new Dictionary<(string?, string?), byte[]>();
        byte[] Pic(string t) { lock (pics) return pics.TryGetValue(t, out var q) ? q : pics[t] = Picture(p, t); }
        byte[] Frame(int i)
        {
            var k = (B.Count > 0 ? B[Math.Min(i, B.Count - 1)] : null, F.Count > 0 ? F[Math.Min(i, F.Count - 1)] : null);
            if (made.TryGetValue(k, out var f)) return f;
            f = new byte[W * H * 4]; for (int j = 0; j < W * H; j++) { f[4 * j] = Key[0]; f[4 * j + 1] = Key[1]; f[4 * j + 2] = Key[2]; f[4 * j + 3] = 255; }
            foreach (var t in new[] { k.Item1, k.Item2 }) if (t != null) Over(f, Pic(t));
            return made[k] = f;
        }
        if (Environment.GetEnvironmentVariable("FILMRGB") is { } dump) // development check: the frames before encoding
            using (var s = File.Create(Path.Combine(dump, Path.GetFileNameWithoutExtension(outPath) + ".rgba"))) for (int i = 0; i < count; i++) s.Write(Frame(i));
        Video.Encode(Frame, count, W, H, fps, outPath);
    }

    /// <summary>A drawing as RGBA at the film's size (scaled if it is not).</summary>
    static byte[] Picture(DefaultFileProvider p, string objectPath)
    {
        var t = p.LoadPackageObject<UTexture>(objectPath); var pd = t.PlatformData; var m = pd.Mips[0];
        var q = Bc.Decode(pd.PixelFormat, m.BulkData?.Data ?? throw new InvalidDataException($"{objectPath}: picture data missing"), m.SizeX, m.SizeY);
        return m.SizeX == W && m.SizeY == H ? q : Scale(q, m.SizeX, m.SizeY);
    }
    /// <summary>Bilinear scaling to W x H.</summary>
    static byte[] Scale(byte[] q, int w, int h)
    {
        var o = new byte[W * H * 4];
        Parallel.For(0, H, y =>
        {
            double sy = Math.Clamp((y + 0.5) * h / H - 0.5, 0, h - 1); int y0 = (int)sy, y1 = Math.Min(y0 + 1, h - 1); double fy = sy - y0;
            for (int x = 0; x < W; x++)
            {
                double sx = Math.Clamp((x + 0.5) * w / W - 0.5, 0, w - 1); int x0 = (int)sx, x1 = Math.Min(x0 + 1, w - 1); double fx = sx - x0;
                for (int c = 0; c < 4; c++)
                {
                    double a = q[(y0 * w + x0) * 4 + c] * (1 - fx) + q[(y0 * w + x1) * 4 + c] * fx, b = q[(y1 * w + x0) * 4 + c] * (1 - fx) + q[(y1 * w + x1) * 4 + c] * fx;
                    o[(y * W + x) * 4 + c] = (byte)Math.Round(a * (1 - fy) + b * fy);
                }
            }
        });
        return o;
    }
    /// <summary>src over dst (straight alpha, in the pictures' own sRGB values, as a compositor of PNGs does).</summary>
    static void Over(byte[] dst, byte[] src)
    {
        for (int i = 0; i < dst.Length; i += 4)
        {
            int a = src[i + 3]; if (a == 0) continue;
            for (int c = 0; c < 3; c++) dst[i + c] = (byte)((src[i + c] * a + dst[i + c] * (255 - a) + 127) / 255);
        }
    }
}
