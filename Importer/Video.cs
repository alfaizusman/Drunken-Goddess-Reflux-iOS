// Video encoding with the operating system's own encoder (the importer carries none):
//   macOS:   an uncompressed QuickTime film ('2vuy', 4:2:2) in a temp folder, turned into H.264 .mp4 by /usr/bin/avconvert.
//   Windows: Media Foundation's sink writer (H.264 in .mp4), fed NV12 frames. UNTESTED: written without a Windows machine.
//   Android: the app that runs the importer (Reflux Player) encodes with Android's own codecs, through the Host functions it
//            gives to reflux_set_video (Native.cs); it is fed NV12 frames too.
// Pictures are RGBA8, top row first; both paths convert with BT.709 in video range (16-235), as the game's own films are.
using System.Buffers.Binary;
using System.Runtime.InteropServices;
using System.Text;
namespace Reflux;

static unsafe class Video
{
    // set by the Android app (Native.reflux_set_video): begin a film, add an NV12 frame, finish it; shrink a film
    internal static delegate* unmanaged<byte*, int, int, double, nint> HostBegin;
    internal static delegate* unmanaged<nint, byte*, int, int, int> HostPush;
    internal static delegate* unmanaged<nint, int> HostEnd;
    internal static delegate* unmanaged<byte*, byte*, int, int> HostShrink;
    /// <summary>Films are made with the Android app's codecs (few encoders at a time).</summary>
    internal static bool OnPhone => HostShrink != null;

    /// <summary>count frames of w x h at fps frames a second (frame(i) gives frame i's RGBA) -> H.264 .mp4 at outPath.</summary>
    public static void Encode(Func<int, byte[]> frame, int count, int w, int h, double fps, string outPath)
    {
        Directory.CreateDirectory(Path.GetDirectoryName(Path.GetFullPath(outPath))!);
        if (HostBegin != null) HostEncode(frame, count, w, h, fps, outPath);
        else if (OperatingSystem.IsMacOS()) MacEncode(frame, count, w, h, fps, outPath);
        else if (OperatingSystem.IsWindows()) Mf.Encode(frame, count, w, h, fps, outPath);
        else throw new PlatformNotSupportedException("films are made on macOS or Windows");
    }

    /// <summary>A film made smaller (height lines, the same shape), video only. For the phone pack (not used yet).</summary>
    public static void Shrink(string src, string outPath, int height)
    {
        if (HostShrink != null)
        {
            fixed (byte* a = Encoding.UTF8.GetBytes(src + "\0"), b = Encoding.UTF8.GetBytes(outPath + "\0"))
                if (HostShrink(a, b, height) is var e and not 0) throw new InvalidOperationException($"the phone's video codecs could not shrink the film ({e})");
        }
        else if (OperatingSystem.IsMacOS())
        {
            var preset = height switch { >= 2160 => "Preset3840x2160", >= 1080 => "Preset1920x1080", >= 720 => "Preset1280x720", >= 540 => "Preset960x540", _ => "Preset640x480" };
            AvConvert(src, preset, outPath);
        }
        else if (OperatingSystem.IsWindows()) Mf.Shrink(src, outPath, height);
        else throw new PlatformNotSupportedException("films are made on macOS or Windows");
    }

    static void HostEncode(Func<int, byte[]> frame, int count, int w, int h, double fps, string outPath)
    {
        nint film; fixed (byte* p = Encoding.UTF8.GetBytes(outPath + "\0")) film = HostBegin(p, w, h, fps);
        if (film == 0) throw new InvalidOperationException("the phone's video encoder could not start");
        try
        {
            for (int i = 0; i < count; i++)
            {
                var f = Nv12(frame(i), w, h);
                fixed (byte* q = f) if (HostPush(film, q, f.Length, i) is var e and not 0) throw new InvalidOperationException($"the phone's video encoder stopped ({e})");
            }
        }
        finally { var e = HostEnd(film); if (e != 0) throw new InvalidOperationException($"the phone's video encoder could not finish the film ({e})"); }
    }

