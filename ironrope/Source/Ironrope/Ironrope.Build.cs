using UnrealBuildTool;

// Everything that touches the engine: actors, input, camera, UI, audio.
public class Ironrope : ModuleRules
{
	public Ironrope(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"AudioMixer", "Core", "CoreUObject", "DeveloperSettings", "Engine", "EnhancedInput", "InputCore", "MatchCore"
		});

		PublicIncludePaths.Add("Ironrope");
	}
}
