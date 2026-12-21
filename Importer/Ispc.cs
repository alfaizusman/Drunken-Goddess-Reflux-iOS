// Intel's ISPC Texture Compressor (MIT licence): BC7 for the Mac pack's re-encoded pictures, ASTC for phones.
using System.Runtime.InteropServices;
namespace Reflux;
static unsafe class Ispc
{
    [StructLayout(LayoutKind.Sequential)] struct Surface { public byte* Ptr; public int Width, Height, Stride; }
    [StructLayout(LayoutKind.Sequential)] struct Bc7Settings { public fixed byte ModeSelection[4]; public fixed int RefineIterations[8]; public byte SkipMode2; public int Fast1, Fast3, Fast7, Mode45Channel0, RefineChannel, Channels; }
    [StructLayout(LayoutKind.Sequential)] struct AstcSettings { public int BlockWidth, BlockHeight, Channels, FastSkipTreshold, RefineIterations; }
    const string Lib = "ispc_texcomp";
    [DllImport(Lib)] static extern void GetProfile_basic(Bc7Settings* s);
    [DllImport(Lib)] static extern void GetProfile_alpha_basic(Bc7Settings* s);
    [DllImport(Lib)] static extern void GetProfile_astc_fast(AstcSettings* s, int w, int h);
    [DllImport(Lib)] static extern void GetProfile_astc_alpha_fast(AstcSettings* s, int w, int h);
    [DllImport(Lib)] static extern void CompressBlocksBC7(Surface* src, byte* dst, Bc7Settings* s);
    [DllImport(Lib)] static extern void CompressBlocksASTC(Surface* src, byte* dst, AstcSettings* s);

    static Ispc() => Astc.Touch(); // the assembly has one library resolver, in Astc; it loads Intel's library too
    // finds Intel's library for that resolver
    internal static IntPtr Resolve() => Find() is { } f ? NativeLibrary.Load(f) : IntPtr.Zero;

    /// <summary>Whether the library was found (ISPC_NONE=1 acts as if not, for testing).</summary>
    public static bool Ok => ok ??= Environment.GetEnvironmentVariable("ISPC_NONE") != "1" && Find() != null;
    static bool? ok;
    static string? Find() => new[] { Path.Combine(AppContext.BaseDirectory, OperatingSystem.IsWindows() ? "ispc_texcomp.dll" : "libispc_texcomp.dylib"), Environment.GetEnvironmentVariable("ISPC_TEXCOMP") ?? "",
                                     "/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/ThirdParty/Intel/ISPCTexComp/Mac64-Release/libispc_texcomp.dylib" }.FirstOrDefault(f => f != "" && File.Exists(f));

    /// <summary>RGBA8 (w*h*4) -> blocks. b = block size (4 for BC7). Small or odd sizes are padded from the edge to whole blocks.</summary>
    public static byte[] Encode(byte[] rgba, int w, int h, int b, bool astc, bool alpha)
    {
        int bw = (w + b - 1) / b, bh = (h + b - 1) / b, pw = bw * b, ph = bh * b;
        var src = rgba;
        if (pw != w || ph != h)
        {
            src = new byte[pw * ph * 4];
            for (int y = 0; y < ph; y++) Buffer.BlockCopy(rgba, Math.Min(y, h - 1) * w * 4, src, y * pw * 4, w * 4);
            for (int y = 0; y < ph; y++) for (int x = w; x < pw; x++) Buffer.BlockCopy(src, (y * pw + w - 1) * 4, src, (y * pw + x) * 4, 4);
        }
        var o = new byte[bw * bh * 16];
        // in bands of block rows, on all cores
        int band = Math.Max(1, 64 / b);
        Parallel.For(0, (bh + band - 1) / band, k =>
        {
            int y0 = k * band, n = Math.Min(band, bh - y0);
            fixed (byte* s = src, d = o)
            {
                var sf = new Surface { Ptr = s + (long)y0 * b * pw * 4, Width = pw, Height = n * b, Stride = pw * 4 };
                byte* dst = d + (long)y0 * bw * 16;
                if (astc) { AstcSettings st; if (alpha) GetProfile_astc_alpha_fast(&st, b, b); else GetProfile_astc_fast(&st, b, b); CompressBlocksASTC(&sf, dst, &st); }
                else { Bc7Settings st; if (alpha) GetProfile_alpha_basic(&st); else GetProfile_basic(&st); CompressBlocksBC7(&sf, dst, &st); }
            }
        });
        return o;
    }
}