    // ---- BT.709 video range
    static byte Clamp(int v) => (byte)Math.Clamp(v, 0, 255);
    static int Y(int r, int g, int b) => (int)Math.Round(16 + (0.2126 * r + 0.7152 * g + 0.0722 * b) * 219 / 255);
    static int Cb(int r, int g, int b) => (int)Math.Round(128 + (-0.1146 * r - 0.3854 * g + 0.5 * b) * 224 / 255);
    static int Cr(int r, int g, int b) => (int)Math.Round(128 + (0.5 * r - 0.4542 * g - 0.0458 * b) * 224 / 255);

    /// <summary>RGBA -> 2vuy (Cb Y0 Cr Y1 for each pair of pixels, the pair's colour averaged).</summary>
    static byte[] Uyvy(byte[] p, int w, int h)
    {
        var o = new byte[w * h * 2];
        Parallel.For(0, h, y =>
        {
            for (int x = 0; x < w; x += 2)
            {
                int a = (y * w + x) * 4, b = a + 4, q = (y * w + x) * 2;
                int r = (p[a] + p[b] + 1) / 2, g = (p[a + 1] + p[b + 1] + 1) / 2, bl = (p[a + 2] + p[b + 2] + 1) / 2;
                o[q] = Clamp(Cb(r, g, bl)); o[q + 1] = Clamp(Y(p[a], p[a + 1], p[a + 2])); o[q + 2] = Clamp(Cr(r, g, bl)); o[q + 3] = Clamp(Y(p[b], p[b + 1], p[b + 2]));
            }
        });
        return o;
    }

    /// <summary>RGBA -> NV12 (Y plane, then Cb Cr pairs for each 2x2 block).</summary>
    static byte[] Nv12(byte[] p, int w, int h)
    {
        var o = new byte[w * h * 3 / 2];
        Parallel.For(0, h, y => { for (int x = 0; x < w; x++) { int a = (y * w + x) * 4; o[y * w + x] = Clamp(Y(p[a], p[a + 1], p[a + 2])); } });
        Parallel.For(0, h / 2, y =>
        {
            for (int x = 0; x < w; x += 2)
            {
                int r = 0, g = 0, b = 0;
                foreach (var a in new[] { (2 * y * w + x) * 4, (2 * y * w + x + 1) * 4, ((2 * y + 1) * w + x) * 4, ((2 * y + 1) * w + x + 1) * 4 }) { r += p[a]; g += p[a + 1]; b += p[a + 2]; }
                r = (r + 2) / 4; g = (g + 2) / 4; b = (b + 2) / 4; int q = w * h + y * w + x;
                o[q] = Clamp(Cb(r, g, b)); o[q + 1] = Clamp(Cr(r, g, b));
            }
        });
        return o;
    }

    // ---- macOS
    static void MacEncode(Func<int, byte[]> frame, int count, int w, int h, double fps, string outPath)
    {
        var tmp = Path.Combine(Path.GetTempPath(), "reflux-" + Guid.NewGuid().ToString("N")); Directory.CreateDirectory(tmp);
        try
        {
            var raw = Path.Combine(tmp, "raw.mov");
            using (var s = File.Create(raw)) WriteMov(s, i => Uyvy(frame(i), w, h), count, w, h, fps);
            AvConvert(raw, "PresetHighestQuality", outPath);
        }
        finally { Directory.Delete(tmp, true); }
    }

    static void AvConvert(string src, string preset, string outPath)
    {
        var psi = new System.Diagnostics.ProcessStartInfo("/usr/bin/avconvert", new[] { "-s", src, "-p", preset, "-o", outPath, "--replace" }) { RedirectStandardOutput = true, RedirectStandardError = true };
        using var pr = System.Diagnostics.Process.Start(psi)!;
        var err = pr.StandardError.ReadToEndAsync(); var std = pr.StandardOutput.ReadToEnd(); pr.WaitForExit();
        if (pr.ExitCode != 0 || !File.Exists(outPath)) throw new InvalidOperationException($"avconvert failed ({pr.ExitCode}): {std} {err.Result}");
    }

