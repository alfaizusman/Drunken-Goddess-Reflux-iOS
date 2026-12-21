// Data/UI/*.json: each Widget Blueprint's widget tree (widgets, their properties and slots), its animations (float keys
// per bound widget property) and its class defaults, decoded straight from the cooked packages.
using Newtonsoft.Json;
using Newtonsoft.Json.Linq;
namespace Reflux;

public static class UiData
{
    public static void Build(Ctx c)
    {
        var S = new UiSchemas(c); int n = 0, bad = 0; var skipped = new List<string>();
        // Widget Blueprints: packages named WB_* whose type export is a WidgetBlueprintGeneratedClass.
        var files = c.P.Files.Keys.Where(k => k.EndsWith(".uasset", StringComparison.OrdinalIgnoreCase) && k.Contains("/Content/", StringComparison.OrdinalIgnoreCase)
            && Path.GetFileName(k).StartsWith("WB_", StringComparison.Ordinal)).Order(StringComparer.Ordinal).ToList();
        foreach (var f in files)
        {
            var z = S.Pkg(f); if (z == null) { c.Log($"ui: cannot read {f}"); bad++; continue; }
            var te = UiSchemas.TypeExport(z); if (te == null || z.Resolve(te.Cls).Text != "WidgetBlueprintGeneratedClass") continue;
            try
            {
                var d = new UiWidget(z, S).Json();
                // A Widget Blueprint without a widget tree builds its widgets in code: there is no layout to take.
                if (d["tree"]!.Type == JTokenType.Null) { skipped.Add((string)d["name"]!); continue; }
                c.Write(Path.Combine("UI", d["name"] + ".json"), d.ToString(Formatting.None)); n++;
            }
            catch (Exception ex) { c.Log($"ui: {f}: {ex.Message}"); bad++; }
        }
        c.Log($"ui: {n} widget blueprints" + (skipped.Count > 0 ? $", {skipped.Count} without a widget tree left out ({string.Join(", ", skipped)})" : "") + (bad > 0 ? $", {bad} failed" : ""));
    }
}

/// <summary>One Widget Blueprint package turned into its layout JSON.</summary>
sealed class UiWidget
{
    readonly UiPkg Z; readonly UiSchemas S; readonly Dictionary<int, (string? Cls, JObject V)> ex = new();
    public UiWidget(UiPkg z, UiSchemas s) { Z = z; S = s; }

    /// <summary>An export's class name (a Blueprint's package name for widgets of Blueprint classes) and its properties, read once.</summary>
    (string? Cls, JObject V) X(int i)
    {
        if (ex.TryGetValue(i, out var r)) return r;
        var e = Z.Exports[i]; var (kind, text) = Z.Resolve(e.Cls); string? cls = null; List<UiProp>? layout = null;
        try
        {
            if (kind == 1 && text != null && S.Known(text)) { cls = text; layout = S.Of(text); }
            else if (kind == 2 && text != null) { cls = text.Split('/').Last(); layout = S.OfPackage(text); }
            else if (kind == 0) { cls = text; layout = S.OfPackage(Z.Path); }
        }
        catch (Exception x) { return ex[i] = (cls, new JObject { ["_error"] = x.Message }); }
        JObject v = new();
        if (layout != null)
            try { v = new UiReader(e.Data, Z, S).Props(layout); } catch (Exception x) { v = new JObject { ["_error"] = x.Message }; }
        return ex[i] = (cls, v);
    }
    static int? Idx(JToken? t) => t is JObject o && o["$"] is JValue v ? (int)v : null;

    public JObject Json()
    {
        var path = Z.Path; int ci = path.IndexOf("/Content/", StringComparison.OrdinalIgnoreCase);
        var rel = path[(ci + 9)..^7]; var name = rel.Split('/').Last();
        var d = new JObject { ["name"] = name, ["path"] = rel, ["parent"] = S.ParentOf(Z) };
        JToken tree = JValue.CreateNull();
        for (int i = 0; i < Z.Exports.Count; i++)
        {
            if (X(i).Cls != "WidgetTree") continue;
            if (Idx(X(i).V["RootWidget"]) is int root) { tree = Tree(root, null); break; }
        }
        d["tree"] = tree; d["anims"] = Anims();
        for (int i = 0; i < Z.Exports.Count; i++)
        {
            if (!Z.Exports[i].Name.StartsWith("Default__")) continue;
            try { d["defaults"] = new UiReader(Z.Exports[i].Data, Z, S).Props(S.OfPackage(Z.Path)); }
            catch (Exception x) { var m = x.Message; d["defaults_error"] = m.Length > 80 ? m[..80] : m; }
        }
        return d;
    }

