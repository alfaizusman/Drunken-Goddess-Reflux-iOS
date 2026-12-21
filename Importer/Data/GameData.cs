// Data/Game/**.json: the game's own data assets (drinks, tricks, souls, levels, Femme's animations, tables ...) from the
// Gameplay and EventScript folders, one JSON file per object, in the shape the old decoder wrote them:
//  - Which objects: every object whose class is one of the game's own C++ classes (module named like the content
//    folder) plus every DataTable. Scene scripts (handled by the "scripts" converter) and ability-system
//    components (runtime state, no data) are skipped.
//  - File: <folder>/<asset>.json for the package's main object, <folder>/<asset>__<object>.json for the others.
//  - Values: "type" = class name; enums by value name; text in English; references by object name
//    (data assets with a name text get " (English name)"); game-class subobjects of the same package written inline;
//    a property the package stores as "zero" is written 0 (or null for strings, names, texts, structs and containers).
using CUE4Parse.UE4.Assets.Exports;
using CUE4Parse.UE4.Assets.Exports.Engine;
using CUE4Parse.UE4.Assets.Objects;
using CUE4Parse.UE4.Assets.Objects.Properties;
using CUE4Parse.UE4.Objects.UObject;
using Newtonsoft.Json;
using Newtonsoft.Json.Linq;
namespace Reflux;

public static partial class GameData
{
    static readonly string[] Folders = { "Gameplay", "EventScript" };

    public static void Build(Ctx c)
    {
        var g = new GameDataWriter(c);
        int n = 0;
        foreach (var folder in Folders)
            foreach (var pkg in c.Packages(GameDataWriter.Content + GameDataWriter.Root + "/" + folder))
                n += g.Package(pkg);
        c.Log($"game: {n} files");
    }
}

sealed partial class GameDataWriter
{
    /// <summary>The game's content folder; its C++ module has the same name.</summary>
    public const string Root = "Bacchus";
    public const string Content = "PUKEY_GODDESS_SHOT_TRICK/Content/";
    const string GameModule = "/Script/" + Root;
    readonly Ctx c;
    public GameDataWriter(Ctx c) { this.c = c; }

    // ---------- which objects ----------
    static string ClassPath(UObject e) => e.Class?.GetPathName() ?? "";
    bool IsGameClass(UObject e) => ClassPath(e).StartsWith(GameModule + ".", StringComparison.Ordinal);
    bool Wanted(UObject e)
    {
        if (e is UDataTable) return true;
        if (!IsGameClass(e)) return false;
        return !DerivesFrom(e.ExportType, "AbilitySystemComponent");
    }
    bool DerivesFrom(string cls, string baseName)
    {
        var types = c.P.MappingsForGame?.Types;
        for (int i = 0; i < 64 && cls != null; i++)
        {
            if (cls == baseName) return true;
            if (types == null || !types.TryGetValue(cls, out var s)) return false;
            cls = s.SuperType!;
        }
        return false;
    }

    public int Package(string pkg)
    {
        IReadOnlyList<UObject> ex;
        try { ex = c.Exports(pkg); } catch (Exception e) { c.Log($"game: {pkg}: {e.Message}"); return 0; }
        var main = MainOf(ex);
        if (main != null && main.ExportType == "CBS_ScriptAsset") return 0; // scene scripts: the "scripts" converter
        int n = 0;
        foreach (var e in ex)
        {
            if (!Wanted(e)) continue;
            var pkgPath = e.Owner!.Name; // /Game/<Root>/X/Y/Asset
            var rel = pkgPath.Substring(("/Game/" + Root + "/").Length);
            var dir = rel.Contains('/') ? rel[..rel.LastIndexOf('/')] : "";
            var asset = rel[(rel.LastIndexOf('/') + 1)..];
            var file = e == main ? e.Name : asset + "__" + e.Name;
            var j = new JObject { ["type"] = e.ExportType };
            foreach (var (k, v) in ObjectProps(e)) j[k] = v;
            c.Write("Game/" + (dir.Length > 0 ? dir + "/" : "") + file + ".json", j.ToString(Formatting.Indented));
            n++;
        }
        return n;
    }

    static UObject? MainOf(IReadOnlyList<UObject> ex)
    {
        var asset = ex.Count > 0 ? ex[0].Owner!.Name.Split('/')[^1] : "";
        return ex.FirstOrDefault(e => string.Equals(e.Name, asset, StringComparison.OrdinalIgnoreCase));
    }

    // ---------- values ----------
    JObject Props(IEnumerable<FPropertyTag> props)
    {
        var o = new JObject();
        foreach (var p in props)
        {
            var name = p.Name.Text;
            o[name] = p.Size == 0 ? ZeroOf(p.PropertyType.Text) : Value(p.Tag, p.TagData);
        }
        return o;
    }
    static JToken ZeroOf(string type) => type switch
    {
        "StructProperty" or "ArrayProperty" or "MapProperty" or "SetProperty" or "StrProperty" or "NameProperty" or "TextProperty" => JValue.CreateNull(),
        _ => new JValue(0),
    };