    /// <summary>An uncompressed QuickTime film: ftyp, mdat (the frames one after another), moov. 2vuy = 2 bytes a pixel.</summary>
    static void WriteMov(Stream s, Func<int, byte[]> uyvy, int count, int w, int h, double fps)
    {
        static byte[] Be(uint v) { var o = new byte[4]; BinaryPrimitives.WriteUInt32BigEndian(o, v); return o; }
        static byte[] Be16(int v) => new[] { (byte)(v >> 8), (byte)v };
        static byte[] B(string type, params byte[][] parts) { var b = parts.SelectMany(x => x).ToArray(); var o = new byte[8 + b.Length]; BinaryPrimitives.WriteUInt32BigEndian(o, (uint)o.Length); Encoding.ASCII.GetBytes(type, o.AsSpan(4)); b.CopyTo(o, 8); return o; }
        static byte[] Full(string type, uint vf, params byte[][] parts) => B(type, new[] { Be(vf) }.Concat(parts).ToArray());
        // time: a tick of 1/(fps*1000) s, so 23.976 and the like work too
        uint ts = (uint)Math.Round(fps * 1000), delta = 1000, mts = 600; uint mdur = (uint)Math.Round((double)count * delta * mts / ts);
        long fsz = (long)w * h * 2;
        var ftyp = B("ftyp", "qt  "u8.ToArray(), Be(0x200), "qt  "u8.ToArray());
        s.Write(ftyp); s.Write(Be((uint)(8 + fsz * count))); s.Write("mdat"u8);
        for (int i = 0; i < count; i++) s.Write(uyvy(i));
        // the sample description: '2vuy', 24 bits, no colour table, with colr nclc 1-1-1 (BT.709 primaries, transfer, matrix)
        var entry = B("2vuy", new byte[6], Be16(1), Be16(0), Be16(0), Be(0), Be(0), Be(512), Be16(w), Be16(h), Be(0x480000), Be(0x480000), Be(0), Be16(1),
            new byte[32], Be16(24), Be16(0xffff), B("colr", "nclc"u8.ToArray(), Be16(1), Be16(1), Be16(1)));
        var stsd = Full("stsd", 0, Be(1), entry);
        var stts = Full("stts", 0, Be(1), Be((uint)count), Be(delta));
        var stsc = Full("stsc", 0, Be(1), Be(1), Be(1), Be(1));
        var stsz = Full("stsz", 0, Be((uint)fsz), Be((uint)count));
        var stco = Full("stco", 0, Be((uint)count), Enumerable.Range(0, count).SelectMany(i => Be((uint)(ftyp.Length + 8 + i * fsz))).ToArray());
        var matrix = new byte[] { 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x40, 0, 0, 0 };
        var minf = B("minf", Full("vmhd", 1, new byte[8]), B("dinf", Full("dref", 0, Be(1), Full("url ", 1))), B("stbl", stsd, stts, stsc, stsz, stco));
        var mdia = B("mdia", Full("mdhd", 0, Be(0), Be(0), Be(ts), Be((uint)count * delta), Be16(0), Be16(0)), Full("hdlr", 0, "mhlr"u8.ToArray(), "vide"u8.ToArray(), new byte[12], new byte[1]), minf);
        var tkhd = Full("tkhd", 3, Be(0), Be(0), Be(1), Be(0), Be(mdur), new byte[8], Be16(0), Be16(0), Be16(0), Be16(0), matrix, Be((uint)w << 16), Be((uint)h << 16));
        var mvhd = Full("mvhd", 0, Be(0), Be(0), Be(mts), Be(mdur), Be(0x10000), Be16(0x100), new byte[10], matrix, new byte[24], Be(2));
        s.Write(B("moov", mvhd, B("trak", tkhd, mdia)));
    }

    // ---- Windows: Media Foundation through its COM interfaces' method tables (slot numbers from the SDK headers' declaration order)
    static unsafe class Mf
    {
        const string Plat = "mfplat.dll", Rw = "mfreadwrite.dll";
        [DllImport(Plat)] static extern int MFStartup(uint version, uint flags);
        [DllImport(Plat)] static extern int MFShutdown();
        [DllImport(Plat)] static extern int MFCreateMediaType(out IntPtr type);
        [DllImport(Plat)] static extern int MFCreateAttributes(out IntPtr attrs, uint size);
        [DllImport(Plat)] static extern int MFCreateSample(out IntPtr sample);
        [DllImport(Plat)] static extern int MFCreateMemoryBuffer(uint max, out IntPtr buffer);
        [DllImport(Rw, CharSet = CharSet.Unicode)] static extern int MFCreateSinkWriterFromURL(string url, IntPtr byteStream, IntPtr attrs, out IntPtr writer);
        [DllImport(Rw, CharSet = CharSet.Unicode)] static extern int MFCreateSourceReaderFromURL(string url, IntPtr attrs, out IntPtr reader);

