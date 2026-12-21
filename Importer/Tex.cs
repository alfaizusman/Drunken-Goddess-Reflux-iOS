// Pictures: the original's cooked picture data -> the pack's .dgt files.
//   .dgt = 'DGT1', u32 format, u32 width, u32 height, u32 mip count, then per mip: u32 byte count + data (blocks in rows).
//   Mac: the original's own blocks are copied unchanged (BC1/BC3/BC5/BC7, plain pixels); only combined pictures are encoded.
//   Phone: everything is decoded and encoded as ASTC (4x4 for normal maps, 6x6 otherwise), which phones can show.
//   Small phone pack (--small, for older phones with little memory): 8x8 instead of 6x6, about half the memory; normal maps stay 4x4.
using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Assets.Exports.Texture;
namespace Reflux;

public enum Target { Mac, Phone }
static class Tex
{
    public enum F : uint { BGRA8 = 0, BC7 = 1, BC5 = 2, A4 = 3, A6 = 4, A8 = 5, BC1 = 6, BC3 = 7, G8 = 8, RGBA16F = 9, BC4 = 10 }
    sealed record Src(string Fmt, int W, int H, int Slices, List<byte[]> Mips);
    sealed record Out(F Fmt, int W, int H, List<byte[]> Mips);
    /// <summary>RGBA8 levels -> BC7 (Mac) or ASTC (phone: ARM's encoder, or Intel's if ARM's is missing). Without Intel's library a Mac pack keeps them uncompressed (BGRA8): bigger, same picture.</summary>
    /// <summary>Phone pack with 8x8 ASTC blocks in place of 6x6 (Import --small).</summary>
    public static bool Small, Sharp; // Sharp (--sharp): colour pictures in 4x4 blocks too, as on the Mac (for strong iPhones and iPads; about twice the texture memory)
    /// <summary>The ASTC block size of a phone pack's colour pictures.</summary>
    static int Colour => Small ? 8 : Sharp ? 4 : 6;
    static Out Enc(List<byte[]> levels, int W, int H, int b, bool astc, bool alpha)
    {
        if (astc) return new Out(b == 4 ? F.A4 : b == 8 ? F.A8 : F.A6, W, H, levels.Select((q, i) => Astc.Ok ? Astc.Encode(q, Mip(W, i), Mip(H, i), b, alpha) : Ispc.Encode(q, Mip(W, i), Mip(H, i), b, true, alpha)).ToList());
        if (Ispc.Ok) return new Out(F.BC7, W, H, levels.Select((q, i) => Ispc.Encode(q, Mip(W, i), Mip(H, i), b, false, alpha)).ToList());
        return new Out(F.BGRA8, W, H, levels.Select(q => { var o = (byte[])q.Clone(); for (int i = 0; i < o.Length; i += 4) (o[i], o[i + 2]) = (o[i + 2], o[i]); return o; }).ToList());
    }

    static Src Read(DefaultFileProvider p, string game)
    {
        var t = p.LoadPackageObject<UTexture>(Recipe.Package(game)[..^7] + "." + game.Split('/')[^1]); var pd = t.PlatformData;
        var mips = pd.Mips.Select(m => m.BulkData?.Data ?? throw new InvalidDataException($"{game}: picture data missing")).ToList();
        return new Src(pd.PixelFormat, pd.SizeX, pd.SizeY, Math.Max(1, pd.GetNumSlices()), mips);
    }
    static F Code(string fmt) => fmt switch
    {
        "PF_DXT1" => F.BC1, "PF_DXT5" => F.BC3, "PF_BC5" => F.BC5, "PF_BC7" => F.BC7, "PF_BC4" => F.BC4,
        "PF_B8G8R8A8" => F.BGRA8, "PF_G8" => F.G8, "PF_FloatRGBA" => F.RGBA16F, _ => throw new NotSupportedException(fmt),
    };
    static int Mip(int s, int m) => Math.Max(1, s >> m);

    public static byte[] Make(DefaultFileProvider p, Recipe r, string kind, Target target)
    {
        Out o = r.Op switch
        {
            "tex" => Plain(Read(p, r.Src()), 0, kind, target),
            "slice" => Plain(Read(p, r.Src()), (int)r.Args[1]!, kind, target),
            "atlas" => Atlas(Read(p, r.Src()), (int)r.Args[1]!, target),
            "alpha" => Alpha(Read(p, r.Src())),
            "orm" => Orm(p, r, target),
            _ => throw new NotSupportedException(r.Op),
        };
        o = Aligned(o);
        using var ms = new MemoryStream(); var w = new BinaryWriter(ms);
        w.Write("DGT1"u8); w.Write((uint)o.Fmt); w.Write(o.W); w.Write(o.H); w.Write(o.Mips.Count);
        foreach (var m in o.Mips) { w.Write(m.Length); w.Write(m); }
        return ms.ToArray();
    }

