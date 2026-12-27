using UnrealBuildTool;

public class CrimeTown : ModuleRules
{
	public CrimeTown(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicIncludePaths.Add(ModuleDirectory);
		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "DeveloperSettings", "AIModule" });
		PrivateDependencyModuleNames.AddRange(new[] { "AssetRegistry", "HTTP", "Json", "ProceduralMeshComponent", "Slate", "SlateCore" });
	}
}
