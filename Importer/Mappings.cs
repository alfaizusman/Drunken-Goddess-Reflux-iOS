// Reads the property layouts the game's own exe registers at start-up (Unreal's generated FClassParams / FStructParams /
// FEnumParams tables) and writes them as a .usmap mappings file, which CUE4Parse needs to read the game's packages.
// It reads the player's own copy; nothing taken from the exe is shipped with this program.
using System.Buffers.Binary;
using System.Text;
using System.Text.RegularExpressions;

namespace Reflux;

sealed class Pe
{
    public readonly byte[] D; public readonly ulong Base;
    readonly List<(string Name, uint Va, uint VSize, uint Raw, uint RSize)> secs = new();
    public IReadOnlyList<(string Name, uint Va, uint VSize, uint Raw, uint RSize)> Sections => secs;
    readonly uint textVa, textEnd;
    public Pe(byte[] d)
    {
        D = d; int e = I32(0x3c); int nsec = U16(e + 6), optsz = U16(e + 20); Base = BinaryPrimitives.ReadUInt64LittleEndian(d.AsSpan(e + 48));
        int so = e + 24 + optsz;
        for (int i = 0; i < nsec; i++, so += 40)
        {
            var name = Encoding.ASCII.GetString(d, so, 8).TrimEnd('\0');
            secs.Add((name, U32(so + 12), U32(so + 8), U32(so + 20), U32(so + 16)));
        }
        var t = secs.First(s => s.Name == ".text"); textVa = t.Va; textEnd = t.Va + t.VSize;
    }
    public int I32(long o) => BinaryPrimitives.ReadInt32LittleEndian(D.AsSpan((int)o));
    public uint U32(long o) => BinaryPrimitives.ReadUInt32LittleEndian(D.AsSpan((int)o));
    public ushort U16(long o) => BinaryPrimitives.ReadUInt16LittleEndian(D.AsSpan((int)o));
    public ulong Q(long o) => BinaryPrimitives.ReadUInt64LittleEndian(D.AsSpan((int)o));
    public long Off(ulong va)
    {
        if (va < Base) return -1; ulong rva = va - Base; if (rva > uint.MaxValue) return -1;
        foreach (var s in secs)
            if (rva >= s.Va && rva < s.Va + Math.Max(s.VSize, s.RSize)) { ulong o = rva - s.Va; return o < s.RSize ? s.Raw + (long)o : -1; }
        return -1;
    }
    public ulong VaOfOff(long off) { foreach (var s in secs) if (off >= s.Raw && off < s.Raw + s.RSize) return Base + s.Va + (ulong)(off - s.Raw); return 0; }
    public bool IsCode(ulong va) { if (va < Base) return false; ulong r = va - Base; return r >= textVa && r < textEnd; }
    public string? CStr(ulong va, int max = 200)
    {
        long o = Off(va); if (o < 0) return null; int end = Array.IndexOf(D, (byte)0, (int)o, (int)Math.Min(max, D.Length - o)); if (end < 0) return null;
        for (long i = o; i < end; i++) if (D[i] < 32 || D[i] > 126) return null;
        return Encoding.ASCII.GetString(D, (int)o, (int)(end - o));
    }
    static readonly Regex IdentRe = new(@"^[A-Za-z_][A-Za-z0-9_]*$", RegexOptions.Compiled);
    public string? Ident(ulong va) { if (va == 0) return null; var s = CStr(va, 128); return s != null && IdentRe.IsMatch(s) ? s : null; }
    public string? WStr(ulong va, int max = 256)
    {
        long o = Off(va); if (o < 0) return null; var sb = new StringBuilder();
        for (int i = 0; i < max; i++) { if (o + 2 * i + 1 >= D.Length) return null; int c = U16(o + 2 * i); if (c == 0) break; if (c < 32 || c > 126) return null; sb.Append((char)c); }
        var s = sb.ToString(); return IdentRe.IsMatch(s) ? s : null;
    }
    /// <summary>Addresses a function loads with rip-relative LEA in its first n bytes.</summary>
    public List<ulong> Leas(ulong fva, int n = 160)
    {
        var r = new List<ulong>(); long o = Off(fva); if (o < 0) return r;
        for (long i = o; i < o + n - 7 && i + 7 < D.Length; i++)
            if ((D[i] == 0x48 || D[i] == 0x4c) && D[i + 1] == 0x8d && (D[i + 2] & 0xc7) == 0x05)
                r.Add((ulong)((long)fva + (i - o) + 7 + I32(i + 3)));
        return r;
    }
}

