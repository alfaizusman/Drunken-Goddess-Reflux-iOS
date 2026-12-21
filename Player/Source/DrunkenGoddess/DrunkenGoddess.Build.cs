using UnrealBuildTool;
public class DrunkenGoddess : ModuleRules
{
	public DrunkenGoddess(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		bUseUnity = false;
		if (Target.Platform == UnrealTargetPlatform.IOS) PublicFrameworks.AddRange(new[] { "UIKit", "GameController", "AVFoundation", "CoreMedia", "CoreVideo", "UniformTypeIdentifiers" }); // IOS/*.mm: the launcher and haptics (no ARC: the shared precompiled header is built without it) // the .cpp files share file-local names (N, Size, Fixed), which clash when Unreal merges them into one file
		PrivateIncludePathModuleNames.Add("TargetPlatform"); // only for FSoundQualityInfo (the Bink Audio header info)
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "Json", "JsonUtilities",
			"Slate", "SlateCore", "UMG", "MediaAssets", "Media", "AudioMixer", "ApplicationCore", "RenderCore", "RHI", "AssetRegistry", "MeshDescription", "StaticMeshDescription", "AudioExtensions", "SignalProcessing", "ImageWrapper", "HTTP", "Projects" });
		PublicIncludePaths.Add(ModuleDirectory);
		// Lua (in Lua/, compiled as C): mkstemp instead of the deprecated tmpnam. On iOS, LUA_USE_IOS turns that on itself and makes os.execute not call system(), which iOS lacks.
		PrivateDefinitions.Add(Target.Platform == UnrealTargetPlatform.IOS ? "LUA_USE_IOS=1" : "LUA_USE_POSIX=1");
		if (Target.Platform == UnrealTargetPlatform.Android)
		{
			PrivateDependencyModuleNames.Add("Launch"); // the Java activity's functions (DGImportHere.cpp)
			AdditionalPropertiesForReceipt.Add("AndroidPlugin", System.IO.Path.Combine(ModuleDirectory, "DrunkenGoddess_UPL.xml"));
		}
	}
}
