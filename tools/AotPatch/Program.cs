// AotPatch <in.dll> <out.dll> [search folders...]
// .NET 10's native compiler (NativeAOT) stops the program with "Generic virtual method pointer lookup failure" when code makes a
// delegate from an override of a generic virtual method (C# emits ldvirtftn with the override, e.g. FAssetArchive.Read<float>).
// This rewrites each such ldvirtftn to name the method that first declared the slot (FArchive.Read<float>): the same method
// is called at run time, by the same virtual dispatch. Everything else in the file is unchanged.
using Mono.Cecil;
using Mono.Cecil.Cil;

var resolver = new DefaultAssemblyResolver();
foreach (var d in args.Skip(2).Append(Path.GetDirectoryName(Path.GetFullPath(args[0]))!)) resolver.AddSearchDirectory(d);
using var asm = AssemblyDefinition.ReadAssembly(args[0], new ReaderParameters { AssemblyResolver = resolver });
int fixedCount = 0, skipped = 0;

static IEnumerable<TypeDefinition> All(IEnumerable<TypeDefinition> ts) { foreach (var t in ts) { yield return t; foreach (var n in All(t.NestedTypes)) yield return n; } }

MethodDefinition? Slot(MethodDefinition m)
{
    // walk up the base classes to the method this one overrides, until the one that declares the slot (newslot)
    var cur = m;
    while (cur.IsVirtual && !cur.IsNewSlot)
    {
        var bt = cur.DeclaringType.BaseType?.Resolve(); MethodDefinition? found = null;
        for (; bt != null && found == null; bt = bt.BaseType?.Resolve())
            found = bt.Methods.FirstOrDefault(x => x.Name == cur.Name && x.IsVirtual && x.GenericParameters.Count == cur.GenericParameters.Count && x.Parameters.Count == cur.Parameters.Count
                && x.Parameters.Select(p => p.ParameterType.FullName).SequenceEqual(cur.Parameters.Select(p => p.ParameterType.FullName)));
        if (found == null) return null;
        cur = found;
    }
    return cur;
}

foreach (var mod in asm.Modules)
foreach (var t in All(mod.Types))
foreach (var m in t.Methods.Where(m => m.HasBody))
foreach (var ins in m.Body.Instructions.Where(i => i.OpCode == OpCodes.Ldvirtftn && i.Operand is GenericInstanceMethod))
{
    var gim = (GenericInstanceMethod)ins.Operand;
    MethodDefinition? def; try { def = gim.ElementMethod.Resolve(); } catch { def = null; }
    if (def == null || !def.IsVirtual || def.IsNewSlot) continue;
    var slot = Slot(def);
    if (slot == null || slot.DeclaringType.HasGenericParameters) { skipped++; continue; }
    var g = new GenericInstanceMethod(mod.ImportReference(slot));
    foreach (var a in gim.GenericArguments) g.GenericArguments.Add(a);
    ins.Operand = g; fixedCount++;
}
asm.Write(args[1]);
Console.WriteLine($"AotPatch {Path.GetFileName(args[0])}: {fixedCount} delegate(s) pointed at their slot" + (skipped > 0 ? $", {skipped} left (generic base class)" : ""));