    static double R6(double d) => Math.Round(d, 6, MidpointRounding.ToEven);

    JToken Value(FPropertyTagType? t, FPropertyTagData? td, bool inContainer = false)
    {
        switch (t)
        {
            case null: return JValue.CreateNull();
            case BoolProperty b: return new JValue(b.Value);
            case ByteProperty b:
                {
                    if (b.GenericValue is FName fn) return new JValue(AfterColons(fn.Text));
                    var en = td?.EnumName;
                    if (!string.IsNullOrEmpty(en) && en != "None") return EnumByValue(en, b.Value);
                    return new JValue(b.Value);
                }
            case EnumProperty e: return new JValue(AfterColons(e.Value.Text));
            case IntProperty i: return new JValue(i.Value);
            case Int8Property i: return new JValue(i.Value);
            case Int16Property i: return new JValue(i.Value);
            case Int64Property i: return new JValue(i.Value);
            case UInt16Property i: return new JValue(i.Value);
            case UInt32Property i: return new JValue(i.Value);
            case UInt64Property i: return new JValue(i.Value);
            case FloatProperty f: return new JValue(R6(f.Value));
            case DoubleProperty d: return new JValue(R6(d.Value));
            case StrProperty s: return new JValue(s.Value);
            case NameProperty n: return new JValue(n.Value.Text);
            case TextProperty tx: return new JValue(Text(tx.Value));
            case ObjectProperty o: return Ref(o.Value);
            case InterfaceProperty ip: return Ref(ip.Value?.Object);
            case SoftObjectProperty so: return Soft(so.Value);
            case ArrayProperty a: return new JArray(a.Value!.Properties.Select(x => Value(x, a.Value.InnerTagData, true)));
            case SetProperty s: return new JArray(s.Value!.Properties.Select(x => Value(x, td?.InnerTypeData, true)));
            case MapProperty m:
                {
                    var o = new JObject();
                    foreach (var (k, v) in m.Value!.Properties)
                    {
                        var kv = Value(k, td?.InnerTypeData, true);
                        var key = kv.Type is JTokenType.String or JTokenType.Integer ? kv.ToString() : PyDump(kv);
                        o[key] = Value(v, td?.ValueTypeData, true);
                    }
                    return o;
                }
            case StructProperty sp: return Struct(sp.Value?.StructType, td?.StructType);
            default:
                c.Log($"game: unhandled {t.GetType().Name}");
                return JToken.FromObject(t.GenericValue ?? "");
        }
    }

    static string AfterColons(string s) { var i = s.LastIndexOf("::", StringComparison.Ordinal); return i >= 0 ? s[(i + 2)..] : s; }

    JToken EnumByValue(string en, byte v)
    {
        var enums = c.P.MappingsForGame?.Enums;
        if (enums != null && enums.TryGetValue(en, out var vals))
            foreach (var (val, name) in vals) if (val == v) return new JValue(AfterColons(name));
        return new JValue(v);
    }

    JToken Struct(object? s, string? structType)
    {
        switch (s)
        {
            case null: return JValue.CreateNull();
            case FStructFallback f when structType == "GameplayTag": return f.Properties.FirstOrDefault(x => x.Name.Text == "TagName")?.Tag is NameProperty tn ? new JValue(tn.Value.Text) : JValue.CreateNull();
            case FStructFallback f: return Props(f.Properties);
            case FInstancedStruct i:
                {
                    var props = (i.NonConstStruct as FStructFallback)?.Properties ?? new();
                    var o = new JObject { ["_type"] = InstancedStructName(props) };
                    foreach (var (k, v) in Props(props)) o[k] = v;
                    return o;
                }
            case CUE4Parse.UE4.Objects.GameplayTags.FGameplayTagContainer gc: return new JArray(gc.GameplayTags.Select(x => x.TagName.Text));
            case CUE4Parse.UE4.Objects.GameplayTags.FGameplayTag gt: return new JValue(gt.TagName.Text);
            case FSoftObjectPath sp: return Soft(sp);
            default:
                {
                    // native structs (vectors, colours ...): their fields, floats rounded like the rest
                    var j = JToken.FromObject(s);
                    if (j is JObject jo) jo.Remove("Hex"); // FColor: CUE4Parse adds its hex form
                    return RoundAll(j);
                }
        }
    }

    static JToken RoundAll(JToken j)
    {
        if (j is JValue v && v.Type == JTokenType.Float) return new JValue(R6(v.Value<double>()));
        if (j is JObject o) { var r = new JObject(); foreach (var p in o.Properties()) r[p.Name] = RoundAll(p.Value); return r; }
        if (j is JArray a) return new JArray(a.Select(RoundAll));
        return j;
    }