sealed class Prop
{
    public string Name = ""; public int Gen; public int Dim = 1; public ulong Ref; public Prop? Inner, Key, Value, Underlying;
    public string? StructName, EnumName;
}
sealed class Struct { public string Name = ""; public string? Super; public List<Prop> Props = new(); }
sealed class EnumDef { public string Name = ""; public List<(string, long)> Values = new(); }

sealed class Mappings
{
    readonly Pe p;
    public readonly Dictionary<string, Struct> Classes = new(), Structs = new();
    public readonly Dictionary<string, EnumDef> Enums = new();
    readonly Dictionary<ulong, string> classAt = new(), structAt = new(), enumAt = new(); // params table VA -> name
    readonly Dictionary<ulong, string?> fnStruct = new(), fnEnum = new(), fnClass = new();

    public Mappings(byte[] exe) { p = new Pe(exe); Scan(); }

    bool ValidPropArray(ulong arr, int n)
    {
        long o = p.Off(arr); if (o < 0 || o + 8L * n > p.D.Length) return false;
        for (int i = 0; i < n; i++) { long po = p.Off(p.Q(o + 8 * i)); if (po < 0 || po + 64 > p.D.Length || p.Ident(p.Q(po)) == null) return false; }
        return true;
    }
    string? WName(ulong f0, int depth = 0)
    {
        var fs = new List<ulong> { f0 }; fs.AddRange(p.Leas(f0, 64).Where(p.IsCode));
        foreach (var f in fs) foreach (var t in p.Leas(f, 200)) if (!p.IsCode(t)) { var w = p.WStr(t); if (w != null && w != "None") return w; }
        long o = p.Off(f0); if (depth < 3 && o >= 0 && p.D[o] == 0xe9) return WName((ulong)((long)f0 + 5 + p.I32(o + 1)), depth + 1);
        return null;
    }