    JObject Tree(int i, int? slot)
    {
        var (cls, v0) = X(i); var v = (JObject)v0.DeepClone(); var sl = v["Slots"] as JArray; v.Remove("Slots"); v.Remove("Slot");
        var o = new JObject { ["n"] = Z.Exports[i].Name, ["c"] = cls, ["p"] = v };
        if (slot is int s)
        {
            var (scls, q0) = X(s); var q = (JObject)q0.DeepClone(); q.Remove("Parent"); q.Remove("Content"); q["t"] = scls; o["slot"] = q;
        }
        var ch = new JArray();
        foreach (var t in sl ?? new JArray())
        {
            if (Idx(t) is not int si) continue;
            if (Idx(X(si).V["Content"]) is int ci) ch.Add(Tree(ci, si));
        }
        if (ch.Count > 0) o["ch"] = ch;
        return o;
    }

    static double D(JToken? t, double def = 0) => t is JValue { Type: JTokenType.Integer or JTokenType.Float } v ? (double)v : def;
    JArray Anims()
    {
        var output = new JArray();
        for (int i = 0; i < Z.Exports.Count; i++)
        {
            var (cls, v) = X(i); if (cls != "WidgetAnimation" || v.ContainsKey("_error")) continue;
            if (Idx(v["MovieScene"]) is not int msi) continue;
            var m = X(msi).V; if (m.ContainsKey("_error")) continue;
            var bn = new Dictionary<string, JObject>();
            foreach (var b in (v["AnimationBindings"] as JArray ?? new JArray()).OfType<JObject>()) bn[Key(b["AnimationGuid"])] = b;
            double r = 60000;
            if (m["TickResolution"] is JObject rate) { double nu = D(rate["Numerator"], 60000); if (nu == 0) nu = 60000; double de = D(rate["Denominator"], 1); if (de == 0) de = 1; r = nu / de; }
            var tracks = new JArray();
            foreach (var ob in (m["ObjectBindings"] as JArray ?? new JArray()).OfType<JObject>())
            {
                bn.TryGetValue(Key(ob["ObjectGuid"]), out var b);
                foreach (var t in ob["Tracks"] as JArray ?? new JArray())
                {
                    if (Idx(t) is not int ti) continue;
                    var (tc, tv) = X(ti);
                    var prop = (tv["PropertyBinding"] as JObject)?["PropertyPath"];
                    JToken propOut = prop is JValue pv && pv.Type != JTokenType.Null && !(pv.Type == JTokenType.Integer && (long)pv == 0) && !(pv.Type == JTokenType.String && (string?)pv == "") ? prop : new JValue(tc);
                    foreach (var s in tv["Sections"] as JArray ?? new JArray())
                    {
                        if (Idx(s) is not int si) continue;
                        var (sc, sv) = X(si); var ch = new JObject();
                        if (tc == "MovieSceneByteTrack") ch["raw"] = sv["ByteCurve"];
                        else foreach (var kv in sv) if (Chan(kv.Value, r) is { } c) ch[kv.Key] = c;
                        tracks.Add(new JObject { ["w"] = b?["WidgetName"], ["slot"] = b?["SlotWidgetName"], ["prop"] = propOut, ["ch"] = ch });
                    }
                }
            }
            JToken rg = m["PlaybackRange"] ?? JValue.CreateNull();
            if (rg is JObject ro) rg = ro["Value"] ?? JValue.CreateNull();
            if (rg is not JArray ra || ra.Count < 2) ra = new JArray(new JArray(0, 0), new JArray(0, 0));
            double a0 = D(ra[0][1]), a1 = D(ra[1][1]);
            output.Add(new JObject { ["n"] = Z.Exports[i].Name.Replace("_INST", ""), ["len"] = UiReader.R5((a1 - a0) / r), ["start"] = UiReader.R5(a0 / r), ["tracks"] = tracks });
        }
        return output;
    }
    static string Key(JToken? t) => t?.ToString(Formatting.None) ?? "null";
    static JObject? Chan(JToken? c, double r)
    {
        if (c is not JObject o || o["times"] is not JArray times) return null;
        var vals = (JArray)o["vals"]!; var k = new JArray();
        for (int i = 0; i < Math.Min(times.Count, vals.Count); i++)
        {
            var v = (JArray)vals[i]; var hex = (string)v[4]!; int interp = hex.Length >= 10 ? Convert.ToInt32(hex.Substring(8, 2), 16) : 0;
            k.Add(new JArray(UiReader.R5((double)times[i] / r), v[0], interp, UiReader.R5((double)v[2] * r), UiReader.R5((double)v[3] * r)));
        }
        return new JObject { ["k"] = k, ["d"] = o["default"] };
    }
}
