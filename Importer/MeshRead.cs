// This engine version stores more after a static mesh's levels of detail than CUE4Parse 1.2.2 expects, so it can't finish
// reading one. This class takes the StaticMesh's place and reads only what comes first: its properties and the levels of detail.
using CUE4Parse.UE4.Assets.Exports;
using CUE4Parse.UE4.Assets.Exports.StaticMesh;
using CUE4Parse.UE4.Assets.Readers;
using CUE4Parse.UE4.Objects.Core.Misc;
using CUE4Parse.UE4.Objects.Engine;
using CUE4Parse.UE4.Objects.UObject;
namespace Reflux;
public sealed class MeshLods : UObject
{
    public FStaticMeshLODResources[] Lods = Array.Empty<FStaticMeshLODResources>();
    public static void Register() => CUE4Parse.UE4.Assets.ObjectTypeRegistry.RegisterClass("StaticMesh", typeof(MeshLods));
    public override void Deserialize(FAssetArchive Ar, long validPos)
    {
        base.Deserialize(Ar, validPos);
        var strip = new FStripDataFlags(Ar);
        var cooked = Ar.ReadBoolean(); _ = new FPackageIndex(Ar); // body setup
        if (Ar.Versions["StaticMesh.HasNavCollision"]) _ = new FPackageIndex(Ar);
        if (!strip.IsEditorDataStripped()) throw new InvalidDataException("not a cooked model");
        Ar.Read<FGuid>(); // lighting
        Ar.ReadArray(() => new FPackageIndex(Ar)); // sockets
        if (cooked) Lods = Ar.ReadArray(() => new FStaticMeshLODResources(Ar));
        Ar.Position = validPos; // the rest is not needed
    }
}
