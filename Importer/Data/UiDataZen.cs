// The raw side of the `ui` converter: a cooked (zen / IoStore) package's name map, imports and export payloads, and Unreal's
// "unversioned" property encoding, decoded with the layouts from the mappings (native classes) or from the package's own
// cooked class (Blueprint classes, whose property lists CUE4Parse cannot read in this engine version).
using System.Buffers.Binary;
using System.Text;
using CUE4Parse.UE4.Assets;
using CUE4Parse.UE4.IO.Objects;
using Newtonsoft.Json.Linq;
namespace Reflux;

/// <summary>One property slot of an unversioned layout (static arrays take one slot per element).</summary>
sealed record UiProp(string Name, string Type, string? Struct = null, UiProp? Inner = null, UiProp? Key = null, UiProp? Value = null, string Under = "Byte", int Dim = 1);

sealed class UiExport
{
    public required string Name; public ulong Off, Size; public ulong Outer, Cls, Super, Tmpl;
    public required byte[] Data;
}

/// <summary>A zen package: header, names, imports, exports.</summary>
sealed class UiPkg
{
    public readonly byte[] D; public readonly string Path; public readonly List<string> Names = new(); public readonly List<UiExport> Exports = new();
    public readonly List<string> ImpPkgs = new(); public readonly ulong[] Imports; public readonly IoPackage? Io;
    public UiPkg(string path, byte[] d, IoPackage? io)
    {
        Path = path; D = d; Io = io;
        if (I32(0) != 0) throw new InvalidDataException("versioned zen package");
        uint headerSize = U32(4); int oImports = I32(28), oExports = I32(32), oBundles = I32(36), oImpNames = I32(48);
        int p = 60; Names.AddRange(NameBatch(ref p));
        int n = (oBundles - oExports) / 72; ulong baseOff = ulong.MaxValue;
        for (int i = 0; i < n; i++)
        {
            int o = oExports + 72 * i;
            var e = new UiExport { Off = Q(o), Size = Q(o + 8), Name = Name(U32(o + 16), U32(o + 20)), Outer = Q(o + 24), Cls = Q(o + 32), Super = Q(o + 40), Tmpl = Q(o + 48), Data = Array.Empty<byte>() };
            Exports.Add(e); baseOff = Math.Min(baseOff, e.Off);
        }
        foreach (var e in Exports) { long pos = headerSize + (long)(e.Off - baseOff); e.Data = d.AsSpan((int)pos, (int)e.Size).ToArray(); }
        Imports = new ulong[(oExports - oImports) / 8];
        for (int i = 0; i < Imports.Length; i++) Imports[i] = Q(oImports + 8 * i);
        // The imported packages' names: a name batch, then each name's number.
        try
        {
            int q = oImpNames; var names = NameBatch(ref q);
            for (int i = 0; i < names.Count; i++) { int num = q + 4 <= d.Length ? I32(q) : 0; q += 4; ImpPkgs.Add(num == 0 ? names[i] : $"{names[i]}_{num - 1}"); }
        }
        catch (Exception) { }
    }
    List<string> NameBatch(ref int p)
    {
        uint cnt = U32(p); p += 16; p += 8 * (int)cnt; var hd = new ushort[cnt];
        for (int i = 0; i < cnt; i++) hd[i] = BinaryPrimitives.ReadUInt16BigEndian(D.AsSpan(p + 2 * i)); p += 2 * (int)cnt;
        var L = new List<string>((int)cnt);
        foreach (var h in hd)
        {
            int len = h & 0x7fff;
            if ((h & 0x8000) != 0) { p += p & 1; L.Add(Encoding.Unicode.GetString(D, p, 2 * len)); p += 2 * len; }
            else { L.Add(Encoding.Latin1.GetString(D, p, len)); p += len; }
        }
        return L;
    }
    public string Name(uint idx, uint num) { idx &= 0x3fffffff; var s = idx < Names.Count ? Names[(int)idx] : $"?{idx}"; return num == 0 ? s : $"{s}_{num - 1}"; }
    int I32(int o) => BinaryPrimitives.ReadInt32LittleEndian(D.AsSpan(o));
    uint U32(int o) => BinaryPrimitives.ReadUInt32LittleEndian(D.AsSpan(o));
    ulong Q(int o) => BinaryPrimitives.ReadUInt64LittleEndian(D.AsSpan(o));

