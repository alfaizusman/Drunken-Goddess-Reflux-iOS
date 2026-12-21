// Data/Text/<table>.json: each text table data asset (class LocalizeTextData, named DA_LocalizeTextData_<table>) as
// {"langs": [language codes], "rows": {key: [one text per language]}}.
using Newtonsoft.Json;
using Newtonsoft.Json.Linq;
namespace Reflux;

public static class TextData
{
    const string Folder = "PUKEY_GODDESS_SHOT_TRICK/Content/Bacchus/Text";
    const string Class = "LocalizeTextData";

    public static void Build(Ctx c)
    {
        int tables = 0, rows = 0;
        foreach (var pkg in c.Packages(Folder))
            foreach (var e in c.Json(pkg).OfType<JObject>().Where(e => (string?)e["Type"] == Class))
            {
                var name = (string)e["Name"]!;
                var prefix = "DA_" + Class + "_";
                var table = name.StartsWith(prefix, StringComparison.Ordinal) ? name[prefix.Length..] : name;
                var p = (JObject?)e["Properties"] ?? new JObject();
                var langs = (JArray?)p["Languages"] ?? new JArray();
                var r = new JObject();
                foreach (var t in (JArray?)p["LocalizeTexts"] ?? new JArray())
                {
                    var key = (string?)t["Key"] ?? "";
                    r[key] = new JArray(((JArray?)t["Texts"] ?? new JArray()).Select(x => Str(x)));
                }
                c.Write($"Text/{table}.json", new JObject { ["langs"] = langs, ["rows"] = r }.ToString(Formatting.None));
                tables++; rows += r.Count;
            }
        c.Log($"text: {tables} tables, {rows} keys");
    }

    /// <summary>A text cell: a plain string, or an FText as CUE4Parse writes it (its localized or source string).</summary>
    static string Str(JToken x) => x.Type == JTokenType.String ? (string)x! : (string?)x["LocalizedString"] ?? (string?)x["SourceString"] ?? "";
}