        static readonly Guid MT_MAJOR_TYPE = new("48eba18e-f8c9-4687-bf11-0a74c9f96a8f"), MT_SUBTYPE = new("f7e34c9a-42e8-4714-b74b-cb29d72c35e5"),
            MT_AVG_BITRATE = new("20332624-fb0d-4d9e-bd0d-cbf6786c102e"), MT_INTERLACE_MODE = new("e2724bb8-e676-4806-b4b2-a8d6efb44ccd"),
            MT_FRAME_SIZE = new("1652c33d-d6b2-4012-b834-72030849a37d"), MT_FRAME_RATE = new("c459a2e8-3d2c-4e44-b132-fee5156c7bb0"),
            MT_PIXEL_ASPECT_RATIO = new("c6376a1e-8d0a-4027-be45-6d9a0ad39bb6"), MT_MPEG2_PROFILE = new("ad76a80b-2d5c-4e0b-b375-64e520137036"),
            MT_YUV_MATRIX = new("3e23d450-2c75-4d25-a00e-b91670d12327"), MT_VIDEO_NOMINAL_RANGE = new("c21b8ee5-b956-4071-8daf-325edf5cab11"),
            MT_VIDEO_PRIMARIES = new("dbfbe4d7-0740-4ee0-8192-850ab0e21935"), MT_TRANSFER_FUNCTION = new("5fb0fce9-be5c-4935-a811-ec838f8eed93"),
            MT_DEFAULT_STRIDE = new("644b4e48-1e02-4516-b0eb-c01ca9d49ac6"),
            Video = new("73646976-0000-0010-8000-00aa00389b71"), H264 = new("34363248-0000-0010-8000-00aa00389b71"), NV12 = new("3231564e-0000-0010-8000-00aa00389b71"),
            ADVANCED_VIDEO_PROCESSING = new("0f81da2c-b537-4672-a8b2-a681b17307a3"), ENABLE_HARDWARE_TRANSFORMS = new("a634a91c-822b-41b9-a494-4de4643612b0");
        const uint FIRST_VIDEO_STREAM = 0xFFFFFFFC, ENDOFSTREAM = 2;

        static void Ok(int hr, string what) { if (hr < 0) throw new InvalidOperationException($"Media Foundation {what} failed: 0x{hr:x8}"); }
        static void** V(IntPtr o) => *(void***)o;
        static void Release(IntPtr o) { if (o != IntPtr.Zero) ((delegate* unmanaged[Stdcall]<IntPtr, uint>)V(o)[2])(o); }
        // IMFAttributes (IMFMediaType and IMFSample start with it): 21 SetUINT32, 22 SetUINT64, 24 SetGUID; 8 GetUINT64
        static void U32(IntPtr o, Guid k, uint v) => Ok(((delegate* unmanaged[Stdcall]<IntPtr, Guid*, uint, int>)V(o)[21])(o, &k, v), "SetUINT32");
        static void U64(IntPtr o, Guid k, ulong v) => Ok(((delegate* unmanaged[Stdcall]<IntPtr, Guid*, ulong, int>)V(o)[22])(o, &k, v), "SetUINT64");
        static void G(IntPtr o, Guid k, Guid v) => Ok(((delegate* unmanaged[Stdcall]<IntPtr, Guid*, Guid*, int>)V(o)[24])(o, &k, &v), "SetGUID");
        static ulong GetU64(IntPtr o, Guid k) { ulong v; Ok(((delegate* unmanaged[Stdcall]<IntPtr, Guid*, ulong*, int>)V(o)[8])(o, &k, &v), "GetUINT64"); return v; }
        static ulong Pair(uint hi, uint lo) => (ulong)hi << 32 | lo;

