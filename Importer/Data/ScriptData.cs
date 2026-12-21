// Data/Scripts.json: every scene script (CBS_ScriptAsset's SourceText, the studio's own script language), compiled to a flat op list.
// Ops: ["do", command, args, named args], ["unless", condition, jump-if-false], ["goto", target], ["pick", [[weight, target]...]].
// IF/ELSE/SWITCH/CASE/DEFAULT/RANDOM/WEIGHT/END/JUMP/LABEL become jumps; values become JSON (ST(...) -> {"st":[...]},
// ASSET/CLASS(path) -> {"asset": short name}, other calls -> {"call":name,"a":[...]}).
using System.Globalization;
using System.Text.RegularExpressions;
using Newtonsoft.Json;
using Newtonsoft.Json.Linq;
namespace Reflux;

public static class ScriptData
{
    const string Root = "PUKEY_GODDESS_SHOT_TRICK/Content/Bacchus/EventScript";

    public static void Build(Ctx c)
    {
        var all = new JObject();
        int n = 0, ops = 0, built = 0;
        bool compiled = Environment.GetEnvironmentVariable("SCRIPTS") == "compiled"; // a development check: leave the source text aside
        foreach (var pkg in c.Packages(Root))
        {
            var asset = c.Exports(pkg).FirstOrDefault(e => e.ExportType == "CBS_ScriptAsset");
            if (asset == null) continue;
            var src = compiled ? null : asset.GetOrDefault<string>("SourceText");
            var name = asset.Name;
            // game version 1.0.2 and later: no source text any more, only the compiled commands (ScriptAssets.cs)
            try { var a = src != null ? ScriptCompiler.Compile(src) : ScriptAssets.Compile(c.Json(pkg)); all[name] = a; ops += a.Count; n++; if (src == null) built++; }
            catch (Exception e) { throw new Exception($"{pkg}: {e.Message}", e); }
        }
        if (n == 0) throw new Exception("No scene scripts found in this copy of the game, so there would be no story and nothing to interact with.");
        c.Write("Scripts.json", all.ToString(Formatting.None));
        c.Log($"scripts: {n} scripts, {ops} ops{(built > 0 ? $", {built} from compiled commands" : "")}");
    }
}

static class ScriptCompiler
{
    static readonly Regex Tok = new(@"\G\s*(?:(""(?:[^""\\]|\\.)*"")|(-?\d+(?:\.\d+)?)(?![\w.])|([^\s,=()\[\]{}""]+)|([,=()\[\]{}]))", RegexOptions.CultureInvariant);

    record struct T(char K, object? V) // K: 's' string, 'n' number, 'w' word, 'p' punctuation, '\0' end
    {
        public bool Is(string p) => K == 'p' && (string)V! == p;
    }

    static List<T> Lex(string s)
    {
        var o = new List<T>(); int i = 0; s = s.Replace('　', ' ');
        while (i < s.Length)
        {
            var rest = s[i..];
            if (PyStrip(rest).Length == 0 || PyLStrip(rest).StartsWith("//", StringComparison.Ordinal)) break;
            var m = Tok.Match(s, i);
            if (!m.Success) throw new FormatException("cannot read: " + s);
            i = m.Index + m.Length;
            if (m.Groups[1].Success) { var q = m.Groups[1].Value; o.Add(new('s', q.Contains('\\') ? JsonConvert.DeserializeObject<string>(q.Replace("\\\n", "")) : q[1..^1])); }
            else if (m.Groups[2].Success) o.Add(new('n', double.Parse(m.Groups[2].Value, CultureInfo.InvariantCulture)));
            else if (m.Groups[3].Success) o.Add(new('w', m.Groups[3].Value));
            else o.Add(new('p', m.Groups[4].Value));
        }
        return o;
    }

    // Python's str.isspace set, for strip(): .NET's char.IsWhiteSpace plus the four information separators.
    static bool PySpace(char ch) => char.IsWhiteSpace(ch) || (ch >= '\x1c' && ch <= '\x1f');
    static string PyStrip(string s) { int a = 0, b = s.Length; while (a < b && PySpace(s[a])) a++; while (b > a && PySpace(s[b - 1])) b--; return s[a..b]; }
    static string PyLStrip(string s) { int a = 0; while (a < s.Length && PySpace(s[a])) a++; return s[a..]; }

    sealed class Parser(List<T> t)
    {
        int i;
        public T Peek(int k = 0) => i + k < t.Count ? t[i + k] : new T('\0', null);
        public T Next() { var x = Peek(); i++; return x; }
        void Need(string p) { var x = Next(); if (!x.Is(p)) throw new FormatException($"expected {p}"); }
        public JToken Value()
        {
            var (k, v) = Next();
            if (k == 's') return new JValue((string)v!);
            if (k == 'n') return new JValue((double)v!);
            if (k == 'w')
            {
                var w = (string)v!;
                if (Peek().Is("("))
                {
                    Next(); var a = new JArray();
                    while (!Peek().Is(")")) { a.Add(Value()); if (Peek().Is(",")) Next(); }
                    Next();
                    if (w == "ST") return new JObject { ["st"] = a };
                    if (w is "ASSET" or "CLASS") return new JObject { ["asset"] = AssetName((string)a[0]!) };
                    return new JObject { ["call"] = w, ["a"] = a };
                }
                var lw = w.ToLowerInvariant();
                if (lw is "true" or "false") return new JValue(lw == "true");
                return new JValue(w);
            }
            if (k == 'p' && (string)v! == "[")
            {
                var a = new JArray();
                while (!Peek().Is("]")) { a.Add(Value()); if (Peek().Is(",")) Next(); }
                Next(); return a;
            }
            if (k == 'p' && (string)v! == "{")
            {
                var o = new JObject();
                while (!Peek().Is("}")) { var n = Str(Next().V); Need("="); o[n] = Value(); if (Peek().Is(",")) Next(); }
                Next(); return o;
            }
            throw new FormatException("unexpected token");
        }
    }