    /// <summary>Unreal sets up a block-compressed picture only when its size is a whole number of blocks. The blocks along the edge
    /// already hold the padding, so the size is rounded up; smaller mips whose block count would then differ are left out.</summary>
    static Out Aligned(Out o)
    {
        var (b, bytes) = o.Fmt switch { F.BC1 or F.BC4 => (4, 8), F.BC7 or F.BC5 or F.BC3 or F.A4 => (4, 16), F.A6 => (6, 16), F.A8 => (8, 16), _ => (0, 0) };
        if (b == 0 || (o.W % b == 0 && o.H % b == 0)) return o;
        int W = (o.W + b - 1) / b * b, H = (o.H + b - 1) / b * b; var keep = new List<byte[]>();
        for (int m = 0; m < o.Mips.Count; m++)
        {
            int Blocks(int s) => (Mip(s, m) + b - 1) / b;
            if (Blocks(W) * Blocks(H) * bytes != o.Mips[m].Length) break;
            keep.Add(o.Mips[m]);
        }
        return o with { W = W, H = H, Mips = keep };
    }

    /// <summary>One picture (or one slice of a picture array), all its mips.</summary>
    static Out Plain(Src s, int slice, string kind, Target target)
    {
        var mips = s.Mips.Select(m => { int n = m.Length / s.Slices; return m.AsSpan(slice * n, n).ToArray(); }).ToList();
        var f = Code(s.Fmt);
        bool keep = f is F.G8 or F.RGBA16F || (f == F.BGRA8 && kind == "raw");
        if (kind != "key" && (keep || (target == Target.Mac && f != F.BGRA8))) return new Out(f, s.W, s.H, mips); // the original's own data
        // re-encode: plain pixels on the Mac (BC7), everything on phones (ASTC)
        bool astc = target == Target.Phone, normal = kind == "n" || f == F.BC5; int b = !astc ? 4 : normal ? 4 : Colour;
        var px = mips.Select((m, i) => Bc.Decode(s.Fmt, m, Mip(s.W, i), Mip(s.H, i))).ToList();
        if (f == F.BC5) foreach (var q in px) NormalZ(q);
        if (kind == "key") foreach (var q in px) Key(q);
        bool alpha = !normal && px.Any(q => HasAlpha(q));
        return Enc(px, s.W, s.H, b, astc, alpha);
    }
    /// <summary>The player's hands are stored over a green screen that the original's material keys out while drawing; this app's
    /// pictures carry the transparency themselves. Alpha grows with the distance from pure green (like ffmpeg's colorkey, with
    /// similarity .0712 and blend .457, which match the hand pictures this project made before), and green is taken out of the edges.</summary>
    static void Key(byte[] q)
    {
        const double Sim = .0712, Blend = .457, Norm = 255 * 1.7320508075688772;
        for (int i = 0; i < q.Length; i += 4)
        {
            int r = q[i], g = q[i + 1], b = q[i + 2];
            double d = Math.Sqrt(r * r + (g - 255) * (g - 255) + b * b) / Norm, a = Math.Clamp((d - Sim) / Blend, 0, 1);
            if (a <= 0) { q[i] = q[i + 1] = q[i + 2] = q[i + 3] = 0; continue; }
            if (a < 1) q[i + 1] = (byte)Math.Min(g, Math.Max(r, b)); // no green fringe where the hand meets the screen
            q[i + 3] = (byte)Math.Round(a * 255);
        }
    }
    static bool HasAlpha(byte[] q) { for (int i = 3; i < q.Length; i += 4) if (q[i] != 255) return true; return false; }
    /// <summary>BC5 keeps X and Y only: Z is worked out again for formats that store it.</summary>
    static void NormalZ(byte[] q)
    {
        for (int i = 0; i < q.Length; i += 4)
        {
            double x = q[i] / 127.5 - 1, y = q[i + 1] / 127.5 - 1, z = Math.Sqrt(Math.Max(0, 1 - x * x - y * y));
            q[i + 2] = (byte)Math.Round((z + 1) * 127.5);
        }
    }