        /// <summary>A video media type; colour BT.709 video range.</summary>
        static IntPtr Type(Guid sub, int w, int h, uint rateNum, uint rateDen)
        {
            Ok(MFCreateMediaType(out var t), "MFCreateMediaType");
            G(t, MT_MAJOR_TYPE, Video); G(t, MT_SUBTYPE, sub); U32(t, MT_INTERLACE_MODE, 2 /* progressive */);
            U64(t, MT_FRAME_SIZE, Pair((uint)w, (uint)h)); U64(t, MT_FRAME_RATE, Pair(rateNum, rateDen)); U64(t, MT_PIXEL_ASPECT_RATIO, Pair(1, 1));
            U32(t, MT_YUV_MATRIX, 1 /* BT.709 */); U32(t, MT_VIDEO_NOMINAL_RANGE, 2 /* 16-235 */); U32(t, MT_VIDEO_PRIMARIES, 2 /* BT.709 */); U32(t, MT_TRANSFER_FUNCTION, 5 /* 709 */);
            return t;
        }
        /// <summary>A sink writer with one H.264 stream (NV12 in); returns the writer, its stream index in idx.</summary>
        static IntPtr Writer(string outPath, int w, int h, uint rateNum, uint rateDen, IntPtr inType, out uint idx)
        {
            Ok(MFCreateAttributes(out var a, 1), "MFCreateAttributes"); U32(a, ENABLE_HARDWARE_TRANSFORMS, 1);
            if (File.Exists(outPath)) File.Delete(outPath);
            Ok(MFCreateSinkWriterFromURL(Path.GetFullPath(outPath), IntPtr.Zero, a, out var wr), "MFCreateSinkWriterFromURL"); Release(a);
            var outType = Type(H264, w, h, rateNum, rateDen); U32(outType, MT_AVG_BITRATE, (uint)Math.Min(60_000_000, (long)w * h * rateNum / rateDen * 0.4)); U32(outType, MT_MPEG2_PROFILE, 100 /* High */);
            uint i; Ok(((delegate* unmanaged[Stdcall]<IntPtr, IntPtr, uint*, int>)V(wr)[3])(wr, outType, &i), "AddStream"); Release(outType); idx = i;
            Ok(((delegate* unmanaged[Stdcall]<IntPtr, uint, IntPtr, IntPtr, int>)V(wr)[4])(wr, i, inType, IntPtr.Zero), "SetInputMediaType");
            Ok(((delegate* unmanaged[Stdcall]<IntPtr, int>)V(wr)[5])(wr), "BeginWriting");
            return wr;
        }
        static void Write(IntPtr wr, uint idx, IntPtr sample) => Ok(((delegate* unmanaged[Stdcall]<IntPtr, uint, IntPtr, int>)V(wr)[6])(wr, idx, sample), "WriteSample");
        static void Finish(IntPtr wr) => Ok(((delegate* unmanaged[Stdcall]<IntPtr, int>)V(wr)[11])(wr), "Finalize");

