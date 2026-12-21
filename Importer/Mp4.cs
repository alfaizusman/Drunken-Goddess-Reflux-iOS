// MP4 remux without re-encoding: a film's video track, its samples repeated n times, as a new .mp4 (sound dropped).
// Used for the pack's X_LOOP films: a looping film several times over, so that the player has to jump back rarely
// (a jump back can show as a short stall). Only the boxes a player needs are written: ftyp, moov (first), mdat.
using System.Buffers.Binary;
using System.Text;
namespace Reflux;

static class Mp4
{
    sealed record Box(string Type, int Start, int Size, int Header) { public int Body => Start + Header; public int End => Start + Size; }

    /// <summary>The boxes directly inside [from, to).</summary>
    static List<Box> Boxes(byte[] f, int from, int to)
    {
        var r = new List<Box>();
        while (from + 8 <= to)
        {
            long size = BinaryPrimitives.ReadUInt32BigEndian(f.AsSpan(from)); int hdr = 8;
            if (size == 1) { size = (long)BinaryPrimitives.ReadUInt64BigEndian(f.AsSpan(from + 8)); hdr = 16; }
            else if (size == 0) size = to - from; // to the end of the file
            if (size < hdr || from + size > to) throw new InvalidDataException($"bad box at {from}");
            r.Add(new Box(Encoding.ASCII.GetString(f, from + 4, 4), from, (int)size, hdr)); from += (int)size;
        }
        return r;
    }
    static Box Find(byte[] f, Box parent, string type) => Boxes(f, parent.Body, parent.End).FirstOrDefault(b => b.Type == type) ?? throw new InvalidDataException("no " + type);
    static Box? Opt(byte[] f, Box parent, string type) => Boxes(f, parent.Body, parent.End).FirstOrDefault(b => b.Type == type);
    static uint U32(byte[] f, int at) => BinaryPrimitives.ReadUInt32BigEndian(f.AsSpan(at));
    static ulong U64(byte[] f, int at) => BinaryPrimitives.ReadUInt64BigEndian(f.AsSpan(at));
    /// <summary>A full box's table: entry count at body+4, then entries of n u32 each.</summary>
    static uint[][] Table(byte[] f, Box? b, int n)
    {
        if (b == null) return Array.Empty<uint[]>();
        int c = (int)U32(f, b.Body + 4); var r = new uint[c][];
        for (int i = 0; i < c; i++) { r[i] = new uint[n]; for (int k = 0; k < n; k++) r[i][k] = U32(f, b.Body + 8 + (i * n + k) * 4); }
        return r;
    }

    /// <summary>The video track of an .mp4, what Loop needs of it.</summary>
    public sealed class Track
    {
        public required byte[] Stsd, TkhdTail; // the sample description box (whole), tkhd's matrix + width + height
        public required uint Timescale; public long MediaTime; // the edit list's start (0 without one)
        public required uint[][] Stts, Ctts, Stss; public byte CttsVersion;
        public required long[] Offsets; public required int[] Sizes;
        public long Duration => Stts.Sum(e => (long)e[0] * e[1]); // in Timescale units
        public int Count => Sizes.Length;
    }

    /// <summary>The video's height in lines and its H.264 level (e.g. 50 for 5.0; 0 when not H.264).</summary>
    public static (int Height, int Level) Size(byte[] f)
    {
        var t = Video(f); int h = (int)(U32(t.TkhdTail, t.TkhdTail.Length - 4) >> 16), level = 0;
        for (int i = 0; i + 8 <= t.Stsd.Length; i++) if (t.Stsd[i] == 'a' && t.Stsd[i + 1] == 'v' && t.Stsd[i + 2] == 'c' && t.Stsd[i + 3] == 'C') { level = t.Stsd[i + 7]; break; }
        return (h, level);
    }