    void Scan()
    {
        var data = p.Sections.Where(s => s.Name is ".rdata" or ".data").ToList();
        var classRaw = new List<(long o, string name)>(); var structRaw = new List<(long o, string name)>();
        foreach (var s in data)
            for (long o = s.Raw; o < s.Raw + s.RSize - 64; o += 8)
            {
                // FStructParams { OuterFunc, SuperFunc, StructOpsFunc, NameUTF8, PropertyArray, uint16 NumProperties, uint16 SizeOf, ... }
                ulong outer = p.Q(o), sup = p.Q(o + 8), ops = p.Q(o + 16), nmp = p.Q(o + 24), parr = p.Q(o + 32);
                if (p.IsCode(outer) && (sup == 0 || p.IsCode(sup)) && (ops == 0 || p.IsCode(ops)))
                {
                    var nm = p.Ident(nmp); int np = p.U16(o + 40);
                    if (nm != null && ((np == 0 && parr == 0) || (np > 0 && ValidPropArray(parr, np)))) { structRaw.Add((o, nm)); continue; }
                }
                // FClassParams { ClassNoRegisterFunc, ClassConfigNameUTF8, CppClassInfo, DependencySingletonFuncArray, FunctionLinkArray, PropertyArray, ImplementedInterfaceArray, bits, ClassFlags }
                ulong f0 = p.Q(o), cfg = p.Q(o + 8), cpp = p.Q(o + 16), deps = p.Q(o + 24), parr2 = p.Q(o + 40);
                if (!p.IsCode(f0) || cpp == 0 || p.Off(cpp) < 0 || (cfg != 0 && p.Off(cfg) < 0)) continue;
                uint bits = p.U32(o + 56); int ndep = (int)(bits & 0xf), nprop = (int)((bits >> 15) & 0x7ff);
                if (ndep == 0 || deps == 0 || p.Off(deps) < 0) continue;
                if (nprop > 0 ? !ValidPropArray(parr2, nprop) : parr2 != 0) continue;
                var cn = WName(f0); if (cn != null) classRaw.Add((o, cn));
            }
        foreach (var (o, nm) in structRaw) structAt[p.VaOfOff(o)] = nm;
        foreach (var (o, nm) in classRaw) classAt[p.VaOfOff(o)] = nm;
        foreach (var (o, nm) in structRaw)
        {
            int np = p.U16(o + 40); if (Structs.TryGetValue(nm, out var had) && had.Props.Count >= np) continue; // the same name twice: keep the one with its properties
            var st = new Struct { Name = nm, Super = ResolveStruct(p.Q(o + 8)) };
            if (np > 0) st.Props = ReadProps(p.Q(o + 32), np);
            Structs[nm] = st;
        }
        foreach (var (o, nm) in classRaw)
        {
            uint bits = p.U32(o + 56); int nprop = (int)((bits >> 15) & 0x7ff);
            if (Classes.TryGetValue(nm, out var had) && had.Props.Count >= nprop) continue;
            ulong dep0 = p.Q(p.Off(p.Q(o + 24)));
            var st = new Struct { Name = nm, Super = ResolveClass(dep0) };
            if (nprop > 0) st.Props = ReadProps(p.Q(o + 40), nprop);
            Classes[nm] = st;
        }
    }
    string? Resolve(ulong fn, Dictionary<ulong, string?> cache, Dictionary<ulong, string> at)
    {
        if (fn == 0 || !p.IsCode(fn)) return null; if (cache.TryGetValue(fn, out var c)) return c;
        string? r = null;
        foreach (var t in p.Leas(fn, 200)) if (at.TryGetValue(t, out var n)) { r = n; break; }
        if (r == null) foreach (var f in p.Leas(fn, 64).Where(p.IsCode)) { foreach (var t in p.Leas(f, 200)) if (at.TryGetValue(t, out var n)) { r = n; break; } if (r != null) break; }
        long o = p.Off(fn); if (r == null && o >= 0 && p.D[o] == 0xe9) r = Resolve((ulong)((long)fn + 5 + p.I32(o + 1)), cache, at);
        cache[fn] = r; return r;
    }
    string? ResolveStruct(ulong fn) => Resolve(fn, fnStruct, structAt);
    string? ResolveClass(ulong fn) => Resolve(fn, fnClass, classAt) ?? (fn != 0 && p.IsCode(fn) ? WName(fn) : null);
    string? ResolveEnum(ulong fn)
    {
        if (fn == 0 || !p.IsCode(fn)) return null; if (fnEnum.TryGetValue(fn, out var c)) return c;
        string? r = null;
        // FEnumParams { OuterFunc, DisplayNameFunc, NameUTF8, CppTypeUTF8, EnumeratorParams*, uint32 ObjectFlags, int16 NumEnumerators, ... }; enumerator { NameUTF8, int64 Value }
        foreach (var t in p.Leas(fn, 200))
        {
            long o = p.Off(t); if (o < 0 || o + 48 > p.D.Length) continue;
            var nm = p.Ident(p.Q(o + 16)); ulong arr = p.Q(o + 32); int num = (short)p.U16(o + 44); // after uint32 ObjectFlags
            if (nm == null || num <= 0 || num > 4000 || p.Off(arr) < 0) continue;
            var e = new EnumDef { Name = nm }; long ao = p.Off(arr); bool ok = true;
            for (int i = 0; i < num; i++) { var en = p.CStr(p.Q(ao + 16 * i)); if (en == null) { ok = false; break; } e.Values.Add((en, (long)p.Q(ao + 16 * i + 8))); }
            if (!ok) continue; Enums.TryAdd(nm, e); r = nm; break;
        }
        fnEnum[fn] = r; return r;
    }
    List<Prop> ReadProps(ulong arr, int n)
    {
        long ao = p.Off(arr); var flat = new List<Prop>();
        for (int i = 0; i < n; i++)
        {
            long o = p.Off(p.Q(ao + 8 * i));
            // FPropertyParamsBaseWithOffset { NameUTF8, RepNotifyFuncUTF8, PropertyFlags, uint8 Flags(gen), ObjectFlags, Setter, Getter, uint16 ArrayDim, uint16 Offset }, then the type's own field
            var pr = new Prop { Name = p.Ident(p.Q(o)) ?? "None", Gen = p.D[o + 24] & 0x3f, Dim = Math.Max(1, (int)p.U16(o + 48)), Ref = p.Q(o + 56) };
            if (pr.Gen == 25) pr.StructName = ResolveStruct(pr.Ref);
            else if (pr.Gen is 0 or 30) pr.EnumName = ResolveEnum(pr.Ref);
            flat.Add(pr);
        }
        // containers come right after their inner properties: Array/Set/Optional take one, Map two (key last), Enum its UnderlyingType
        var fixd = new List<Prop>();
        foreach (var pr in flat)
        {
            if (pr.Gen is 22 or 24 or 33 && fixd.Count > 0) { pr.Inner = fixd[^1]; fixd.RemoveAt(fixd.Count - 1); }
            else if (pr.Gen == 23 && fixd.Count >= 2) { pr.Key = fixd[^1]; pr.Value = fixd[^2]; fixd.RemoveRange(fixd.Count - 2, 2); }
            else if (pr.Gen == 30 && fixd.Count > 0 && fixd[^1].Name == "UnderlyingType") { pr.Underlying = fixd[^1]; fixd.RemoveAt(fixd.Count - 1); }
            fixd.Add(pr);
        }
        return fixd;
    }

