using UnrealBuildTool;

public class RoguelikeSurvivalTarget : TargetRules
{
	public RoguelikeSurvivalTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("RoguelikeSurvival");
	}
}
