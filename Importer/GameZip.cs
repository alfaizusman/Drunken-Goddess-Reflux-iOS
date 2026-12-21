// A game that came as a zip (for the Android app): takes out only what the importer reads, the Paks folder and the
// game's program, into a folder of its own. Nothing else in the zip is unpacked.
using System.IO.Compression;
namespace Reflux;
static class GameZip
{
    const string Paks = "/Content/Paks/", Exe = "-Win64-Shipping.exe";

    /// <summary>
    /// Unpacks into dest: dest/Paks/* and dest/game.exe. zip is a path, or "fd:N" for a file the app opened through Android's
    /// file picker. Returns null when done, else what is wrong, in plain words.
    /// </summary>
    public static string? Extract(string zip, string dest, Action<string> log)
    {
        using var file = zip.StartsWith("fd:") ? new FileStream(new Microsoft.Win32.SafeHandles.SafeFileHandle(int.Parse(zip[3..]), false), FileAccess.Read, 1 << 16) : File.OpenRead(zip);
        if (!file.CanSeek) return "That zip can't be read where it is. Copy it to this phone's own storage (for example Download) and choose it there.";
        ZipArchive z;
        try { z = new ZipArchive(file, ZipArchiveMode.Read); }
        catch (InvalidDataException) { return "That file isn't a complete zip. Was the download finished?"; }
        using var _ = z;
        var paks = z.Entries.Where(e => e.FullName.Replace('\\', '/').Contains(Paks, StringComparison.OrdinalIgnoreCase) && e.Name.Length > 0).ToList();
        var exe = z.Entries.FirstOrDefault(e => e.Name.EndsWith(Exe, StringComparison.OrdinalIgnoreCase) && e.FullName.Replace('\\', '/').Contains("/Binaries/Win64/", StringComparison.OrdinalIgnoreCase));
        if (paks.Count == 0 || !paks.Any(e => e.Name.EndsWith(".pak", StringComparison.OrdinalIgnoreCase))) return "That zip doesn't hold the game: its Content/Paks folder is missing.";
        if (exe == null) return "That zip doesn't hold the game's program (the one ending in -Win64-Shipping.exe).";
        // only the files right inside the Paks folder of the game (not other games' or mods' folders deeper down)
        var root = paks.Select(e => e.FullName.Replace('\\', '/')).Select(f => f[..(f.LastIndexOf(Paks, StringComparison.OrdinalIgnoreCase) + Paks.Length)]).GroupBy(f => f).OrderByDescending(g => g.Count()).First().Key;
        paks = paks.Where(e => { var f = e.FullName.Replace('\\', '/'); return f.StartsWith(root, StringComparison.Ordinal) && !f[root.Length..].Contains('/'); }).ToList();
        long all = paks.Sum(e => e.Length) + exe.Length;
        if (Directory.Exists(dest)) Directory.Delete(dest, true);
        Directory.CreateDirectory(Path.Combine(dest, "Paks"));
        Progress.Reset(1); Progress.Begin("unzip", (int)(all >> 20));
        log($"unpacking {paks.Count + 1} files ({all >> 20} MB) from the zip");
        foreach (var (e, to) in paks.Select(e => (e, Path.Combine(dest, "Paks", e.Name))).Append((exe, Path.Combine(dest, "game.exe"))))
        {
            using var src = e.Open(); using var dst = File.Create(to);
            var buf = new byte[1 << 20]; int n; long carry = 0;
            while ((n = src.Read(buf)) > 0) { dst.Write(buf, 0, n); carry += n; if (carry >= 1 << 20) { Progress.Tick((int)(carry >> 20)); carry &= (1 << 20) - 1; } }
        }
        return null;
    }
}