    public static Track Video(byte[] f)
    {
        var moov = Boxes(f, 0, f.Length).First(b => b.Type == "moov");
        foreach (var trak in Boxes(f, moov.Body, moov.End).Where(b => b.Type == "trak"))
        {
            var mdia = Find(f, trak, "mdia"); var hdlr = Find(f, mdia, "hdlr");
            if (Encoding.ASCII.GetString(f, hdlr.Body + 8, 4) != "vide") continue;
            var mdhd = Find(f, mdia, "mdhd"); var stbl = Find(f, Find(f, mdia, "minf"), "stbl");
            var tkhd = Find(f, trak, "tkhd");
            uint ts = f[mdhd.Body] == 1 ? U32(f, mdhd.Body + 20) : U32(f, mdhd.Body + 12);
            // the edit list's first non-empty edit: where in the media the film starts (B-frames' delay)
            long mt = 0;
            if (Opt(f, trak, "edts") is { } edts && Opt(f, edts, "elst") is { } elst)
            {
                bool v1 = f[elst.Body] == 1; int n = (int)U32(f, elst.Body + 4), at = elst.Body + 8;
                for (int i = 0; i < n; i++, at += v1 ? 20 : 12)
                {
                    long m = v1 ? (long)U64(f, at + 8) : (int)U32(f, at + 4);
                    if (m >= 0) { mt = m; break; }
                }
            }
            // samples: sizes, and where each is (chunks of stsc's runs)
            var stsz = Find(f, stbl, "stsz"); int fixedSize = (int)U32(f, stsz.Body + 4), count = (int)U32(f, stsz.Body + 8);
            var sizes = new int[count]; for (int i = 0; i < count; i++) sizes[i] = fixedSize != 0 ? fixedSize : (int)U32(f, stsz.Body + 12 + 4 * i);
            long[] chunks;
            if (Opt(f, stbl, "stco") is { } stco) chunks = Table(f, stco, 1).Select(e => (long)e[0]).ToArray();
            else { var co = Find(f, stbl, "co64"); chunks = new long[U32(f, co.Body + 4)]; for (int i = 0; i < chunks.Length; i++) chunks[i] = (long)U64(f, co.Body + 8 + 8 * i); }
            var stsc = Table(f, Find(f, stbl, "stsc"), 3); var offs = new long[count]; int s = 0;
            for (int e = 0; e < stsc.Length; e++)
            {
                int first = (int)stsc[e][0] - 1, last = e + 1 < stsc.Length ? (int)stsc[e + 1][0] - 1 : chunks.Length;
                for (int c = first; c < last; c++) { long o = chunks[c]; for (int k = 0; k < stsc[e][1] && s < count; k++) { offs[s] = o; o += sizes[s++]; } }
            }
            var stsd = Find(f, stbl, "stsd"); var ctts = Opt(f, stbl, "ctts");
            return new Track
            {
                Stsd = f[stsd.Start..stsd.End], TkhdTail = f[(tkhd.End - 44)..tkhd.End], Timescale = ts, MediaTime = mt,
                Stts = Table(f, Find(f, stbl, "stts"), 2), Ctts = Table(f, ctts, 2), CttsVersion = ctts != null ? f[ctts.Body] : (byte)0,
                Stss = Table(f, Opt(f, stbl, "stss"), 1), Offsets = offs, Sizes = sizes,
            };
        }
        throw new InvalidDataException("no video track");
    }

    /// <summary>How often a film of d seconds is repeated in its _LOOP film: at least 8 seconds. d is rounded to microseconds first,
    /// as the first packs did (so a 20-frame film at 15 a second, 1.333333 s, is repeated 7 times, not 6).</summary>
    public static int Times(Track t) => Math.Max(1, (int)Math.Ceiling(8.0 / Math.Round((double)t.Duration / t.Timescale, 6)));

