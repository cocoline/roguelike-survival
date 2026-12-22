using UnrealBuildTool;

public class RoguelikeSurvivalEditorTarget : TargetRules
{
	public RoguelikeSurvivalEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("RoguelikeSurvival");
	}
}