    /// <summary>The slices of a picture array side by side, cols to a row (top mip only).</summary>
    static Out Atlas(Src s, int cols, Target target)
    {
        int rows = (s.Slices + cols - 1) / cols, W = s.W * cols, H = s.H * rows; var f = Code(s.Fmt);
        if (target == Target.Mac && f is F.BC1 or F.BC3 or F.BC5 or F.BC7 && s.W % 4 == 0 && s.H % 4 == 0)
        {
            int bs = f == F.BC1 ? 8 : 16, sbw = s.W / 4, sbh = s.H / 4, n = sbw * sbh * bs; var o = new byte[cols * sbw * rows * sbh * bs];
            for (int k = 0; k < s.Slices; k++) for (int y = 0; y < sbh; y++)
                Buffer.BlockCopy(s.Mips[0], k * n + y * sbw * bs, o, (((k / cols) * sbh + y) * cols * sbw + (k % cols) * sbw) * bs, sbw * bs);
            return new Out(f, W, H, new() { o });
        }
        var px = new byte[W * H * 4]; int sn = s.Mips[0].Length / s.Slices;
        for (int k = 0; k < s.Slices; k++)
        {
            var q = Bc.Decode(s.Fmt, s.Mips[0].AsSpan(k * sn, sn).ToArray(), s.W, s.H);
            for (int y = 0; y < s.H; y++) Buffer.BlockCopy(q, y * s.W * 4, px, (((k / cols) * s.H + y) * W + (k % cols) * s.W) * 4, s.W * 4);
        }
        return Enc(new() { px }, W, H, target == Target.Mac ? 4 : Colour, target == Target.Phone, false);
    }

    /// <summary>A picture's alpha as a grey picture (top mip only, kept uncompressed).</summary>
    static Out Alpha(Src s)
    {
        var q = Bc.Decode(s.Fmt, s.Mips[0], s.W, s.H); var o = new byte[s.W * s.H * 4];
        for (int i = 0; i < s.W * s.H; i++) { byte a = q[4 * i + 3]; o[4 * i] = o[4 * i + 1] = o[4 * i + 2] = a; o[4 * i + 3] = 255; }
        return new Out(F.BGRA8, s.W, s.H, new() { o });
    }

    /// <summary>Shade (R), roughness (G) and metal (B, or none) pictures in one, with mips.</summary>
    static Out Orm(DefaultFileProvider p, Recipe r, Target target)
    {
        var parts = Enumerable.Range(0, 3).Select(i => r.Args[i].Type == Newtonsoft.Json.Linq.JTokenType.String ? Read(p, (string)r.Args[i]!) : null).ToArray();
        var g = parts[1]!; int W = g.W, H = g.H; var px = new byte[W * H * 4];
        for (int c = 0; c < 3; c++)
        {
            var s = parts[c]; if (s == null) continue;
            int m = 0; while (Mip(s.W, m) > W && m + 1 < s.Mips.Count) m++; // the same size as the roughness picture
            int sw = Mip(s.W, m), sh = Mip(s.H, m); var q = Bc.Decode(s.Fmt, s.Mips[m], sw, sh);
            for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) px[(y * W + x) * 4 + c] = q[((y * sh / H) * sw + x * sw / W) * 4];
        }
        for (int i = 3; i < px.Length; i += 4) px[i] = 255;
        var levels = new List<byte[]> { px }; int w = W, h = H;
        while ((w > 1 || h > 1) && (W & (W - 1)) == 0 && (H & (H - 1)) == 0) { var (n, nw, nh) = Half(levels[^1], w, h); levels.Add(n); w = nw; h = nh; }
        bool astc = target == Target.Phone; int b = astc ? Colour : 4;
        return Enc(levels, W, H, b, astc, false);
    }
    /// <summary>2x2 average (linear data).</summary>
    static (byte[], int, int) Half(byte[] q, int w, int h)
    {
        int nw = Math.Max(1, w / 2), nh = Math.Max(1, h / 2); var o = new byte[nw * nh * 4];
        for (int y = 0; y < nh; y++) for (int x = 0; x < nw; x++) for (int c = 0; c < 4; c++)
        {
            int x0 = Math.Min(2 * x, w - 1), x1 = Math.Min(2 * x + 1, w - 1), y0 = Math.Min(2 * y, h - 1), y1 = Math.Min(2 * y + 1, h - 1);
            o[(y * nw + x) * 4 + c] = (byte)((q[(y0 * w + x0) * 4 + c] + q[(y0 * w + x1) * 4 + c] + q[(y1 * w + x0) * 4 + c] + q[(y1 * w + x1) * 4 + c] + 2) / 4);
        }
        return (o, nw, nh);
    }

    /// <summary>Development check: decode mip 0 of an original picture to raw RGBA, and its blocks, to compare with a reference decoder.</summary>
    public static void Dump(DefaultFileProvider p, string game, string outPrefix)
    {
        var s = Read(p, game); File.WriteAllBytes(outPrefix + ".blocks", s.Mips[0]); File.WriteAllBytes(outPrefix + ".rgba", Bc.Decode(s.Fmt, s.Mips[0], s.W, s.H));
        Console.WriteLine($"{s.Fmt} {s.W} {s.H} slices {s.Slices}");
    }
}
