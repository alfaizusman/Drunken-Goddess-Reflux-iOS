// Applies this project's own edits (Data/*.patches.json) to files the converters wrote. Each edit names the file, a path of
// object keys and list indexes, and the value to set or to insert into a list; a path that no longer exists stops the import,
// so a changed original is noticed instead of patched in the wrong place.
using Newtonsoft.Json.Linq;
namespace Reflux;
static class Patches
{
    public static void Build(Ctx c)
    {
        foreach (var pf in Res.Names("Data/", ".patches.json"))
            foreach (JObject x in (JArray)JObject.Parse(Res.Text(pf))["patches"]!)
            {
                var file = Path.Combine(c.Out, (string)x["file"]!); var root = JToken.Parse(File.ReadAllText(file));
                var parts = ((string)x["path"]!).Split('/'); JToken t = root;
                foreach (var k in parts[..^1]) t = (t is JArray a ? a[int.Parse(k)] : t[k]) ?? throw new InvalidDataException($"{x["file"]}: no {x["path"]}");
                var last = parts[^1]; var v = x["value"]!.DeepClone();
                switch ((string)x["op"]!)
                {
                    case "set": if (t is JArray la) la[int.Parse(last)] = v; else if (t[last] != null) t[last] = v; else throw new InvalidDataException($"{x["file"]}: no {x["path"]}"); break;
                    case "insert": ((JArray)(t[last] ?? throw new InvalidDataException($"{x["file"]}: no {x["path"]}"))).Insert((int)x["at"]!, v); break;
                    default: throw new InvalidDataException("unknown patch " + x["op"]);
                }
                File.WriteAllText(file, root.ToString(Newtonsoft.Json.Formatting.None));
            }
    }
}
