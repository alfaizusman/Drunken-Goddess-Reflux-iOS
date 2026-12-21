// What a player runs: finds the game, reads its exe for the data layouts, writes the pack, and puts it where Reflux Player finds it
// (on this Mac, copied to an Android phone by USB, or into a folder to copy to an iPhone or iPad with Finder). Nothing is changed in the game's folder.
//   RefluxImporter [import] [--game <folder>] [--phone | --ios] [--small | --sharp] [--out <folder>] [--no-copy] [--no-update-check]
//   --ios: a phone pack (ASTC) for Reflux iOS, left in a folder (default: the Desktop) to copy into the app with Finder.
//   --small: 8x8 ASTC pictures instead of 6x6, about half the memory, for older phones with 2 to 4 GB (implies a phone pack).
//   --sharp: 4x4 ASTC pictures (full detail, as on the Mac), about twice the memory of 6x6, for strong iPhones and iPads (implies a phone pack).
using System.Diagnostics;
namespace Reflux;
static class Import
{
    const string Inner = "PUKEY_GODDESS_SHOT_TRICK";
    public const string PhoneApp = "com.refluxplayer.app";
    public static readonly string Version = typeof(Import).Assembly.GetName().Version?.ToString(3) ?? "0.0.0";

    public static int Run(string[] args)
    {
        string? Opt(string n) { int i = Array.IndexOf(args, n); return i >= 0 && i + 1 < args.Length ? args[i + 1] : null; }
        bool ios = args.Contains("--ios"), phone = ios || args.Contains("--phone") || args.Contains("--small") || args.Contains("--sharp");
        Tex.Small = args.Contains("--small"); Tex.Sharp = !Tex.Small && args.Contains("--sharp");
        Console.WriteLine($"Reflux Importer {Version}: makes the data pack for Reflux Player from your own copy of the game.");
        Console.WriteLine("Unofficial fan project. The game's assets are copyrighted by their owners; the pack is for your own use only: don't share it.\n");
        if (!args.Contains("--no-update-check")) Update.Check("Reflux Importer", Version);
        var game = Opt("--game") ?? Ask("Drag your game's folder here (or type its path), then press Enter: ");
        game = Root(game.Trim().Trim('"', '\'').Replace("\\ ", " "));
        if (game == null) { Console.WriteLine("That folder doesn't hold the game. Choose the folder it is installed in (the one with " + Inner + " inside)."); return 1; }
        var exe = Path.Combine(game, Inner, "Binaries/Win64", Inner + "-Win64-Shipping.exe");
        if (!File.Exists(exe)) { Console.WriteLine("The game's program is missing: " + exe); return 1; }
        if (!phone && !OperatingSystem.IsMacOS() && !args.Contains("--out")) phone = true; // on Windows the pack is for a phone

        if (phone && !Astc.Ok && !Ispc.Ok) { Console.WriteLine("Making a phone pack needs the picture encoder that comes with the importer (" + (OperatingSystem.IsWindows() ? "reflux_astc.dll" : "libreflux_astc.dylib") + ") next to RefluxImporter.dll. Unzip the whole download again."); return 1; }
        var tmp = Directory.CreateTempSubdirectory("reflux-"); var sw = Stopwatch.StartNew();
        try
        {
            var outDir = Opt("--out") ?? (ios ? IosHome() : phone ? Path.Combine(tmp.FullName, "Pack") : MacHome());
            Console.WriteLine($"Making the {(Tex.Small ? "small " : Tex.Sharp ? "sharp " : "")}pack for {(ios ? "an iPhone or iPad" : phone ? "a phone" : "this Mac")} ...");
            int failures = MakePack(Path.Combine(game, Inner, "Content/Paks"), exe, outDir, phone ? Target.Phone : Target.Mac, s => Console.WriteLine("  " + s));
            if (failures != 0) { Console.WriteLine($"\n{Math.Max(failures, 1)} parts failed: the pack was not finished. Is the game complete and up to date?"); return 1; }
            Console.WriteLine($"\nPack made in {sw.Elapsed.TotalMinutes:F1} min: {outDir}");
            if (ios) { ToIos(outDir); return 0; }
            if (phone && !args.Contains("--no-copy")) return ToPhone(outDir) ? 0 : 1;
            if (!phone) Console.WriteLine("Start Reflux Player (or press Check again in it).");
            return 0;
        }
        finally { if (Opt("--out") != null || !phone || ios) try { tmp.Delete(true); } catch { } }
    }

