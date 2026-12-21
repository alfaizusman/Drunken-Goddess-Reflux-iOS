// Data/Fonts/<name>.ttf: every font the game itself ships (its UFontFace payloads, the .ufont files beside them). A .ufont is
// the face's serialized font data: an int32 byte count, the TrueType file unchanged, then engine data the pack does not need.
// The engine's own fonts (under Engine/) are left out.
namespace Reflux;

public static class FontData
{
    const string Project = "PUKEY_GODDESS_SHOT_TRICK/";

    public static void Build(Ctx c)
    {
        int n = 0; long bytes = 0;
        foreach (var path in c.P.Files.Keys.Where(k => k.StartsWith(Project, StringComparison.OrdinalIgnoreCase) && k.EndsWith(".ufont", StringComparison.OrdinalIgnoreCase)).Order(StringComparer.Ordinal))
        {
            var data = FontFile(c.P.SaveAsset(path));
            c.Write($"Fonts/{Path.GetFileNameWithoutExtension(path)}.ttf", data);
            n++; bytes += data.Length;
        }
        c.Log($"fonts: {n} files, {bytes / 1048576.0:F1} MB");
    }

    static byte[] FontFile(byte[] u)
    {
        if (u.Length < 4) return u;
        int n = System.Buffers.Binary.BinaryPrimitives.ReadInt32LittleEndian(u);
        return n > 0 && n <= u.Length - 4 ? u[4..(4 + n)] : u;
    }
}
