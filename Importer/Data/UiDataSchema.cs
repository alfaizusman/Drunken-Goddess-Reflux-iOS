// Property layouts for the `ui` converter: native classes and structs from the mappings, Blueprint classes and user structs
// from their own cooked packages (their property list, serialized after the class's own properties).
using CUE4Parse.MappingsProvider;
using CUE4Parse.UE4.Assets;
namespace Reflux;

sealed class UiSchemas
{
    readonly TypeMappings M; readonly Ctx C;
    readonly Dictionary<string, List<UiProp>> cache = new();
    readonly Dictionary<string, UiPkg?> pkgs = new(StringComparer.OrdinalIgnoreCase);
    readonly Dictionary<string, (string? Parent, List<UiProp> Own)?> bp = new(StringComparer.OrdinalIgnoreCase);
    public UiSchemas(Ctx c) { C = c; M = c.P.MappingsForGame ?? throw new InvalidOperationException("no mappings"); }

    public bool Known(string name) => M.Types.ContainsKey(name) || EngineSuper.ContainsKey(name);
    /// <summary>Engine classes whose parent the mappings made from the exe can miss (their own layouts are empty).</summary>
    static readonly Dictionary<string, string> EngineSuper = new()
    {
        ["MovieScene2DTransformTrack"] = "MovieScenePropertyTrack", ["MovieSceneFloatTrack"] = "MovieScenePropertyTrack", ["MovieSceneColorTrack"] = "MovieScenePropertyTrack",
        ["MovieSceneMarginTrack"] = "MovieScenePropertyTrack", ["MovieSceneBoolTrack"] = "MovieScenePropertyTrack", ["MovieSceneByteTrack"] = "MovieScenePropertyTrack",
        ["MovieSceneVisibilityTrack"] = "MovieSceneBoolTrack", ["MovieSceneNameableTrack"] = "MovieSceneTrack", ["MovieSceneAudioTrack"] = "MovieSceneNameableTrack",
        ["MovieSceneWidgetMaterialTrack"] = "MovieSceneMaterialTrack", ["ContentWidget"] = "PanelWidget", ["UniformGridPanel"] = "PanelWidget",
    };

    /// <summary>A package by its /Game path (or a file path), read once.</summary>
    public UiPkg? Pkg(string path)
    {
        if (pkgs.TryGetValue(path, out var z)) return z;
        string? file = path.EndsWith(".uasset", StringComparison.OrdinalIgnoreCase) ? path : FileOf(path);
        z = null;
        if (file != null && C.P.Files.TryGetValue(file, out var gf))
            try { z = new UiPkg(file, gf.Read(), C.P.LoadPackage(file) as IoPackage); } catch (Exception) { z = null; }
        return pkgs[path] = z;
    }
    string? FileOf(string gamePath)
    {
        // /Game/X -> <project>/Content/X.uasset ; /<Plugin>/X -> .../<Plugin>/Content/X.uasset
        var parts = gamePath.TrimStart('/').Split('/', 2); if (parts.Length < 2) return null;
        string tail = "/Content/" + parts[1] + ".uasset";
        if (parts[0] == "Game") return C.P.Files.Keys.FirstOrDefault(k => k.EndsWith(tail, StringComparison.OrdinalIgnoreCase) && k.IndexOf("/Content/", StringComparison.OrdinalIgnoreCase) == k.Length - tail.Length && !k.Contains("/Plugins/", StringComparison.OrdinalIgnoreCase));
        return C.P.Files.Keys.FirstOrDefault(k => k.EndsWith("/" + parts[0] + tail, StringComparison.OrdinalIgnoreCase));
    }