    /// <summary>
    /// Makes the pack in outDir from the game's Paks folder and program (exe): first in outDir.new, which replaces outDir only
    /// when every part was made. Returns the number of failed parts (0: done). Used by the importer and by the Android app.
    /// </summary>
    public static int MakePack(string paks, string exe, string outDir, Target target, Action<string> log, ISet<string>? parts = null)
    {
        var work = outDir + ".new"; var tmp = outDir + ".tmp";
        foreach (var d in new[] { work, tmp }) if (Directory.Exists(d)) Directory.Delete(d, true);
        Directory.CreateDirectory(tmp);
        try
        {
            log("reading the game's program for its data layouts");
            parts ??= new HashSet<string>();
            Progress.Reset(parts.Count == 0 ? 9 : 1 + parts.Count + (parts.Contains("films") ? 3 : 0)); Progress.Begin("layouts", 1);
            var usmap = Path.Combine(tmp, "game.usmap"); File.WriteAllBytes(usmap, new Mappings(File.ReadAllBytes(exe)).ToUsmap());
            var p = Game.OpenPaks(paks, usmap); int failures = 0; Progress.Tick();
            Pack.Build(p, "recipes.json", work, target, parts, s => { if (s.StartsWith("FAILED")) Interlocked.Increment(ref failures); log(s); });
            if (parts.Count > 0) return failures; // a partial pack (testing) stays in outDir.new
            if (failures > 0 || !File.Exists(Path.Combine(work, "manifest.json"))) return Math.Max(failures, 1);
            if (Directory.Exists(outDir)) Directory.Delete(outDir, true);
            Directory.Move(work, outDir);
            return 0;
        }
        finally { try { Directory.Delete(tmp, true); } catch { } }
    }

