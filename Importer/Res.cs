// This project's own data files (recipes.json, Data/*.project.json, Data/*.patches.json): read from next to the program when
// they are there (so they can be edited), otherwise from the copy built into it (the Android app has no folder of files).
using System.Reflection;
namespace Reflux;
static class Res
{
    static readonly Assembly A = typeof(Res).Assembly;
    /// <summary>A file by its path in the project, e.g. "Data/AuraData.project.json".</summary>
    public static string Text(string rel)
    {
        var f = Path.Combine(AppContext.BaseDirectory, rel);
        if (File.Exists(f)) return File.ReadAllText(f);
        using var s = A.GetManifestResourceStream(rel.Replace('\\', '/')) ?? throw new FileNotFoundException("missing from the program", rel);
        return new StreamReader(s).ReadToEnd();
    }
    /// <summary>The files in a folder of the project ("Data/") whose names end with suffix.</summary>
    public static IEnumerable<string> Names(string folder, string suffix)
    {
        var dir = Path.Combine(AppContext.BaseDirectory, folder);
        if (Directory.Exists(dir)) return Directory.GetFiles(dir, "*" + suffix).Select(f => folder + Path.GetFileName(f)).Order();
        return A.GetManifestResourceNames().Where(n => n.StartsWith(folder) && n.EndsWith(suffix)).Order();
    }
}
