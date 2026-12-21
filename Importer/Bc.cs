// Block-compressed picture decoders (BC1, BC3, BC4, BC5, BC7) to RGBA8, for the pictures that must be re-encoded or combined.
using System.Buffers.Binary;
namespace Reflux;

static partial class Bc
{
    /// <summary>Decodes a whole mip (blocks in rows) of the given Unreal pixel format into RGBA8, w*h*4 bytes.</summary>
    public static byte[] Decode(string fmt, byte[] src, int w, int h)
    {
        var o = new byte[w * h * 4];
        if (fmt is "PF_B8G8R8A8") { for (int i = 0; i < w * h; i++) { o[4 * i] = src[4 * i + 2]; o[4 * i + 1] = src[4 * i + 1]; o[4 * i + 2] = src[4 * i]; o[4 * i + 3] = src[4 * i + 3]; } return o; }
        if (fmt is "PF_G8") { for (int i = 0; i < w * h; i++) { o[4 * i] = o[4 * i + 1] = o[4 * i + 2] = src[i]; o[4 * i + 3] = 255; } return o; }
        int bs = fmt is "PF_DXT1" or "PF_BC4" ? 8 : 16, bw = (w + 3) / 4, bh = (h + 3) / 4;
        Parallel.For(0, bh, by =>
        {
            Span<byte> px = stackalloc byte[64];
            for (int bx = 0; bx < bw; bx++)
            {
                var b = src.AsSpan((by * bw + bx) * bs, bs);
                switch (fmt)
                {
                    case "PF_DXT1": Color(b, px, true); break;
                    case "PF_DXT5": Color(b[8..], px, false); Single(b, px, 3); break;
                    case "PF_BC4": Single(b, px, 0); for (int i = 0; i < 16; i++) { px[4 * i + 1] = px[4 * i + 2] = px[4 * i]; px[4 * i + 3] = 255; } break;
                    case "PF_BC5": Single(b, px, 0); Single(b[8..], px, 1); for (int i = 0; i < 16; i++) { px[4 * i + 2] = 0; px[4 * i + 3] = 255; } break;
                    case "PF_BC7": Bc7(b, px); break;
                    default: throw new NotSupportedException(fmt);
                }
                for (int y = 0; y < 4 && by * 4 + y < h; y++) for (int x = 0; x < 4 && bx * 4 + x < w; x++)
                    px.Slice((y * 4 + x) * 4, 4).CopyTo(o.AsSpan(((by * 4 + y) * w + bx * 4 + x) * 4));
            }
        });
        return o;
    }

    static void Color(ReadOnlySpan<byte> b, Span<byte> px, bool bc1)
    {
        int c0 = BinaryPrimitives.ReadUInt16LittleEndian(b), c1 = BinaryPrimitives.ReadUInt16LittleEndian(b[2..]); uint idx = BinaryPrimitives.ReadUInt32LittleEndian(b[4..]);
        Span<int> p = stackalloc int[16];
        foreach (var (c, k) in new[] { (c0, 0), (c1, 1) }) { p[k * 4] = (c >> 11 & 31) * 255 / 31; p[k * 4 + 1] = (c >> 5 & 63) * 255 / 63; p[k * 4 + 2] = (c & 31) * 255 / 31; p[k * 4 + 3] = 255; }
        for (int ch = 0; ch < 3; ch++)
            if (c0 > c1 || !bc1) { p[8 + ch] = (2 * p[ch] + p[4 + ch]) / 3; p[12 + ch] = (p[ch] + 2 * p[4 + ch]) / 3; }
            else { p[8 + ch] = (p[ch] + p[4 + ch]) / 2; p[12 + ch] = 0; }
        p[11] = 255; p[15] = c0 > c1 || !bc1 ? 255 : 0;
        for (int i = 0; i < 16; i++) { int k = (int)(idx >> (2 * i) & 3); for (int ch = 0; ch < 4; ch++) px[i * 4 + ch] = (byte)p[k * 4 + ch]; }
    }

    /// <summary>One BC4 channel block into channel ch of the pixels.</summary>
    static void Single(ReadOnlySpan<byte> b, Span<byte> px, int ch)
    {
        int a0 = b[0], a1 = b[1]; ulong bits = BinaryPrimitives.ReadUInt64LittleEndian(b) >> 16;
        Span<int> a = stackalloc int[8]; a[0] = a0; a[1] = a1;
        if (a0 > a1) for (int i = 1; i < 7; i++) a[i + 1] = ((7 - i) * a0 + i * a1) / 7;
        else { for (int i = 1; i < 5; i++) a[i + 1] = ((5 - i) * a0 + i * a1) / 5; a[6] = 0; a[7] = 255; }
        for (int i = 0; i < 16; i++) px[i * 4 + ch] = (byte)a[(int)(bits >> (3 * i) & 7)];
    }

