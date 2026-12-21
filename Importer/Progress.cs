// How far the pack is, for the Android app's progress bar: the step's name and its count (read by reflux_progress).
namespace Reflux;
static class Progress
{
    static readonly object Gate = new();
    static string step = ""; static int done, total, index;
    public static int Steps = 1; // how many steps this run has: shown as "step 2 of 6"
    public static void Begin(string name, int count) { lock (Gate) { step = name; total = count; done = 0; index++; } }
    public static void Tick(int n = 1) => Interlocked.Add(ref done, n);
    public static void Reset(int steps) { lock (Gate) { step = ""; total = done = index = 0; Steps = steps; } }
    public static (string Step, int Done, int Total, int Index) Now() { lock (Gate) return (step, Volatile.Read(ref done), total, index); }
}
