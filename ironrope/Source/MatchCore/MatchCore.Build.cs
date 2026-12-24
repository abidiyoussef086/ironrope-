using UnrealBuildTool;

// Match logic in standard C++20. "Core" is needed only by MatchCoreModule.cpp and
// the automation-test adapter. Do not add Engine or CoreUObject here: everything
// else must also compile without Unreal (see Tools/MatchCoreTests).
public class MatchCore : ModuleRules
{
	public MatchCore(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.Add("Core");
	}
}