    static string PyDump(JToken t) => t switch
    {
        JObject o => "{" + string.Join(", ", o.Properties().Select(p => JsonConvert.ToString(p.Name) + ": " + PyDump(p.Value))) + "}",
        JArray a => "[" + string.Join(", ", a.Select(PyDump)) + "]",
        JValue { Type: JTokenType.Null } => "null",
        JValue { Type: JTokenType.Boolean } b => (bool)b ? "true" : "false",
        _ => t.ToString(Formatting.None),
    };

    // ---------- references ----------
    JToken Ref(FPackageIndex? i)
    {
        if (i == null || i.IsNull) return JValue.CreateNull();
        var r = i.ResolvedObject;
        if (r == null) return JValue.CreateNull();
        if (i.IsExport)
        {
            var obj = r.Object?.Value;
            if (obj != null && obj.Outer != null && IsGameClass(obj) && obj is not UDataTable)
            {
                var o = new JObject { ["_object"] = obj.Name, ["_type"] = obj.ExportType };
                foreach (var (k, v) in ObjectProps(obj)) o[k] = v;
                return o;
            }
            return new JValue(r.Name.Text);
        }
        var path = r.GetPathName();
        if (path.StartsWith("/Script/", StringComparison.Ordinal)) return new JValue(path["/Script/".Length..].Replace('.', '/'));
        return new JValue(Named(path, r.Name.PlainText)); // the old decoder dropped the number of imported names
    }

    JToken Soft(FSoftObjectPath p)
    {
        var s = p.AssetPathName.Text;
        if (string.IsNullOrEmpty(s) || s == "None") return JValue.CreateNull();
        var name = s.Contains('.') ? s[(s.LastIndexOf('.') + 1)..] : s[(s.LastIndexOf('/') + 1)..];
        if (!string.IsNullOrEmpty(p.SubPathString)) name += ":" + p.SubPathString;
        return new JValue(Named(s, name));
    }

    // "Asset (English name)" for data assets with a name text, like the old decoder's output.
    readonly Dictionary<string, string?> names = new();
    string Named(string objectPath, string name)
    {
        var pkg = objectPath.Contains('.') ? objectPath[..objectPath.LastIndexOf('.')] : objectPath;
        if (!pkg.StartsWith("/Game/" + Root + "/", StringComparison.Ordinal)) return name;
        if (!names.TryGetValue(pkg, out var dn))
        {
            dn = null;
            try
            {
                var file = "PUKEY_GODDESS_SHOT_TRICK/Content/" + pkg["/Game/".Length..] + ".uasset";
                if (c.P.Files.ContainsKey(file))
                {
                    var ex = c.Exports(file); var main = MainOf(ex);
                    if (main != null && IsGameClass(main))
                        foreach (var p in main.Properties)
                            if (p.Name.Text.EndsWith("Name", StringComparison.Ordinal) && p.Tag is TextProperty tp && p.Size > 0) { dn = Text(tp.Value); break; }
                }
            }
            catch { }
            names[pkg] = dn;
        }
        return dn != null && pkg.EndsWith("/" + name, StringComparison.Ordinal) ? $"{name} ({dn})" : name;
    }

    // ---------- text ----------
    readonly Dictionary<string, Dictionary<string, string>?> tables = new();
    string Text(CUE4Parse.UE4.Objects.Core.i18N.FText? t)
    {
        switch (t?.TextHistory)
        {
            case null: return "";
            case CUE4Parse.UE4.Objects.Core.i18N.FTextHistory.None n: return n.CultureInvariantString ?? "";
            case CUE4Parse.UE4.Objects.Core.i18N.FTextHistory.Base b: return b.SourceString ?? "";
            case CUE4Parse.UE4.Objects.Core.i18N.FTextHistory.StringTableEntry s:
                {
                    var tbl = Table(s.TableId.Text);
                    return tbl != null && tbl.TryGetValue(s.Key, out var en) ? en : $"[{s.TableId.Text}:{s.Key}]";
                }
            default: return t.Text ?? "";
        }
    }

    /// <summary>English lines of one of the game's text tables (an asset of that name under the content folder).</summary>
    Dictionary<string, string>? Table(string id)
    {
        if (tables.TryGetValue(id, out var d)) return d;
        d = null;
        var file = c.P.Files.Keys.FirstOrDefault(k => k.StartsWith(Content + Root + "/", StringComparison.OrdinalIgnoreCase) && k.EndsWith("/" + id + ".uasset", StringComparison.OrdinalIgnoreCase));
        if (file != null)
        {
            var ex = c.Exports(file).FirstOrDefault(e => e.Name == id);
            var langs = ex?.GetOrDefault<string[]>("Languages");
            int en = langs == null ? -1 : Array.IndexOf(langs, "en");
            var rows = ex?.GetOrDefault<FStructFallback[]>("LocalizeTexts");
            if (en >= 0 && rows != null)
            {
                d = new();
                foreach (var r in rows)
                {
                    var texts = r.GetOrDefault<string[]>("Texts");
                    d[r.GetOrDefault<string>("Key")] = texts != null && en < texts.Length ? texts[en] : "";
                }
            }
        }
        return tables[id] = d;
    }
}