    // ---------------------------------------------------------------- BC7
    static readonly int[] W2 = { 0, 21, 43, 64 }, W3 = { 0, 9, 18, 27, 37, 46, 55, 64 }, W4 = { 0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 42, 47, 51, 55, 60, 64 };
    // per mode: subsets, partition bits, rotation bits, index-selection bits, color bits, alpha bits, endpoint p-bits, shared p-bits, index bits, second index bits
    static readonly int[,] Modes =
    {
        { 3, 4, 0, 0, 4, 0, 1, 0, 3, 0 },
        { 2, 6, 0, 0, 6, 0, 0, 1, 3, 0 },
        { 3, 6, 0, 0, 5, 0, 0, 0, 2, 0 },
        { 2, 6, 0, 0, 7, 0, 1, 0, 2, 0 },
        { 1, 0, 2, 1, 5, 6, 0, 0, 2, 3 },
        { 1, 0, 2, 0, 7, 8, 0, 0, 2, 2 },
        { 1, 0, 0, 0, 7, 7, 1, 0, 4, 0 },
        { 2, 6, 0, 0, 5, 5, 1, 0, 2, 0 },
    };
    ref struct Bits
    {
        readonly ulong lo, hi; int pos;
        public Bits(ReadOnlySpan<byte> b) { lo = BinaryPrimitives.ReadUInt64LittleEndian(b); hi = BinaryPrimitives.ReadUInt64LittleEndian(b[8..]); pos = 0; }
        public int Get(int n)
        {
            if (n == 0) return 0; int v;
            if (pos >= 64) v = (int)(hi >> (pos - 64));
            else if (pos + n <= 64) v = (int)(lo >> pos);
            else v = (int)((lo >> pos) | (hi << (64 - pos)));
            pos += n; return v & ((1 << n) - 1);
        }
    }
    static void Bc7(ReadOnlySpan<byte> b, Span<byte> px)
    {
        int mode = 0; while (mode < 8 && (b[0] >> mode & 1) == 0) mode++;
        if (mode == 8) { px.Clear(); return; }
        var r = new Bits(b); r.Get(mode + 1);
        int ns = Modes[mode, 0], part = r.Get(Modes[mode, 1]), rot = r.Get(Modes[mode, 2]), isel = r.Get(Modes[mode, 3]);
        int cb = Modes[mode, 4], ab = Modes[mode, 5], epb = Modes[mode, 6], spb = Modes[mode, 7], ib = Modes[mode, 8], ib2 = Modes[mode, 9];
        int ne = ns * 2; Span<int> e = stackalloc int[6 * 4];
        for (int ch = 0; ch < 3; ch++) for (int i = 0; i < ne; i++) e[i * 4 + ch] = r.Get(cb);
        for (int i = 0; i < ne; i++) e[i * 4 + 3] = ab > 0 ? r.Get(ab) : 255;
        int cbits = cb, abits = ab;
        if (epb != 0) { for (int i = 0; i < ne; i++) { int p = r.Get(1); for (int ch = 0; ch < 4; ch++) e[i * 4 + ch] = e[i * 4 + ch] << 1 | p; } cbits++; if (ab > 0) abits++; }
        if (spb != 0) { for (int s = 0; s < ns; s++) { int p = r.Get(1); for (int k = 0; k < 2; k++) for (int ch = 0; ch < 4; ch++) e[(s * 2 + k) * 4 + ch] = e[(s * 2 + k) * 4 + ch] << 1 | p; } cbits++; if (ab > 0) abits++; }
        for (int i = 0; i < ne; i++)
        {
            for (int ch = 0; ch < 3; ch++) { int v = e[i * 4 + ch] << (8 - cbits); e[i * 4 + ch] = v | v >> cbits; }
            if (ab > 0) { int v = e[i * 4 + 3] << (8 - abits); e[i * 4 + 3] = v | v >> abits; }
        }
        Span<int> sub = stackalloc int[16], i1 = stackalloc int[16], i2 = stackalloc int[16];
        for (int i = 0; i < 16; i++) sub[i] = ns == 2 ? Part2[part * 16 + i] : ns == 3 ? Part3[part * 16 + i] : 0;
        bool Anchor(int i) => i == 0 || (ns == 2 && i == Anchor2[part]) || (ns == 3 && (i == Anchor3a[part] || i == Anchor3b[part]));
        for (int i = 0; i < 16; i++) i1[i] = r.Get(Anchor(i) ? ib - 1 : ib);
        if (ib2 > 0) for (int i = 0; i < 16; i++) i2[i] = r.Get(i == 0 ? ib2 - 1 : ib2);
        int[] Wt(int n) => n == 2 ? W2 : n == 3 ? W3 : W4;
        for (int i = 0; i < 16; i++)
        {
            int s = sub[i]; int cIdx = i1[i], cB = ib, aIdx = i1[i], aB = ib;
            if (ib2 > 0) { if (isel == 0) { aIdx = i2[i]; aB = ib2; } else { cIdx = i2[i]; cB = ib2; } }
            int cw = Wt(cB)[cIdx], aw = Wt(aB)[aIdx];
            Span<int> c = stackalloc int[4];
            for (int ch = 0; ch < 3; ch++) c[ch] = ((64 - cw) * e[s * 8 + ch] + cw * e[s * 8 + 4 + ch] + 32) >> 6;
            c[3] = ((64 - aw) * e[s * 8 + 3] + aw * e[s * 8 + 7] + 32) >> 6;
            if (rot != 0) (c[3], c[rot - 1]) = (c[rot - 1], c[3]);
            for (int ch = 0; ch < 4; ch++) px[i * 4 + ch] = (byte)c[ch];
        }
    }
}
