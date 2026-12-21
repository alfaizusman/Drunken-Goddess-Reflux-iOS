// Original sounds are copied as the game's own Bink Audio data; the app decodes them with the engine's decoder while they play.
using System.Buffers.Binary;
using CUE4Parse.UE4.Assets.Exports.Sound;
namespace Reflux;
static class Sound
{
    /// <summary>The streamed chunks joined into one Bink Audio file. Each chunk may start with a seek table for streaming ('SEEK'),
    /// which the engine skips when it streams; a whole-file decoder must not see them, so they are left out.</summary>
    public static byte[]? Binka(USoundWave w)
    {
        var rp = w.RunningPlatformData;
        if (rp == null || rp.AudioFormat.Text != "BINKA")
        {
            if (w.CompressedFormatData?.Formats is { } f) foreach (var kv in f) if (kv.Key.Text == "BINKA") return kv.Value.Data;
            return null;
        }
        using var o = new MemoryStream();
        foreach (var c in rp.Chunks)
        {
            var d = c.BulkData.Data; if (d == null) return null;
            int n = Math.Min(c.AudioDataSize, d.Length), at = SeekTableSize(d, n);
            o.Write(d, at, n - at);
        }
        return o.ToArray();
    }
    static int SeekTableSize(byte[] d, int n)
    {
        if (n < 5 || d[0] != 'S' || d[1] != 'E' || d[2] != 'E' || d[3] != 'K') return 0;
        int Arr(int at) => 4 + 2 * BinaryPrimitives.ReadInt32LittleEndian(d.AsSpan(at)); // TArray<uint16>: count, then the values
        return d[4] switch
        {
            0 => 4 + 1 + 2 + 4 + Arr(11),                // even spacing: frames per entry (uint16), start frame, offset deltas
            _ => 4 + 1 + Arr(5) + 4 + Arr(5 + Arr(5) + 4), // uneven: offset deltas, first time, time deltas
        };
    }
}