    // ------------------------------------------------------------ .usmap (version 4, uncompressed)
    static readonly Dictionary<int, byte> UsmapType = new()
    {
        [0] = 0, [1] = 23, [2] = 22, [3] = 2, [4] = 21, [5] = 20, [6] = 19, [7] = 18, [10] = 3, [11] = 7, [12] = 1, [13] = 33, [14] = 14, [15] = 15, [16] = 17,
        [17] = 31, [18] = 4, [19] = 12, [20] = 5, [21] = 10, [22] = 8, [23] = 24, [24] = 25, [25] = 9, [26] = 6, [27] = 32, [28] = 13, [29] = 11, [30] = 26, [31] = 27, [32] = 7, [33] = 28,
    };
    public int UnresolvedRefs() { int n = 0; void C(Prop x) { if ((x.Gen == 25 && x.StructName == null) || (x.Gen == 30 && x.EnumName == null) || (x.Gen == 0 && x.Ref != 0 && x.EnumName == null)) n++; foreach (var y in new[] { x.Inner, x.Key, x.Value }) if (y != null) C(y); } foreach (var s in Classes.Values.Concat(Structs.Values)) foreach (var x in s.Props) C(x); return n; }
    public byte[] ToUsmap()
    {
        var names = new List<string>(); var idx = new Dictionary<string, int>();
        int Nm(string? s) { s ??= "None"; if (!idx.TryGetValue(s, out var i)) { i = names.Count; idx[s] = i; names.Add(s); } return i; }
        var body = new MemoryStream(); var w = new BinaryWriter(body);
        void Type(Prop pr)
        {
            if (pr.Gen == 0 && pr.EnumName != null) { w.Write((byte)26); w.Write((byte)0); w.Write(Nm(pr.EnumName)); return; }
            if (pr.Gen == 30) { w.Write((byte)26); if (pr.Underlying != null) Type(pr.Underlying); else w.Write((byte)0); w.Write(Nm(pr.EnumName)); return; }
            w.Write(UsmapType.TryGetValue(pr.Gen, out var t) ? t : (byte)0xFF);
            if (pr.Gen == 25) w.Write(Nm(pr.StructName));
            else if (pr.Gen is 22 or 24 or 33) { if (pr.Inner != null) Type(pr.Inner); else w.Write((byte)0xFF); }
            else if (pr.Gen == 23) { if (pr.Key != null) Type(pr.Key); else w.Write((byte)0xFF); if (pr.Value != null) Type(pr.Value); else w.Write((byte)0xFF); }
        }
        int count = 0;
        foreach (var st in Classes.Values.Concat(Structs.Values))
        {
            w.Write(Nm(st.Name)); w.Write(st.Super != null ? Nm(st.Super) : -1);
            w.Write((ushort)st.Props.Sum(x => x.Dim)); w.Write((ushort)st.Props.Count);
            int i = 0; foreach (var pr in st.Props) { w.Write((ushort)i); w.Write((byte)pr.Dim); w.Write(Nm(pr.Name)); Type(pr); i += pr.Dim; }
            count++;
        }
        var en = new MemoryStream(); var ew = new BinaryWriter(en);
        foreach (var e in Enums.Values) { ew.Write(Nm(e.Name)); ew.Write((ushort)e.Values.Count); foreach (var (n, v) in e.Values) { ew.Write((ulong)v); ew.Write(Nm(n.StartsWith(e.Name + "::") ? n[(e.Name.Length + 2)..] : n)); } /* CUE4Parse adds "Enum::" itself */ }
        var payload = new MemoryStream(); var pw = new BinaryWriter(payload);
        pw.Write(names.Count); foreach (var n in names) { var b = Encoding.UTF8.GetBytes(n); pw.Write((ushort)b.Length); pw.Write(b); }
        pw.Write(Enums.Count); pw.Write(en.ToArray()); pw.Write(count); pw.Write(body.ToArray());
        var outp = new MemoryStream(); var ow = new BinaryWriter(outp);
        ow.Write((ushort)0x30C4); ow.Write((byte)4); ow.Write(0); ow.Write((byte)0); ow.Write((uint)payload.Length); ow.Write((uint)payload.Length); ow.Write(payload.ToArray());
        return outp.ToArray();
    }
}
