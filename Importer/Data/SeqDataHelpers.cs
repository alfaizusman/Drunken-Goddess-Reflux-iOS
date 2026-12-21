// Helpers shared by the famanim, seq and aura converters: the game's asset registry (which asset is of which class),
// an export's raw bytes, Python-exact rounding and Python's random numbers (the old tools were Python; their output is kept).
using System.Numerics;
using CUE4Parse.UE4.AssetRegistry;
using CUE4Parse.UE4.Assets;
namespace Reflux;

static class AnimAssets
{
    public sealed record Asset(string Package, string Name, string Class)
    {
        /// <summary>The package's path in the game's files, e.g. PUKEY_GODDESS_SHOT_TRICK/Content/Bacchus/X/Y.uasset.</summary>
        public string File = "";
    }

    static readonly Dictionary<Ctx, List<Asset>> Cache = new();
    /// <summary>Every asset the game lists in its AssetRegistry.bin, with its class.</summary>
    public static List<Asset> All(Ctx c)
    {
        lock (Cache)
        {
            if (Cache.TryGetValue(c, out var l)) return l;
            var reg = c.P.Files.Keys.Where(k => k.EndsWith("/AssetRegistry.bin", StringComparison.OrdinalIgnoreCase) && !k.StartsWith("Engine/", StringComparison.OrdinalIgnoreCase)).OrderBy(k => k.Length).First();
            var project = reg[..reg.IndexOf('/')];
            var ar = new FAssetRegistryState(c.P.CreateReader(reg));
            l = ar.PreallocatedAssetDataBuffers.Select(a => new Asset(a.PackageName.Text, a.AssetName.Text, a.AssetClass.Text) { File = FileOf(project, a.PackageName.Text) }).ToList();
            Cache[c] = l; return l;
        }
    }
    /// <summary>/Game/X/Y -> Project/Content/X/Y.uasset (or .umap).</summary>
    static string FileOf(string project, string package)
    {
        if (!package.StartsWith("/Game/")) return "";
        return project + "/Content/" + package["/Game/".Length..] + ".uasset";
    }
    public static IEnumerable<Asset> OfClass(Ctx c, string cls) => All(c).Where(a => a.Class == cls);
    /// <summary>An object path as CUE4Parse prints it ("/Game/A/B.0" or "/Game/A/B.B") -> its package's file.</summary>
    public static string FileOfObjectPath(Ctx c, string objectPath)
    {
        var pkg = objectPath; var dot = pkg.LastIndexOf('.'); if (dot > pkg.LastIndexOf('/')) pkg = pkg[..dot];
        var a = All(c).FirstOrDefault(x => x.Package == pkg); if (a != null && a.File != "") return a.File;
        var proj = All(c).First(x => x.File != "").File; proj = proj[..proj.IndexOf('/')];
        return proj + "/Content/" + pkg["/Game/".Length..] + ".uasset";
    }

    /// <summary>The bytes an export was saved with (its tagged/unversioned properties and native data).</summary>
    public static byte[] RawExport(Ctx c, string file, int exportIndex)
    {
        var pk = (IoPackage)c.P.LoadPackage(file); var b = c.P.SaveAsset(file); var e = pk.ExportMap[exportIndex];
        return b.AsSpan((int)(pk.Summary.TotalHeaderSize + (long)e.CookedSerialOffset), (int)e.CookedSerialSize).ToArray();
    }

    /// <summary>The unversioned property header at the start of an export's bytes: which property indices have values, and where the values start.</summary>
    public static (List<(int Index, bool Zero)> Props, int ValuesAt) Header(byte[] d)
    {
        var L = new List<(int, bool)>(); int pos = 0, idx = 0, zeroes = 0; var frags = new List<(int start, int num, bool z)>();
        while (true)
        {
            ushort f = BitConverter.ToUInt16(d, pos); pos += 2; idx += f & 0x7f; bool z = (f & 0x80) != 0; int num = f >> 9;
            frags.Add((idx, num, z)); if (z) zeroes += num; idx += num; if ((f & 0x100) != 0) break;
        }
        var mask = new System.Collections.BitArray(0);
        if (zeroes > 0) { int bytes = zeroes <= 8 ? 1 : zeroes <= 16 ? 2 : (zeroes + 31) / 32 * 4; mask = new System.Collections.BitArray(d.AsSpan(pos, bytes).ToArray()); pos += bytes; }
        int zi = 0;
        foreach (var (start, num, z) in frags) for (int k = 0; k < num; k++) L.Add((start + k, z && mask[zi++]));
        return (L, pos);
    }
}

