// LOD 0 of a cooked static mesh: vertex positions and triangle indices, read from the mesh export's bytes.
// (CUE4Parse 1.2.2 leaves RenderData empty for this game's meshes.) The render data holds, per LOD, the position buffer
// (stride 12, count, then the floats as a bulk array of 12-byte elements) and later the index buffer (32-bit flag,
// then a byte bulk array of 16- or 32-bit indices); LOD 0 comes first.
namespace Reflux;

static class AuraDataMesh
{
    public static (double[][] Verts, int[] Index) Lod0(byte[] b)
    {
        for (int p = 0; p + 16 <= b.Length; p++)
        {
            int s = BitConverter.ToInt32(b, p), n = BitConverter.ToInt32(b, p + 4), es = BitConverter.ToInt32(b, p + 8), cnt = BitConverter.ToInt32(b, p + 12);
            if (s != 12 || es != 12 || n != cnt || n < 3 || p + 16 + 12L * n > b.Length) continue;
            var V = new double[n][];
            for (int i = 0; i < n; i++) { int o = p + 16 + 12 * i; V[i] = new double[] { BitConverter.ToSingle(b, o), BitConverter.ToSingle(b, o + 4), BitConverter.ToSingle(b, o + 8) }; }
            for (int r = p + 16 + 12 * n; r + 12 <= b.Length; r++)
            {
                int b32 = BitConverter.ToInt32(b, r), es2 = BitConverter.ToInt32(b, r + 4), bytes = BitConverter.ToInt32(b, r + 8);
                if (b32 is not (0 or 1) || es2 != 1 || bytes <= 0 || bytes % (b32 == 1 ? 12 : 6) != 0 || r + 12L + bytes > b.Length) continue;
                int w = b32 == 1 ? 4 : 2; var I = new int[bytes / w];
                for (int i = 0; i < I.Length; i++) I[i] = w == 4 ? BitConverter.ToInt32(b, r + 12 + 4 * i) : BitConverter.ToUInt16(b, r + 12 + 2 * i);
                if (I.Max() < n) return (V, I);
            }
            break;
        }
        throw new InvalidDataException("no LOD 0 buffers found in the static mesh");
    }
}