        public static void Encode(Func<int, byte[]> frame, int count, int w, int h, double fps, string outPath)
        {
            Ok(MFStartup(0x00020070, 0), "MFStartup");
            try
            {
                uint num = (uint)Math.Round(fps * 1000), den = 1000; long dur = (long)Math.Round(1e7 / fps); // 100 ns units
                var inType = Type(NV12, w, h, num, den); U32(inType, MT_DEFAULT_STRIDE, (uint)w); // top row first
                var wr = Writer(outPath, w, h, num, den, inType, out var idx); Release(inType);
                try
                {
                    for (int i = 0; i < count; i++)
                    {
                        var px = Nv12(frame(i), w, h);
                        Ok(MFCreateMemoryBuffer((uint)px.Length, out var buf), "MFCreateMemoryBuffer");
                        byte* p; uint max, cur; // IMFMediaBuffer: 3 Lock, 4 Unlock, 6 SetCurrentLength
                        Ok(((delegate* unmanaged[Stdcall]<IntPtr, byte**, uint*, uint*, int>)V(buf)[3])(buf, &p, &max, &cur), "Lock");
                        Marshal.Copy(px, 0, (IntPtr)p, px.Length);
                        Ok(((delegate* unmanaged[Stdcall]<IntPtr, int>)V(buf)[4])(buf), "Unlock");
                        Ok(((delegate* unmanaged[Stdcall]<IntPtr, uint, int>)V(buf)[6])(buf, (uint)px.Length), "SetCurrentLength");
                        Ok(MFCreateSample(out var s), "MFCreateSample"); // IMFSample: 36 SetSampleTime, 38 SetSampleDuration, 42 AddBuffer
                        Ok(((delegate* unmanaged[Stdcall]<IntPtr, IntPtr, int>)V(s)[42])(s, buf), "AddBuffer");
                        Ok(((delegate* unmanaged[Stdcall]<IntPtr, long, int>)V(s)[36])(s, (long)Math.Round(i * 1e7 / fps)), "SetSampleTime");
                        Ok(((delegate* unmanaged[Stdcall]<IntPtr, long, int>)V(s)[38])(s, dur), "SetSampleDuration");
                        Write(wr, idx, s); Release(s); Release(buf);
                    }
                    Finish(wr);
                }
                finally { Release(wr); }
            }
            finally { MFShutdown(); }
        }

        /// <summary>Decode with a source reader that also resizes (its advanced video processing), encode again.</summary>
        public static void Shrink(string src, string outPath, int height)
        {
            Ok(MFStartup(0x00020070, 0), "MFStartup");
            IntPtr rd = IntPtr.Zero, wr = IntPtr.Zero;
            try
            {
                Ok(MFCreateAttributes(out var a, 1), "MFCreateAttributes"); U32(a, ADVANCED_VIDEO_PROCESSING, 1);
                Ok(MFCreateSourceReaderFromURL(Path.GetFullPath(src), a, out rd), "MFCreateSourceReaderFromURL"); Release(a);
                // IMFSourceReader: 4 SetStreamSelection, 6 GetCurrentMediaType, 7 SetCurrentMediaType, 9 ReadSample
                Ok(((delegate* unmanaged[Stdcall]<IntPtr, uint, int, int>)V(rd)[4])(rd, 0xFFFFFFFE /* all */, 0), "SetStreamSelection");
                Ok(((delegate* unmanaged[Stdcall]<IntPtr, uint, int, int>)V(rd)[4])(rd, FIRST_VIDEO_STREAM, 1), "SetStreamSelection");
                IntPtr native; Ok(((delegate* unmanaged[Stdcall]<IntPtr, uint, IntPtr*, int>)V(rd)[6])(rd, FIRST_VIDEO_STREAM, &native), "GetCurrentMediaType");
                ulong size = GetU64(native, MT_FRAME_SIZE), rate = GetU64(native, MT_FRAME_RATE); Release(native);
                int sw = (int)(size >> 32), sh = (int)(uint)size, h = Math.Min(height, sh) & ~1, w = (int)Math.Round((double)sw * h / sh) & ~1;
                var t = Type(NV12, w, h, (uint)(rate >> 32), (uint)rate); U32(t, MT_DEFAULT_STRIDE, (uint)w);
                Ok(((delegate* unmanaged[Stdcall]<IntPtr, uint, IntPtr, IntPtr, int>)V(rd)[7])(rd, FIRST_VIDEO_STREAM, IntPtr.Zero, t), "SetCurrentMediaType");
                wr = Writer(outPath, w, h, (uint)(rate >> 32), (uint)rate, t, out var idx); Release(t);
                while (true)
                {
                    uint actual, flags; long time; IntPtr s;
                    Ok(((delegate* unmanaged[Stdcall]<IntPtr, uint, uint, uint*, uint*, long*, IntPtr*, int>)V(rd)[9])(rd, FIRST_VIDEO_STREAM, 0, &actual, &flags, &time, &s), "ReadSample");
                    if (s != IntPtr.Zero) { Write(wr, idx, s); Release(s); }
                    if ((flags & ENDOFSTREAM) != 0) break;
                }
                Finish(wr);
            }
            finally { Release(wr); Release(rd); MFShutdown(); }
        }
    }
}