    /// <summary>What a package object index (import map entry or an export's class) names: (kind, text). kind 0 export, 1 script, 2 package.</summary>
    public (int Kind, string? Text) Resolve(ulong v)
    {
        int kind = (int)(v >> 62);
        if (kind == 2) { int pk = (int)((v >> 32) & 0x3fffffff); return (2, pk < ImpPkgs.Count ? ImpPkgs[pk] : pk.ToString()); }
        if (kind == 1)
        {
            try { return (1, Io?.ResolveObjectIndex(new FPackageObjectIndex(v))?.Name.Text); } catch (Exception) { return (1, null); }
        }
        if (kind == 0) return (0, (int)v < Exports.Count ? Exports[(int)v].Name : null);
        return (3, null);
    }
}

/// <summary>Reads unversioned properties the way the project's first (Python) reader did, so the layouts come out the same.</summary>
sealed class UiReader
{
    public readonly byte[] B; public int P; readonly UiPkg Z; readonly UiSchemas S;
    public UiReader(byte[] b, UiPkg z, UiSchemas s) { B = b; Z = z; S = s; }
    public int I32() { var v = BinaryPrimitives.ReadInt32LittleEndian(B.AsSpan(P)); P += 4; return v; }
    public uint U32() { var v = BinaryPrimitives.ReadUInt32LittleEndian(B.AsSpan(P)); P += 4; return v; }
    public ushort U16() { var v = BinaryPrimitives.ReadUInt16LittleEndian(B.AsSpan(P)); P += 2; return v; }
    public byte U8() { Need(1); return B[P++]; }
    public float F32() { var v = BinaryPrimitives.ReadSingleLittleEndian(B.AsSpan(P)); P += 4; return v; }
    public double F64() { var v = BinaryPrimitives.ReadDoubleLittleEndian(B.AsSpan(P)); P += 8; return v; }
    void Need(int n) { if (P + n > B.Length) throw new InvalidDataException($"read past end at {P}"); }
    public string FName() { Need(8); uint i = U32(), n = U32(); return Z.Name(i, n); }
    public string FStr()
    {
        int n = I32(); if (n == 0) return "";
        if (n > 0) { Need(n); var s = Encoding.UTF8.GetString(B, P, n - 1); P += n; return s; }
        Need(-2 * n); var u = Encoding.Unicode.GetString(B, P, -2 * n - 2); P += -2 * n; return u;
    }

    public static double R5(double x) => Math.Round(x, 5, MidpointRounding.ToEven);
    static JToken Num(double x) => new JValue(R5(x));

    /// <summary>An object reference as the layouts write it: {"$": export}, an imported package's path, or a native class/struct name.</summary>
    public JToken Ref()
    {
        int i = I32();
        if (i == 0) return JValue.CreateNull();
        if (i > 0) return new JObject { ["$"] = i - 1 };
        ulong v = Z.Imports[-i - 1]; var (kind, text) = Z.Resolve(v);
        if (kind == 2) return new JValue(text);
        return text != null && S.Known(text) ? new JValue(text) : JValue.CreateNull();
    }

    JToken Text()
    {
        U32(); sbyte ht = (sbyte)U8();
        if (ht == -1) { int has = I32(); return has != 0 ? new JObject { ["inv"] = FStr() } : new JValue(""); }
        if (ht == 0) { var ns = FStr(); var k = FStr(); var s = FStr(); return new JObject { ["ns"] = ns, ["key"] = k, ["src"] = s }; }
        if (ht == 11) { var t = FName(); var k = FStr(); return new JObject { ["table"] = t, ["key"] = k }; }
        throw new InvalidDataException($"text history {ht} at {P}");
    }
    string Soft() { var pk = FName(); var an = FName(); var sub = FStr(); return $"{pk}.{an}" + (sub.Length > 0 ? $":{sub}" : ""); }

