// ARM's astc-encoder (Apache-2.0; built from ../native by native/build.sh) for the phone pack's pictures.
// The library sits next to the importer (libreflux_astc.dylib on a Mac) or, on Android, in the app's own libraries.
using System.Runtime.InteropServices;
namespace Reflux;
static unsafe class Astc
{
    const string Lib = "reflux_astc";
    [DllImport(Lib)] static extern int reflux_astc_encode(byte* rgba, int w, int h, int b, int alpha, byte* outp, long outLen);

    static Astc()
    {
        NativeLibrary.SetDllImportResolver(typeof(Astc).Assembly, (name, asm, path) =>
            name == Lib && Find() is { } f ? NativeLibrary.Load(f) : name == "ispc_texcomp" ? Ispc.Resolve() : IntPtr.Zero);
    }
    internal static void Touch() { } // runs the static constructor (the resolver)
    /// <summary>Whether the encoder is there (ASTC_NONE=1 acts as if not, for testing).</summary>
    public static bool Ok => ok ??= Environment.GetEnvironmentVariable("ASTC_NONE") != "1" && (OperatingSystem.IsAndroid() || Find() != null);
    static bool? ok;
    static string? Find() => OperatingSystem.IsAndroid() ? (Environment.GetEnvironmentVariable("REFLUX_ASTC") is { Length: > 0 } a && File.Exists(a) ? a : "libreflux_astc.so")
        : new[] { Path.Combine(AppContext.BaseDirectory, OperatingSystem.IsWindows() ? "reflux_astc.dll" : OperatingSystem.IsMacOS() ? "libreflux_astc.dylib" : "libreflux_astc.so"),
                  Environment.GetEnvironmentVariable("REFLUX_ASTC") ?? "" }.FirstOrDefault(f => f != "" && File.Exists(f));

    /// <summary>RGBA8 (w*h*4) -> ASTC b x b blocks (16 bytes each, rows of blocks); edges are handled by the encoder.</summary>
    public static byte[] Encode(byte[] rgba, int w, int h, int b, bool alpha)
    {
        var o = new byte[(long)((w + b - 1) / b) * ((h + b - 1) / b) * 16];
        fixed (byte* s = rgba, d = o) { int e = reflux_astc_encode(s, w, h, b, alpha ? 1 : 0, d, o.Length); if (e != 0) throw new InvalidOperationException($"ASTC encoder error {e}"); }
        return o;
    }
}
