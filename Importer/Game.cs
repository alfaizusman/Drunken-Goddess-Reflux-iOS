// Opening the game's package files with CUE4Parse (used by the importer and by the Android library).
using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Versions;
using CUE4Parse.UE4.Objects.Core.Misc;
using CUE4Parse.Encryption.Aes;
namespace Reflux;

static class Game
{
    public static DefaultFileProvider Open(string game, string usmap) => OpenPaks(Path.Combine(game, "PUKEY_GODDESS_SHOT_TRICK/Content/Paks"), usmap);
    public static DefaultFileProvider OpenPaks(string paks, string usmap)
    {
        var v = new VersionContainer(Enum.Parse<EGame>(Environment.GetEnvironmentVariable("UEVER") ?? "GAME_UE5_6"));
        foreach (var o in (Environment.GetEnvironmentVariable("UEOPTS") ?? "").Split(',', StringSplitOptions.RemoveEmptyEntries)) { var kv = o.Split('='); v.Options[kv[0]] = kv[1] == "1"; }
        var p = new DefaultFileProvider(paks, SearchOption.TopDirectoryOnly, v, StringComparer.OrdinalIgnoreCase);
        p.MappingsContainer = new CUE4Parse.MappingsProvider.Usmap.FileUsmapTypeMappingsProvider(usmap);
        p.Initialize(); p.SubmitKey(new FGuid(), new FAesKey(new byte[32])); p.Mount(); return p;
    }
}

sealed class ConsoleSink : Serilog.Core.ILogEventSink
{
    public void Emit(Serilog.Events.LogEvent e) { Console.WriteLine($"[{e.Level}] {e.RenderMessage()} {e.Exception?.GetType().Name} {e.Exception?.Message}\n{e.Exception?.StackTrace}"); }
}
