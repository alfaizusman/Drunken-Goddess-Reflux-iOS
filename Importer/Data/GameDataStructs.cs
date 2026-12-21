// Which struct an instanced struct holds: CUE4Parse reads its fields but keeps no type name, so the name is read back
// from the object's serialized bytes (an instanced struct starts with the struct's import index and its size).
using CUE4Parse.UE4.Assets;
using CUE4Parse.UE4.Assets.Exports;
using CUE4Parse.UE4.Assets.Objects;
using CUE4Parse.UE4.Objects.UObject;
namespace Reflux;

sealed partial class GameDataWriter
{
    /// <summary>Struct names found in the bytes of the object being written, in order; a fresh queue per object.</summary>
    readonly Stack<List<string>> structQueue = new();

    IEnumerable<KeyValuePair<string, Newtonsoft.Json.Linq.JToken?>> ObjectProps(UObject e)
    {
        structQueue.Push(StructImports(e));
        try
        {
            if (e is CUE4Parse.UE4.Assets.Exports.Engine.UDataTable dt) // a table: its rows by name
                return dt.RowMap.Select(r => new KeyValuePair<string, Newtonsoft.Json.Linq.JToken?>(r.Key.Text, Props(r.Value.Properties))).ToList();
            return Props(e.Properties).Properties().Select(p => new KeyValuePair<string, Newtonsoft.Json.Linq.JToken?>(p.Name, p.Value)).ToList();
        }
        finally { structQueue.Pop(); }
    }

    string? InstancedStructName(List<FPropertyTag> props)
    {
        if (structQueue.Count == 0) return null;
        var q = structQueue.Peek(); var names = props.Select(p => p.Name.Text).ToHashSet();
        for (int i = 0; i < q.Count; i++)
            if (names.IsSubsetOf(StructFields(q[i]))) { var n = q[i]; q.RemoveRange(0, i + 1); return n; }
        return null;
    }

    readonly Dictionary<string, HashSet<string>> fields = new();
    HashSet<string> StructFields(string name)
    {
        if (fields.TryGetValue(name, out var f)) return f;
        f = new();
        var types = c.P.MappingsForGame?.Types; var n = name;
        for (int i = 0; i < 64 && n != null && types != null && types.TryGetValue(n, out var s); i++) { foreach (var p in s.Properties.Values) f.Add(p.Name); n = s.SuperType!; }
        return fields[name] = f;
    }

    readonly Dictionary<string, byte[]> raw = new();
    Dictionary<string, string>? files;
    List<string> StructImports(UObject e)
    {
        var r = new List<string>();
        if (e.Owner is not IoPackage io) return r;
        int ix = Array.FindIndex(io.ExportsLazy, l => l.IsValueCreated && ReferenceEquals(l.Value, e));
        if (ix < 0) return r;
        var key = io.Name;
        if (!raw.TryGetValue(key, out var b))
        {
            files ??= c.P.Files.Keys.Where(k => k.EndsWith(".uasset", StringComparison.OrdinalIgnoreCase) && k.Contains("/Content/")).GroupBy(PackageOf, StringComparer.OrdinalIgnoreCase).ToDictionary(g => g.Key, g => g.First(), StringComparer.OrdinalIgnoreCase);
            b = files.TryGetValue(key, out var file) ? c.P.SaveAsset(file) : Array.Empty<byte>();
            raw[key] = b;
        }
        if (b.Length < 8) return r;
        long start = BitConverter.ToUInt32(b, 4) + (long)io.ExportMap[ix].CookedSerialOffset, end = Math.Min(b.Length, start + (long)io.ExportMap[ix].CookedSerialSize);
        var types = c.P.MappingsForGame?.Types;
        for (long p = start; p + 8 <= end; p++)
        {
            int v = BitConverter.ToInt32(b, (int)p);
            if (v >= 0 || -v - 1 >= io.ImportMap.Length) continue;
            int size = BitConverter.ToInt32(b, (int)p + 4);
            if (size < 0 || p + 8 + size > end) continue;
            var o = new FPackageIndex(io, v).ResolvedObject;
            var path = o?.GetPathName();
            if (path == null || !path.StartsWith("/Script/", StringComparison.Ordinal)) continue;
            var nm = o!.Name.Text;
            if (nm.StartsWith("Default__", StringComparison.Ordinal) || types == null || !types.ContainsKey(nm)) continue;
            r.Add(nm);
        }
        return r;
    }

    static string PackageOf(string file) => "/Game/" + file[(file.IndexOf("/Content/", StringComparison.Ordinal) + "/Content/".Length)..^".uasset".Length];
}