    public JToken Value(UiProp pr)
    {
        switch (pr.Type)
        {
            case "Bool": return new JValue(U8() != 0);
            case "Byte": return new JValue(U8());
            case "Enum":
                return pr.Under switch { "Int" => new JValue(I32()), "Int8" => new JValue((sbyte)U8()), "UInt16" => new JValue(U16()), "Int16" => new JValue((short)U16()), "UInt32" => new JValue(U32()), "Int64" => new JValue(BitConverter.ToInt64(Take(8))), _ => new JValue(U8()) };
            case "Int8": return new JValue((sbyte)U8());
            case "Int16": return new JValue((short)U16());
            case "UInt16": return new JValue(U16());
            case "Int": return new JValue(I32());
            case "UInt32": return new JValue(U32());
            case "Int64": return new JValue(BitConverter.ToInt64(Take(8)));
            case "UInt64": return new JValue(BitConverter.ToUInt64(Take(8)));
            case "Float": return Num(Math.Round((double)F32(), 6, MidpointRounding.ToEven));
            case "Double": case "LWCReal": return Num(F64());
            case "Name": return new JValue(FName());
            case "Str": return new JValue(FStr());
            case "Text": return Text();
            case "Object": case "Class": case "WeakObject": case "Interface": case "LazyObject": return Ref();
            case "SoftObject": case "SoftClass": return new JValue(Soft());
            case "Array": case "Set":
                {
                    if (pr.Type == "Set") I32();
                    int n = I32(); var a = new JArray(); if (n < 0 || n > B.Length) throw new InvalidDataException($"bad count {n}");
                    for (int k = 0; k < n; k++) a.Add(Value(pr.Inner ?? throw new InvalidDataException("no inner")));
                    return a;
                }
            case "Map":
                {
                    I32(); int n = I32(); var a = new JArray(); if (n < 0 || n > B.Length) throw new InvalidDataException($"bad count {n}");
                    for (int k = 0; k < n; k++)
                    {
                        JToken key = pr.Key!.Type == "Enum" ? new JValue(FName()) : Value(pr.Key);
                        a.Add(new JArray(key, Value(pr.Value!)));
                    }
                    return a;
                }
            case "Struct": return Struct(pr.Struct);
            case "Optional": return U8() != 0 ? Value(pr.Inner!) : JValue.CreateNull();
            case "Delegate": { int o = I32(); return new JArray(o, FName()); }
            case "MulticastInlineDelegate": case "MulticastSparseDelegate": case "MulticastDelegate":
                { int n = I32(); var a = new JArray(); for (int k = 0; k < n; k++) { int o = I32(); a.Add(new JArray(o, FName())); } return a; }
            case "FieldPath": { int n = I32(); var a = new JArray(); for (int k = 0; k < n; k++) a.Add(FName()); I32(); return a; }
        }
        throw new InvalidDataException($"type {pr.Type}");
    }
    byte[] Take(int n) { Need(n); var b = B.AsSpan(P, n).ToArray(); P += n; return b; }
    JArray Floats(int n) { var a = new JArray(); for (int i = 0; i < n; i++) a.Add(Num(F32())); return a; }
    JArray Doubles(int n) { var a = new JArray(); for (int i = 0; i < n; i++) a.Add(Num(F64())); return a; }

