// Data/AuraPoints.json: points on the surface of the things a soul can hide in, for the blue aura
// ({ "<static mesh name>": [x, y, z, x, y, z, ...] }, in the mesh's own centimetres).
// Like Niagara's static mesh location (and the old Tools/62_aura_points.py): a random triangle of LOD 0, a random place on it,
// with Python's random numbers seeded as the old tool did, so the points are the same.
// Which meshes, in which order, the seed and the count are this project's choice: AuraData.project.json (asset names only).
using Newtonsoft.Json.Linq;
namespace Reflux;

public static class AuraData
{
    public static void Build(Ctx c)
    {
        var cfg = ProjectTable.Load("AuraData.project.json");
        var names = cfg["meshes"]!.Select(x => (string)x!).ToList();
        int count = (int)cfg["points"]!; var rnd = new Py.Random((uint)(int)cfg["seed"]!);
        var meshes = AnimAssets.OfClass(c, "StaticMesh").Where(a => a.File != "").GroupBy(a => a.Name).ToDictionary(g => g.Key, g => g.First());
        var outJ = new JObject();
        foreach (var n in names)
        {
            if (!meshes.TryGetValue(n, out var a)) { c.Log($"aura: no mesh {n}"); continue; }
            var pk = (CUE4Parse.UE4.Assets.IoPackage)c.P.LoadPackage(a.File);
            var (v, idx) = AuraDataMesh.Lod0(AnimAssets.RawExport(c, a.File, pk.GetExportIndex(n, StringComparison.Ordinal)));
            int tris = idx.Length / 3; var L = new JArray();
            for (int i = 0; i < count; i++)
            {
                int t = rnd.Below(tris); double A = Math.Pow(rnd.NextDouble(), .5), B = rnd.NextDouble();
                double w0 = 1 - A, w1 = A * (1 - B), w2 = A * B;
                for (int k = 0; k < 3; k++)
                    L.Add(Py.Round(w0 * v[idx[3 * t]][k] + w1 * v[idx[3 * t + 1]][k] + w2 * v[idx[3 * t + 2]][k], 2));
            }
            outJ[n] = L;
        }
        c.Write("AuraPoints.json", outJ.ToString(Newtonsoft.Json.Formatting.None));
        c.Log($"aura: {outJ.Count} meshes");
    }
}

/// <summary>A project table (not from the game) that ships with the importer, next to it or in its Data folder.</summary>
static class ProjectTable
{
    /// <summary>This project's own tables (Data/*.project.json), see Res.</summary>
    public static JObject Load(string name) => JObject.Parse(Res.Text("Data/" + name));
}
