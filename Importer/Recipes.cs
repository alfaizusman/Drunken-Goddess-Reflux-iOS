// recipes.json (read through Res: pass "recipes.json"): for every pack file, the package of the original game it comes from and how it is made. Data only.
using Newtonsoft.Json.Linq;
namespace Reflux;
public sealed record Recipe(string Pack, string Op, JArray Args)
{
    public string Src(int i = 0) => (string)Args[i]!;
    /// <summary>"/Game/Bacchus/X" -> "PUKEY_GODDESS_SHOT_TRICK/Content/Bacchus/X.uasset"</summary>
    public static string Package(string game) => "PUKEY_GODDESS_SHOT_TRICK/Content/" + game["/Game/".Length..] + ".uasset";
}
public static class Recipes
{
    public static Dictionary<string, List<Recipe>> Load(string file)
    {
        var j = JObject.Parse(Res.Text(file)); var r = new Dictionary<string, List<Recipe>>();
        foreach (var kind in new[] { "tex", "snd", "mesh" })
            r[kind] = ((JObject)j[kind]!).Properties().Select(p => new Recipe(p.Name, (string)p.Value[0]!, new JArray(((JArray)p.Value).Skip(1)))).ToList();
        return r;
    }
    /// <summary>texkind: "n" normal map, "raw" stays uncompressed.</summary>
    public static int Version(string file) => (int?)JObject.Parse(Res.Text(file))["version"] ?? 0;
    public static Dictionary<string, string> Kinds(string file) => ((JObject?)JObject.Parse(Res.Text(file))["texkind"])?.Properties().ToDictionary(p => p.Name, p => (string)p.Value!) ?? new();
}