/// <summary>Python's float rounding and random numbers, bit for bit.</summary>
static class Py
{
    /// <summary>Python's round(x, nd): the exact binary value rounded half-to-even at nd decimals, then read back as the nearest double.</summary>
    public static double Round(double x, int nd)
    {
        if (double.IsNaN(x) || double.IsInfinity(x) || x == 0) return x;
        long bits = BitConverter.DoubleToInt64Bits(x); bool neg = bits < 0; int exp = (int)((bits >> 52) & 0x7FF); long man = bits & 0xFFFFFFFFFFFFFL;
        if (exp == 0) exp++; else man |= 1L << 52;
        exp -= 1075; // x = man * 2^exp
        BigInteger num = new BigInteger(man) * BigInteger.Pow(10, nd), q;
        if (exp >= 0) q = num << exp;
        else
        {
            var den = BigInteger.One << -exp; q = BigInteger.DivRem(num, den, out var r);
            var twice = r * 2; if (twice > den || (twice == den && !q.IsEven)) q += 1;
        }
        var s = (neg ? "-" : "") + q.ToString() + "E-" + nd;
        return double.Parse(s, System.Globalization.CultureInfo.InvariantCulture);
    }

    /// <summary>Python's random.Random (MT19937 seeded like random.seed(int)).</summary>
    public sealed class Random
    {
        readonly uint[] mt = new uint[624]; int mti;
        public Random(uint seed) { InitByArray(new[] { seed }); }
        void InitGenrand(uint s)
        {
            mt[0] = s;
            for (mti = 1; mti < 624; mti++) mt[mti] = (uint)(1812433253u * (mt[mti - 1] ^ (mt[mti - 1] >> 30)) + (uint)mti);
        }
        void InitByArray(uint[] key)
        {
            InitGenrand(19650218u); int i = 1, j = 0, k = Math.Max(624, key.Length);
            for (; k > 0; k--)
            {
                mt[i] = (uint)((mt[i] ^ ((mt[i - 1] ^ (mt[i - 1] >> 30)) * 1664525u)) + key[j] + (uint)j); i++; j++;
                if (i >= 624) { mt[0] = mt[623]; i = 1; }
                if (j >= key.Length) j = 0;
            }
            for (k = 623; k > 0; k--)
            {
                mt[i] = (uint)((mt[i] ^ ((mt[i - 1] ^ (mt[i - 1] >> 30)) * 1566083941u)) - (uint)i); i++;
                if (i >= 624) { mt[0] = mt[623]; i = 1; }
            }
            mt[0] = 0x80000000u; mti = 624;
        }
        uint Next()
        {
            if (mti >= 624)
            {
                for (int kk = 0; kk < 624; kk++)
                {
                    uint y = (mt[kk] & 0x80000000u) | (mt[(kk + 1) % 624] & 0x7fffffffu);
                    mt[kk] = mt[(kk + 397) % 624] ^ (y >> 1) ^ ((y & 1) != 0 ? 0x9908b0dfu : 0u);
                }
                mti = 0;
            }
            uint z = mt[mti++];
            z ^= z >> 11; z ^= (z << 7) & 0x9d2c5680u; z ^= (z << 15) & 0xefc60000u; z ^= z >> 18;
            return z;
        }
        public double NextDouble() { uint a = Next() >> 5, b = Next() >> 6; return (a * 67108864.0 + b) * (1.0 / 9007199254740992.0); }
        uint GetRandBits(int k) => Next() >> (32 - k); // k <= 32
        /// <summary>random.choice(range(n)): the index Python picks.</summary>
        public int Below(int n)
        {
            int k = 32 - BitOperations.LeadingZeroCount((uint)n); uint r = GetRandBits(k);
            while (r >= (uint)n) r = GetRandBits(k);
            return (int)r;
        }
    }
}