    public JToken Struct(string? s)
    {
        switch (s)
        {
            case "MovieSceneFrameRange": { var a = new JArray(U8(), I32()); var b = new JArray(U8(), I32()); return new JArray(a, b); }
            case "MovieSceneFloatChannel": return FloatChannel();
            case "Vector4": case "Quat": case "Plane": return Doubles(4);
            case "Vector4f": return Floats(4);
            case "DeprecateSlateVector2D": case "Vector2f": return Floats(2);
            case "GameplayTag": return new JValue(FName());
            case "GameplayTagContainer": { int n = I32(); var a = new JArray(); for (int i = 0; i < n; i++) a.Add(FName()); return a; }
            case "SoftObjectPath": case "SoftClassPath": return new JValue(Soft());
            case "TopLevelAssetPath": { var a = FName(); var b = FName(); return new JValue($"{a}.{b}"); }
            case "Vector": case "Rotator": return Doubles(3);
            case "Vector2D": return Doubles(2);
            case "LinearColor": return Floats(4);
            case "Color": return new JArray(U8(), U8(), U8(), U8());
            case "IntPoint": return new JArray(I32(), I32());
            case "Guid": return new JArray(U32(), U32(), U32(), U32());
            case "FrameNumber": return new JValue(I32());
            case "InstancedStruct":
                {
                    var rf = Ref(); int size = I32(); int end = P + size;
                    string? nm = rf.Type == JTokenType.String ? (string?)rf : null;
                    var o = new JObject { ["_struct"] = nm };
                    if (nm != null && size > 0) { try { foreach (var kv in Props(S.Of(nm))) o[kv.Key] = kv.Value; } catch (Exception ex) { o["_error"] = ex.Message; } }
                    else if (size > 0) o["_raw"] = Convert.ToHexString(B, P, size).ToLowerInvariant();
                    P = end; return o;
                }
            case null: throw new InvalidDataException("unknown struct");
        }
        return Props(S.Of(s));
    }

    JObject FloatChannel()
    {
        U8(); U8(); I32(); int n = I32(); var times = new JArray(); for (int i = 0; i < n; i++) times.Add(I32());
        int sz = I32(); int n2 = I32(); var vals = new JArray();
        for (int i = 0; i < n2; i++)
        {
            var b = Take(sz); float val = BitConverter.ToSingle(b, 0), at = BitConverter.ToSingle(b, 4), lt = BitConverter.ToSingle(b, 8);
            vals.Add(new JArray(Num(val), sz >= 24 ? b[21] : 0, Num(at), Num(lt), Convert.ToHexString(b, 20, sz - 20).ToLowerInvariant()));
        }
        float d = F32(); int h = I32(); int nu = I32(), de = I32(); I32();
        return new JObject { ["times"] = times, ["vals"] = vals, ["default"] = h != 0 ? Num(d) : JValue.CreateNull(), ["rate"] = de != 0 ? Num((double)nu / de) : new JValue(0) };
    }

    /// <summary>Unversioned properties: a fragment header, a zero mask, then the values of the properties present.</summary>
    public JObject Props(IReadOnlyList<UiProp> props)
    {
        var frags = new List<(int Skip, bool Zeros, int Num)>();
        while (true)
        {
            Need(2); int v = U16(); frags.Add((v & 0x7f, (v & 0x80) != 0, v >> 9));
            if ((v & 0x100) != 0) break;
        }
        int nz = frags.Where(f => f.Zeros).Sum(f => f.Num);
        System.Numerics.BigInteger mask = 0;
        if (nz > 0)
        {
            if (nz <= 8) mask = U8(); else if (nz <= 16) mask = U16();
            else { int w = (nz + 31) / 32; for (int i = 0; i < w; i++) mask |= (System.Numerics.BigInteger)U32() << (32 * i); }
        }
        var o = new JObject(); int idx = 0, zbit = 0;
        foreach (var (skip, zeros, num) in frags)
        {
            idx += skip;
            for (int k = 0; k < num; k++)
            {
                if (idx >= props.Count) { o["_partial"] = $"stopped at schema index {idx}"; return o; }
                var pr = props[idx]; bool isz = false;
                if (zeros) { isz = ((mask >> zbit) & 1) != 0; zbit++; }
                o[pr.Name] = isz ? new JValue(0) : Value(pr);
                idx++;
            }
        }
        return o;
    }
}
