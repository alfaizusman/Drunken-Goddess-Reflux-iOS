// Data/FamMouth.json: Femme's lip-sync table (the mouth data asset next to her mouth textures), one entry per movie:
// n = frames, r = frame rate, s/l = small/large open mouth: t = textures, x/y/w/h = texture rectangle and
// o = per-frame y offsets, both as fractions of the movie size, v = per-frame texture variant.
using CUE4Parse.UE4.Assets.Objects;
using CUE4Parse.UE4.Objects.Core.Math;
using CUE4Parse.UE4.Objects.UObject;
using Newtonsoft.Json;
using Newtonsoft.Json.Linq;
namespace Reflux;

public static class FamMouthData
{
    const string Folder = "PUKEY_GODDESS_SHOT_TRICK/Content/Bacchus/Art/Character/Fam/Mouth";

    public static void Build(Ctx c)
    {
        var table = c.Packages(Folder).SelectMany(c.Exports).FirstOrDefault(e => e.ExportType.EndsWith("MouthDataAsset", StringComparison.Ordinal))
            ?? throw new InvalidOperationException("FamMouth: no mouth data asset in " + Folder);
        var outj = new JObject();
        foreach (var clip in table.GetOrDefault<FStructFallback[]>("Clips") ?? Array.Empty<FStructFallback>())
        {
            var size = clip.GetOrDefault<FIntPoint>("SourceImageSize"); double W = size.X, H = size.Y;
            var e = new JObject { ["n"] = clip.GetOrDefault<int>("FrameCount"), ["r"] = clip.GetOrDefault<int>("FrameRate") };
            foreach (var (k, field) in new[] { ("s", "SmallOpen"), ("l", "LargeOpen") })
            {
                var s = clip.GetOrDefault<FStructFallback>(field);
                var tex = new[] { s.GetOrDefault<FPackageIndex>("Texture") }.Concat(s.GetOrDefault<FPackageIndex[]>("ExtraTextures") ?? Array.Empty<FPackageIndex>());
                var tp = s.GetOrDefault<FIntPoint>("TexturePosition"); var ts = s.GetOrDefault<FIntPoint>("TextureSize"); var ip = s.GetOrDefault<FIntPoint>("ImagePosition");
                e[k] = new JObject
                {
                    ["t"] = new JArray(tex.Select(AssetName)),
                    ["x"] = tp.X / W, ["y"] = tp.Y / H, ["w"] = ts.X / W, ["h"] = ts.Y / H,
                    ["o"] = new JArray(Ints(s, "FrameOffsetY").Select(o => (o - ip.Y) / H)),
                    ["v"] = new JArray(Ints(s, "FrameVariants")),
                };
            }
            outj[MediaName(clip)] = e;
        }
        c.Write("FamMouth.json", outj.ToString(Formatting.None));
    }

    /// <summary>An array of whole numbers of any width (bytes, ints ...).</summary>
    static long[] Ints(FStructFallback s, string name) =>
        s.Properties.FirstOrDefault(p => p.Name.Text == name)?.Tag is CUE4Parse.UE4.Assets.Objects.Properties.ArrayProperty a && a.Value != null
            ? a.Value.Properties.Select(x => Convert.ToInt64(x.GenericValue)).ToArray() : Array.Empty<long>();

    /// <summary>The texture's asset name (last part of its package path).</summary>
    static string? AssetName(FPackageIndex? i)
    {
        var p = i?.ResolvedObject?.GetPathName();
        if (p == null) return null;
        if (p.Contains('.')) p = p[..p.LastIndexOf('.')];
        return p[(p.LastIndexOf('/') + 1)..];
    }

    static string MediaName(FStructFallback clip)
    {
        return (clip.GetOrDefault<string>("MediaSourcePath") ?? "").Split('.')[^1];
    }
}
