using UnrealBuildTool;
public class RefluxPlayerEditorTarget : TargetRules
{
	public RefluxPlayerEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("DrunkenGoddess"); // the code module keeps this name: players' saved games and the bar map refer to it
	}
}
