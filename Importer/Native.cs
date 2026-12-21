// The importer as a library inside Reflux Player (a NativeAOT shared library: libRefluxImporter.so on Android, .dylib on a Mac).
//   reflux_set_video(begin, push, end, shrink): the app's video functions (Android's codecs), see Video.cs
//   reflux_import(paks, exe, outDir, parts, log): makes the pack for this device (a Mac or a phone) in outDir (UTF-8 paths; parts "" for all, or e.g.
//       "tex,snd" for testing); log gets each line. Returns 0 when the pack is done, else the number of failed parts (or -1).
//   reflux_unzip_game(zip, dest, log): for a game that came as a zip, unpacks dest/Paks/* and dest/game.exe. Returns 0, or
//       1 with the reason in plain words sent to log as "PROBLEM: ...", or -1 when the zip can't be read.
//   reflux_progress(step, stepLen, done, total, index, steps): how far the current run is (step's name as UTF-8).
using System.Runtime.InteropServices;
using System.Text;
namespace Reflux;
static unsafe class Native
{
    [UnmanagedCallersOnly(EntryPoint = "reflux_set_video")]
    static void SetVideo(delegate* unmanaged<byte*, int, int, double, nint> begin, delegate* unmanaged<nint, byte*, int, int, int> push,
                         delegate* unmanaged<nint, int> end, delegate* unmanaged<byte*, byte*, int, int> shrink)
    { Video.HostBegin = begin; Video.HostPush = push; Video.HostEnd = end; Video.HostShrink = shrink; }

    [UnmanagedCallersOnly(EntryPoint = "reflux_import")]
    static int Run(byte* paks, byte* exe, byte* outDir, byte* parts, delegate* unmanaged<byte*, void> log)
    {
        void Log(string s) { if (log == null) return; fixed (byte* p = Encoding.UTF8.GetBytes(s + "\0")) log(p); }
        try
        {
            MeshLods.Register();
#if AOT_ROOTS
            AotRoots.Keep(log == (delegate* unmanaged<byte*, void>)1);
#endif
            var only = (Marshal.PtrToStringUTF8((nint)parts) ?? "").Split(',', StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries).ToHashSet();
            return Import.MakePack(Marshal.PtrToStringUTF8((nint)paks)!, Marshal.PtrToStringUTF8((nint)exe)!, Marshal.PtrToStringUTF8((nint)outDir)!, OperatingSystem.IsMacOS() ? Target.Mac : Target.Phone, Log, only);
        }
        catch (Exception e) { Log($"FAILED: {e.GetType().Name}: {e.Message}"); return -1; }
    }

    [UnmanagedCallersOnly(EntryPoint = "reflux_unzip_game")]
    static int Unzip(byte* zip, byte* dest, delegate* unmanaged<byte*, void> log)
    {
        void Log(string s) { if (log == null) return; fixed (byte* p = Encoding.UTF8.GetBytes(s + "\0")) log(p); }
        try
        {
            var why = GameZip.Extract(Marshal.PtrToStringUTF8((nint)zip)!, Marshal.PtrToStringUTF8((nint)dest)!, Log);
            if (why == null) return 0;
            Log("PROBLEM: " + why); return 1;
        }
        catch (Exception e) { Log($"FAILED: {e.GetType().Name}: {e.Message}"); return -1; }
    }

    [UnmanagedCallersOnly(EntryPoint = "reflux_progress")]
    static void Now(byte* step, int stepLen, int* done, int* total, int* index, int* steps)
    {
        var (s, d, t, i) = Progress.Now();
        var b = Encoding.UTF8.GetBytes(s); int n = Math.Min(b.Length, stepLen - 1);
        if (step != null && stepLen > 0) { for (int k = 0; k < n; k++) step[k] = b[k]; step[Math.Max(n, 0)] = 0; }
        if (done != null) *done = d; if (total != null) *total = t; if (index != null) *index = i; if (steps != null) *steps = Progress.Steps;
    }
}