    /// <summary>Where Reflux Player on a Mac looks for its pack.</summary>
    public static string MacHome() => Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), "Library/Application Support/Reflux Player/Pack");

    /// <summary>Where an iOS pack is left by default: a folder on the Desktop, to copy into the app with Finder.</summary>
    static string IosHome() => Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory), "Reflux iOS Pack", "Pack");

    /// <summary>Tells how to copy an iOS pack into Reflux iOS: the app shares its Documents folder, and it looks for Documents/Pack.</summary>
    static void ToIos(string pack)
    {
        Console.WriteLine($"""

            To put it on your iPhone or iPad:
              1. Connect the device to this Mac by cable and open it in Finder (in the sidebar).
              2. Open the Files tab and find Reflux iOS.
              3. Drag the folder "Pack" from {Path.GetDirectoryName(pack)} onto Reflux iOS.
              4. Wait until the copy has finished, then start Reflux iOS.
            """);
    }

    static string Ask(string q) { Console.Write(q); return Console.ReadLine() ?? ""; }
    /// <summary>The game's install folder, from that folder, one above it, or any folder inside it.</summary>
    static string? Root(string f)
    {
        for (var d = new DirectoryInfo(f); d != null; d = d.Parent)
            if (Directory.Exists(Path.Combine(d.FullName, Inner, "Content/Paks"))) return d.FullName;
        return Directory.Exists(f) ? Directory.GetDirectories(f).FirstOrDefault(s => Directory.Exists(Path.Combine(s, Inner, "Content/Paks"))) : null;
    }

    /// <summary>Copies the pack into Reflux Player's own folder on a phone connected by USB (with USB debugging on), using adb.</summary>
    static bool ToPhone(string pack)
    {
        var adb = Adb();
        if (adb == null) { Console.WriteLine($"\nTo copy it to your phone, install Android's platform tools (adb), turn on USB debugging, then run:\n  adb push \"{pack}/.\" /sdcard/Android/data/{PhoneApp}/files/Pack/"); return false; }
        Console.WriteLine("\nWaiting for the phone (connect it by USB, with USB debugging on, and allow this computer) ...");
        if (Exec(adb, "wait-for-device") != 0) return false;
        var dest = $"/sdcard/Android/data/{PhoneApp}/files/Pack";
        Exec(adb, $"shell rm -rf \"{dest}\"");
        // newer Android lets adb push files there but not make folders inside another app's folder: the shell makes them first
        var dirs = new[] { dest }.Concat(Directory.GetDirectories(pack, "*", SearchOption.AllDirectories).Select(d => dest + "/" + Path.GetRelativePath(pack, d).Replace('\\', '/'))).ToList();
        foreach (var chunk in dirs.Chunk(40)) if (Exec(adb, "shell mkdir -p " + string.Join(" ", chunk.Select(d => $"\"{d}\""))) != 0) { Console.WriteLine("Could not make the folders on the phone."); return false; }
        Console.WriteLine("Copying ..."); if (Exec(adb, $"push \"{pack}/.\" \"{dest}/\"") != 0) { Console.WriteLine("The copy failed."); return false; }
        // what adb writes belongs to its own user, which the app may not read: open it up (the folder is the app's own)
        if (Exec(adb, $"shell chmod -R a+rwX \"{dest}\"") != 0) { Console.WriteLine("Could not make the pack readable for the app."); return false; }
        Console.WriteLine("Done. Start Reflux Player on the phone."); return true;
    }
    static string? Adb()
    {
        var name = OperatingSystem.IsWindows() ? "adb.exe" : "adb";
        var dirs = (Environment.GetEnvironmentVariable("PATH") ?? "").Split(Path.PathSeparator).ToList();
        foreach (var v in new[] { "ANDROID_HOME", "ANDROID_SDK_ROOT" }) if (Environment.GetEnvironmentVariable(v) is { } s) dirs.Add(Path.Combine(s, "platform-tools"));
        dirs.Add(Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), OperatingSystem.IsMacOS() ? "Library/Android/sdk/platform-tools" : "AppData/Local/Android/Sdk/platform-tools"));
        dirs.Add(AppContext.BaseDirectory);
        return dirs.Select(d => Path.Combine(d, name)).FirstOrDefault(File.Exists);
    }
    static int Exec(string f, string a) { using var p = Process.Start(new ProcessStartInfo(f, a) { UseShellExecute = false })!; p.WaitForExit(); return p.ExitCode; }
}

/// <summary>Tells the player when the project page has a newer release (a link only; nothing is downloaded).</summary>
static class Update
{
    public static void Check(string what, string mine)
    {
        try
        {
            using var h = new HttpClient { Timeout = TimeSpan.FromSeconds(5) };
            h.DefaultRequestHeaders.UserAgent.ParseAdd("RefluxImporter"); h.DefaultRequestHeaders.Accept.ParseAdd("application/vnd.github+json");
            var j = Newtonsoft.Json.Linq.JObject.Parse(h.GetStringAsync("https://api.github.com/repos/Hector6729/reflux-player/releases/latest").Result);
            var tag = ((string?)j["tag_name"] ?? "").TrimStart('v');
            if (Version.TryParse(tag, out var t) && Version.TryParse(mine, out var m) && t > m) Console.WriteLine($"{what} {tag} is out (you have {mine}): {j["html_url"]}\n");
        }
        catch { } // offline or no release yet
    }
}