    /// <summary>The video track of an .mp4, n times over, as a new .mp4.</summary>
    public static byte[] Loop(byte[] f, int n)
    {
        var t = Video(f); int N = t.Count * n; long dur = t.Duration * n;
        long data = t.Sizes.Sum(x => (long)x) * n; bool big = data > uint.MaxValue - (1 << 20);
        static byte[] B(string type, params byte[][] parts) { var b = parts.SelectMany(x => x).ToArray(); var o = new byte[8 + b.Length]; BinaryPrimitives.WriteUInt32BigEndian(o, (uint)o.Length); Encoding.ASCII.GetBytes(type, o.AsSpan(4)); b.CopyTo(o, 8); return o; }
        static byte[] Full(string type, uint vf, params byte[][] parts) => B(type, new[] { Be(vf) }.Concat(parts).ToArray());
        static byte[] Be(uint v) { var o = new byte[4]; BinaryPrimitives.WriteUInt32BigEndian(o, v); return o; }
        static byte[] Be64(ulong v) { var o = new byte[8]; BinaryPrimitives.WriteUInt64BigEndian(o, v); return o; }
        static byte[] Tab(IEnumerable<uint[]> rows) { var l = rows.ToList(); return Be((uint)l.Count).Concat(l.SelectMany(r => r.SelectMany(Be))).ToArray(); }
        static List<uint[]> Merge(IEnumerable<uint[]> rows) { var o = new List<uint[]>(); foreach (var r in rows) if (o.Count > 0 && o[^1][1] == r[1]) o[^1][0] += r[0]; else o.Add((uint[])r.Clone()); return o; }
        var rep = Enumerable.Range(0, n);
        const uint mts = 1000; long mdur = (long)Math.Round(dur * (double)mts / t.Timescale);
        var unity = new byte[] { 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x40, 0, 0, 0 };
        var mvhd = Full("mvhd", 0, Be(0), Be(0), Be(mts), Be((uint)mdur), Be(0x10000), new byte[] { 1, 0 }, new byte[10], unity, new byte[24], Be(2));
        var tkhd = Full("tkhd", 3, Be(0), Be(0), Be(1), Be(0), Be((uint)mdur), new byte[8], new byte[8], t.TkhdTail);
        var edts = B("edts", Full("elst", 0, Be(1), Be((uint)mdur), Be((uint)t.MediaTime), Be(0x10000)));
        var mdhd = Full("mdhd", 0, Be(0), Be(0), Be(t.Timescale), Be((uint)dur), new byte[] { 0x55, 0xc4, 0, 0 }); // language "und"
        var hdlr = Full("hdlr", 0, Be(0), Encoding.ASCII.GetBytes("vide"), new byte[12], Encoding.ASCII.GetBytes("VideoHandler\0"));
        var vmhd = Full("vmhd", 1, new byte[8]);
        var dinf = B("dinf", Full("dref", 0, Be(1), Full("url ", 1)));
        var stts = Full("stts", 0, Tab(Merge(rep.SelectMany(_ => t.Stts))));
        var ctts = t.Ctts.Length > 0 ? Full("ctts", (uint)t.CttsVersion << 24, Tab(rep.SelectMany(_ => t.Ctts))) : Array.Empty<byte>();
        var stss = t.Stss.Length > 0 ? Full("stss", 0, Tab(rep.SelectMany(k => t.Stss.Select(e => new[] { e[0] + (uint)(k * t.Count) })))) : Array.Empty<byte>();
        var stsc = Full("stsc", 0, Tab(new[] { new uint[] { 1, 1, 1 } })); // one sample per chunk
        var stsz = Full("stsz", 0, Be(0), Be((uint)N), rep.SelectMany(_ => t.Sizes).SelectMany(x => Be((uint)x)).ToArray());
        var ftyp = B("ftyp", Encoding.ASCII.GetBytes("isom"), Be(0x200), Encoding.ASCII.GetBytes("isomiso2avc1mp41"));
        byte[] Moov(long first)
        {
            var offs = new List<long>(N); long o = first; for (int k = 0; k < n; k++) foreach (var s in t.Sizes) { offs.Add(o); o += s; }
            var co = big ? Full("co64", 0, Be((uint)N), offs.SelectMany(x => Be64((ulong)x)).ToArray()) : Full("stco", 0, Be((uint)N), offs.SelectMany(x => Be((uint)x)).ToArray());
            var stbl = B("stbl", t.Stsd, stts, ctts, stss, stsc, stsz, co);
            return B("moov", mvhd, B("trak", tkhd, edts, B("mdia", mdhd, hdlr, B("minf", vmhd, dinf, stbl))));
        }
        int mdatHdr = big ? 16 : 8; int moovLen = Moov(0).Length; long first = ftyp.Length + moovLen + mdatHdr;
        var moov = Moov(first);
        using var ms = new MemoryStream((int)Math.Min(int.MaxValue, first + data));
        ms.Write(ftyp); ms.Write(moov);
        if (big) { ms.Write(Be(1)); ms.Write("mdat"u8); ms.Write(Be64((ulong)(data + 16))); } else { ms.Write(Be((uint)(data + 8))); ms.Write("mdat"u8); }
        for (int k = 0; k < n; k++) for (int i = 0; i < t.Count; i++) ms.Write(f, (int)t.Offsets[i], t.Sizes[i]);
        return ms.ToArray();
    }

