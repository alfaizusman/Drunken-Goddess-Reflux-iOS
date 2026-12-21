// Models: the original's cooked static mesh (finest level of detail it kept) -> a glTF binary file with what the app reads:
// positions, the first UV set, triangles and one material slot per section ("slot<k>_<material>").
using System.Text;
using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Assets.Exports.StaticMesh;
using Newtonsoft.Json.Linq;
namespace Reflux;
static class Mesh
{
    public static byte[] Glb(DefaultFileProvider p, string game)
    {
        var m = p.LoadPackageObject<MeshLods>(Recipe.Package(game)[..^7] + "." + game.Split('/')[^1]);
        var lod = m.Lods.First(l => !l.SkipLod && l.PositionVertexBuffer != null) /* a cooked game can leave out the finest levels */; var statics = m.GetOrDefault<FStaticMaterial[]>("StaticMaterials"); var verts = lod.PositionVertexBuffer!.Verts; var uvs = lod.VertexBuffer!.UV; var idx = lod.IndexBuffer!;
        var bin = new MemoryStream(); var bw = new BinaryWriter(bin); var views = new JArray(); var acc = new JArray();
        int View(Action write) { while (bin.Length % 4 != 0) bw.Write((byte)0); long o = bin.Length; write(); views.Add(new JObject { ["buffer"] = 0, ["byteOffset"] = o, ["byteLength"] = bin.Length - o }); return views.Count - 1; }
        // Unreal: centimetres, Z up -> glTF: Y up (the app swaps Y and Z back and multiplies by 100)
        float[] mn = { float.MaxValue, float.MaxValue, float.MaxValue }, mx = { float.MinValue, float.MinValue, float.MinValue };
        int pv = View(() => { foreach (var v in verts) { float[] q = { v.X / 100f, v.Z / 100f, v.Y / 100f }; for (int k = 0; k < 3; k++) { bw.Write(q[k]); mn[k] = Math.Min(mn[k], q[k]); mx[k] = Math.Max(mx[k], q[k]); } } });
        acc.Add(new JObject { ["bufferView"] = pv, ["byteOffset"] = 0, ["componentType"] = 5126, ["count"] = verts.Length, ["type"] = "VEC3", ["min"] = new JArray(mn), ["max"] = new JArray(mx) });
        int uv = View(() => { foreach (var u in uvs) { bw.Write(u.UV[0].U); bw.Write(u.UV[0].V); } });
        acc.Add(new JObject { ["bufferView"] = uv, ["byteOffset"] = 0, ["componentType"] = 5126, ["count"] = uvs.Length, ["type"] = "VEC2" });
        var mats = new JArray(); var prims = new JArray(); int k2 = 0;
        foreach (var s in lod.Sections)
        {
            var sm = statics != null && s.MaterialIndex < statics.Length ? statics[s.MaterialIndex] : null;
            string mat = sm?.MaterialSlotName?.Text ?? "None";
            mats.Add(new JObject { ["name"] = $"slot{k2++}_{mat}" });
            int iv = View(() => { for (int i = 0; i < s.NumTriangles * 3; i++) bw.Write((uint)idx[s.FirstIndex + i]); });
            acc.Add(new JObject { ["bufferView"] = iv, ["byteOffset"] = 0, ["componentType"] = 5125, ["count"] = s.NumTriangles * 3, ["type"] = "SCALAR" });
            prims.Add(new JObject { ["attributes"] = new JObject { ["POSITION"] = 0, ["TEXCOORD_0"] = 1 }, ["material"] = mats.Count - 1, ["indices"] = acc.Count - 1 });
        }
        while (bin.Length % 4 != 0) bw.Write((byte)0);
        var name = game.Split('/')[^1];
        var j = new JObject
        {
            ["asset"] = new JObject { ["version"] = "2.0" }, ["scene"] = 0, ["scenes"] = new JArray(new JObject { ["nodes"] = new JArray(0) }),
            ["nodes"] = new JArray(new JObject { ["name"] = name, ["mesh"] = 0 }), ["meshes"] = new JArray(new JObject { ["name"] = name, ["primitives"] = prims }),
            ["materials"] = mats, ["accessors"] = acc, ["bufferViews"] = views, ["buffers"] = new JArray(new JObject { ["byteLength"] = bin.Length }),
        };
        var js = Encoding.UTF8.GetBytes(j.ToString(Newtonsoft.Json.Formatting.None)); var jp = js.Concat(Enumerable.Repeat((byte)' ', (4 - js.Length % 4) % 4)).ToArray();
        var o = new MemoryStream(); var w = new BinaryWriter(o);
        w.Write("glTF"u8); w.Write(2u); w.Write((uint)(12 + 8 + jp.Length + 8 + bin.Length)); w.Write((uint)jp.Length); w.Write("JSON"u8); w.Write(jp);
        w.Write((uint)bin.Length); w.Write("BIN\0"u8); w.Write(bin.ToArray()); return o.ToArray();
    }
}