    /// <summary>The layout of a native class or struct: its own properties first, then its super's.</summary>
    public List<UiProp> Of(string name)
    {
        if (cache.TryGetValue(name, out var l)) return l;
        var L = new List<UiProp>();
        for (string? n = name; n != null;)
        {
            if (!M.Types.TryGetValue(n, out var st)) { if (EngineSuper.TryGetValue(n, out var es)) { n = es; continue; } if (n == name) throw new KeyNotFoundException(name); break; }
            // The mappings list one entry per layout slot (a static array's elements each have their own).
            foreach (var (_, pi) in st.Properties.OrderBy(kv => kv.Key))
                L.Add(FromMapping(pi.Name, pi.MappingType) with { Dim = Math.Max(1, pi.ArraySize ?? 1) });
            n = !string.IsNullOrEmpty(st.SuperType) ? st.SuperType : EngineSuper.GetValueOrDefault(n);
        }
        return cache[name] = Renamed(L);
    }
    /// <summary>Static arrays: the second and later elements are called name@1, name@2 ...</summary>
    static List<UiProp> Renamed(List<UiProp> L)
    {
        var seen = new Dictionary<string, int>(); var o = new List<UiProp>(L.Count);
        foreach (var p in L)
        {
            if (p.Dim > 1) { seen.TryGetValue(p.Name, out int i); seen[p.Name] = i + 1; o.Add(i > 0 ? p with { Name = $"{p.Name}@{i}" } : p); }
            else o.Add(p);
        }
        return o;
    }
    static string T(string t) => t.EndsWith("Property") ? t[..^8] : t;
    static UiProp FromMapping(string name, PropertyType t)
    {
        var ty = T(t.Type);
        if (ty == "Byte" && t.EnumName != null) return new UiProp(name, "Enum", Under: "Byte");
        return ty switch
        {
            "Struct" => new UiProp(name, ty, Struct: t.StructType),
            "Array" or "Set" or "Optional" => new UiProp(name, ty, Inner: FromMapping("_", t.InnerType!)),
            "Map" => new UiProp(name, ty, Key: FromMapping("_", t.InnerType!), Value: FromMapping("_", t.ValueType!)),
            "Enum" => new UiProp(name, ty, Under: t.InnerType != null ? T(t.InnerType.Type) : "Byte"),
            _ => new UiProp(name, ty),
        };
    }

