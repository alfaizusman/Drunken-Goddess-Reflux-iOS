using UnrealBuildTool;
public class RefluxPlayerTarget : TargetRules
{
	public RefluxPlayerTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("DrunkenGoddess"); // the code module keeps this name: players' saved games and the bar map refer to it
	}
}