    static string Str(object? v) => v switch { string s => s, double d => Num(d), _ => "" };
    static string Num(double d) => d.ToString("R", CultureInfo.InvariantCulture);

    /// <summary>"/Game/X/Y.Y" or "Y" -> "Y".</summary>
    static string AssetName(string n) => n.Split('.')[^1].Split('/')[^1];

    /// <summary>Lines as Python's universal-newline reading gives them (\r\n, \r, \n), with a leading BOM dropped.</summary>
    static IEnumerable<string> Lines(string src)
    {
        if (src.StartsWith('﻿')) src = src[1..];
        return src.Replace("\r\n", "\n").Replace('\r', '\n').Split('\n');
    }

    sealed class Frame { public string Kind = ""; public int? Open; public List<int> Gotos = new(); public int? Pick; public bool Started; }

    public static JArray Compile(string src)
    {
        var ops = new List<JArray>(); var labels = new Dictionary<string, int>(); var fix = new List<(int, string)>(); var stack = new List<Frame>();
        int Emit(params JToken?[] x) { ops.Add(new JArray(x.Select(v => v ?? JValue.CreateNull()))); return ops.Count - 1; }
        int ln = 0;
        foreach (var raw in Lines(src))
        {
            ln++;
            var s = PyStrip(raw);
            if (s.Length == 0 || s.StartsWith("//", StringComparison.Ordinal)) continue;
            try
            {
                if (s[0] == '@')
                {
                    var t = Lex(s[1..]); var name = Str(t[0].V); var p = new Parser(t.Skip(1).ToList()); var a = new JArray(); var nm = new JObject();
                    while (p.Peek().K != '\0')
                    {
                        if (p.Peek().K == 'w' && p.Peek(1).Is("=")) { var k = (string)p.Next().V!; p.Next(); nm[k] = p.Value(); }
                        else a.Add(p.Value());
                    }
                    Emit("do", name, a, nm); continue;
                }
                int sp = s.IndexOf(' ');
                string w = sp < 0 ? s : s[..sp], rest = sp < 0 ? "" : s[(sp + 1)..];
                int cm = rest.IndexOf("//", StringComparison.Ordinal); if (cm >= 0) rest = rest[..cm];
                rest = PyStrip(rest);
                switch (w)
                {
                    case "IF": stack.Add(new Frame { Kind = "IF", Open = Emit("unless", rest, null) }); break;
                    case "ELSE":
                        {
                            var f = stack[^1]; f.Gotos.Add(Emit("goto", null)); ops[f.Open!.Value][2] = ops.Count; f.Open = null; break;
                        }
                    case "SWITCH": case "RANDOM":
                        stack.Add(new Frame { Kind = w, Pick = w == "RANDOM" ? Emit("pick", new JArray()) : null }); break;
                    case "CASE": case "DEFAULT":
                        {
                            var f = stack[^1];
                            if (f.Open != null) { f.Gotos.Add(Emit("goto", null)); ops[f.Open.Value][2] = ops.Count; }
                            else if (f.Kind == "SWITCH" && f.Started) f.Gotos.Add(Emit("goto", null));
                            f.Open = w == "CASE" ? Emit("unless", rest, null) : null;
                            f.Started = true; break;
                        }
                    case "WEIGHT":
                        {
                            var f = stack[^1]; var pk = (JArray)ops[f.Pick!.Value][1];
                            if (pk.Count > 0) f.Gotos.Add(Emit("goto", null));
                            pk.Add(new JArray(rest.Length > 0 ? double.Parse(rest, CultureInfo.InvariantCulture) : 1.0, ops.Count)); break;
                        }
                    case "END":
                        {
                            var f = stack[^1]; stack.RemoveAt(stack.Count - 1);
                            if (f.Open != null) ops[f.Open.Value][2] = ops.Count;
                            foreach (var g in f.Gotos) ops[g][1] = ops.Count;
                            break;
                        }
                    case "JUMP": fix.Add((Emit("goto", null), rest)); break;
                    case "LABEL": labels[rest] = ops.Count; break;
                    default: throw new FormatException("unknown " + w);
                }
            }
            catch (Exception e) { throw new FormatException($"line {ln}: {s}: {e.Message}", e); }
        }
        if (stack.Count > 0) throw new FormatException("unclosed block");
        foreach (var (i, l) in fix) ops[i][1] = labels[l];
        return new JArray(ops);
    }
}
