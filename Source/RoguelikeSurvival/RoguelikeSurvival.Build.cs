using UnrealBuildTool;

public class RoguelikeSurvival : ModuleRules
{
	public RoguelikeSurvival(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		// Rules/ est du C++ standard avec des espaces de noms anonymes : chaque fichier se compile seul.
		bUseUnity = false;
		PublicIncludePaths.Add(ModuleDirectory);
		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "ProceduralMeshComponent" });
		PrivateDependencyModuleNames.AddRange(new[] { "MeshDescription", "Slate", "SlateCore", "StaticMeshDescription" });
	}
}