    // ------------------------------------------------------------------ Blueprint classes and user structs
    /// <summary>The layout of a class or struct named by an object index in a package: native (mappings) or cooked in its package.</summary>
    public List<UiProp> OfRef(UiPkg z, ulong v)
    {
        var (kind, text) = z.Resolve(v);
        if (kind == 1 && text != null) return Of(text);
        if (kind == 2 && text != null) return OfPackage(text);
        throw new KeyNotFoundException($"class {kind} {text}");
    }
    /// <summary>The layout of the Blueprint class (or user struct) in a package: its own properties, then its parent's.</summary>
    public List<UiProp> OfPackage(string path)
    {
        if (cache.TryGetValue("pkg:" + path, out var l)) return l;
        var z = Pkg(path) ?? throw new KeyNotFoundException(path);
        var (own, sup) = Cooked(z);
        var L = new List<UiProp>(own);
        if (sup != null) L.AddRange(OfRef(z, sup.Value));
        return cache["pkg:" + path] = Renamed(L);
    }
    /// <summary>The name of a package's Blueprint class's parent (a native class, or another Blueprint's class).</summary>
    public string? ParentOf(UiPkg z)
    {
        var e = TypeExport(z); if (e == null) return null;
        var r = new UiReader(e.Data, z, this); SkipToStruct(z, e, r); int s = r.I32();
        if (s >= 0) return null; var (kind, text) = z.Resolve(z.Imports[-s - 1]);
        if (kind == 1) return text;
        if (kind == 2 && text != null && Pkg(text) is { } pz && TypeExport(pz) is { } pe) return pe.Name;
        return text;
    }
    /// <summary>The package's class (or struct) export: the one named after the package (+ "_C" for classes).</summary>
    public static UiExport? TypeExport(UiPkg z)
    {
        var nm = z.Path.Split('/').Last(); if (nm.EndsWith(".uasset", StringComparison.OrdinalIgnoreCase)) nm = nm[..^7];
        return z.Exports.FirstOrDefault(e => e.Name == nm + "_C") ?? z.Exports.FirstOrDefault(e => e.Name == nm);
    }
    void SkipToStruct(UiPkg z, UiExport e, UiReader r)
    {
        var (kind, cls) = z.Resolve(e.Cls);
        if (kind != 1 || cls == null) throw new InvalidDataException("type export of unknown class");
        var v = r.Props(Of(cls)); if (v.ContainsKey("_partial")) throw new InvalidDataException("class properties ran past layout");
        if (r.I32() != 0) r.P += 16; // object guid
    }
    (List<UiProp> Own, ulong? Super) Cooked(UiPkg z)
    {
        var e = TypeExport(z) ?? throw new KeyNotFoundException("no class in " + z.Path);
        var r = new UiReader(e.Data, z, this); SkipToStruct(z, e, r);
        int sup = r.I32(); int nch = r.I32(); r.P += 4 * nch;
        int n = r.I32(); var own = new List<UiProp>();
        for (int i = 0; i < n; i++)
        {
            var ty = r.FName(); var p = Field(r, z, ty);
            if (p.Name == "UberGraphFrame") p = p with { Name = "Uber" };
            for (int k = 0; k < Math.Max(1, p.Dim); k++) own.Add(p);
        }
        return (own, sup < 0 ? z.Imports[-sup - 1] : null);
    }
    UiProp? Single(UiReader r, UiPkg z) { var ty = r.FName(); return ty == "None" ? null : Field(r, z, ty); }
    /// <summary>One cooked FProperty: name, flags, size, property flags, replication, then what its kind adds.</summary>
    UiProp Field(UiReader r, UiPkg z, string type)
    {
        var name = r.FName(); r.U32(); /* object flags */ int dim = 1; r.I32(); /* element size (no array dimension in this engine version's cooked layout) */
        r.P += 8 + 2; r.FName(); r.U8();
        var t = T(type);
        switch (t)
        {
            case "Bool": r.P += 6; return new UiProp(name, t, Dim: dim);
            case "Byte": { int en = r.I32(); return new UiProp(name, en != 0 ? "Enum" : "Byte", Dim: dim); }
            case "Enum": { r.I32(); var u = Single(r, z); return new UiProp(name, t, Under: u != null ? u.Type : "Byte", Dim: dim); }
            case "Object": case "WeakObject": case "LazyObject": case "SoftObject": case "Interface": r.I32(); return new UiProp(name, t, Dim: dim);
            case "Class": case "SoftClass": r.I32(); r.I32(); return new UiProp(name, t, Dim: dim);
            case "Struct": { int s = r.I32(); return new UiProp(name, t, Struct: StructName(z, s), Dim: dim); }
            case "Array": case "Set": case "Optional": return new UiProp(name, t, Inner: Single(r, z), Dim: dim);
            case "Map": { var k = Single(r, z); var v = Single(r, z); return new UiProp(name, t, Key: k, Value: v, Dim: dim); }
            case "Delegate": case "MulticastInlineDelegate": case "MulticastSparseDelegate": case "MulticastDelegate": r.I32(); return new UiProp(name, t, Dim: dim);
            case "FieldPath": r.FName(); return new UiProp(name, t, Dim: dim);
            default: return new UiProp(name, t, Dim: dim);
        }
    }
    /// <summary>A struct's name: native, or a user struct registered under its package path.</summary>
    string? StructName(UiPkg z, int s)
    {
        if (s >= 0) return null;
        var (kind, text) = z.Resolve(z.Imports[-s - 1]);
        if (kind == 1) return text;
        if (kind == 2 && text != null) { var key = "pkg:" + text; if (!cache.ContainsKey(key)) try { OfPackage(text); } catch (Exception) { return null; } if (!M.Types.ContainsKey(key)) UserStructs[key] = cache[key]; return key; }
        return null;
    }
    public readonly Dictionary<string, List<UiProp>> UserStructs = new();
}