    /// <summary>The same film, its last video picture shown `frames` frames longer (sound and everything else kept as they are):
    /// the last entry of the video track's time table gets longer, and the durations above it with it.</summary>
    public static byte[] Hold(byte[] f, int frames)
    {
        var top = Boxes(f, 0, f.Length); var moov = top.First(b => b.Type == "moov"); var mdat = top.First(b => b.Type == "mdat");
        var mvhd = Find(f, moov, "mvhd"); uint mvts = f[mvhd.Body] == 1 ? U32(f, mvhd.Body + 20) : U32(f, mvhd.Body + 12);
        foreach (var trak in Boxes(f, moov.Body, moov.End).Where(b => b.Type == "trak"))
        {
            var mdia = Find(f, trak, "mdia"); if (Encoding.ASCII.GetString(f, Find(f, mdia, "hdlr").Body + 8, 4) != "vide") continue;
            var mdhd = Find(f, mdia, "mdhd"); var minf = Find(f, mdia, "minf"); var stbl = Find(f, minf, "stbl"); var stts = Find(f, stbl, "stts");
            uint ts = f[mdhd.Body] == 1 ? U32(f, mdhd.Body + 20) : U32(f, mdhd.Body + 12);
            int n = (int)U32(f, stts.Body + 4); int last = stts.Body + 8 + (n - 1) * 8; uint c = U32(f, last), d = U32(f, last + 4);
            long add = (long)d * frames, addMovie = add * mvts / ts; var o = new List<byte>(f);
            void Put32(int at, long v) { var b = new byte[4]; BinaryPrimitives.WriteUInt32BigEndian(b, (uint)v); for (int k = 0; k < 4; k++) o[at + k] = b[k]; }
            void Put64(int at, long v) { var b = new byte[8]; BinaryPrimitives.WriteUInt64BigEndian(b, (ulong)v); for (int k = 0; k < 8; k++) o[at + k] = b[k]; }
            void AddAt(int at, bool wide, long v) { if (wide) Put64(at, (long)U64(f, at) + v); else Put32(at, U32(f, at) + v); }
            // durations: media, track, film, and the track's edit
            AddAt(mdhd.Body + (f[mdhd.Body] == 1 ? 24 : 16), f[mdhd.Body] == 1, add);
            var tkhd = Find(f, trak, "tkhd"); AddAt(tkhd.Body + (f[tkhd.Body] == 1 ? 28 : 20), f[tkhd.Body] == 1, addMovie);
            AddAt(mvhd.Body + (f[mvhd.Body] == 1 ? 24 : 16), f[mvhd.Body] == 1, addMovie);
            if (Opt(f, trak, "edts") is { } edts && Opt(f, edts, "elst") is { } elst && U32(f, elst.Body + 4) > 0) AddAt(elst.Body + 8, f[elst.Body] == 1, addMovie);
            if (c == 1) { Put32(last + 4, d + add); return o.ToArray(); }
            // the last picture gets an entry of its own: 8 bytes more inside moov
            Put32(last, c - 1); Put32(stts.Body + 4, n + 1);
            var e = new byte[8]; BinaryPrimitives.WriteUInt32BigEndian(e, 1); BinaryPrimitives.WriteUInt32BigEndian(e.AsSpan(4), d + (uint)add);
            o.InsertRange(last + 8, e);
            foreach (var b in new[] { stts, stbl, minf, mdia, trak, moov }) { if (b.Header != 8) throw new InvalidDataException("large box"); Put32(b.Start, b.Size + 8); }
            if (moov.Start < mdat.Start) // the samples moved 8 bytes on: every track's chunk offsets
                foreach (var t in Boxes(f, moov.Body, moov.End).Where(b => b.Type == "trak"))
                {
                    var sb = Find(f, Find(f, Find(f, t, "mdia"), "minf"), "stbl");
                    if (Opt(f, sb, "stco") is { } co) { int shift = co.Start > last ? 8 : 0; for (int k = 0, m = (int)U32(f, co.Body + 4); k < m; k++) { int at = co.Body + 8 + k * 4; Put32(at + shift, U32(f, at) + 8); } }
                    if (Opt(f, sb, "co64") is { } c6) { int shift = c6.Start > last ? 8 : 0; for (int k = 0, m = (int)U32(f, c6.Body + 4); k < m; k++) { int at = c6.Body + 8 + k * 8; Put64(at + shift, (long)U64(f, at) + 8); } } // (the table moved too when it lies after the insertion)
                }
            return o.ToArray();
        }
        throw new InvalidDataException("no video track");
    }
}
