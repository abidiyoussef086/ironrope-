#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include <string>
#include <vector>

namespace Ironrope::Tests
{
	/** One test. Runs unchanged in the standalone runner and in Unreal's Automation system. */
	struct FScenario
	{
		const char* Name;
		void (*Run)(std::vector<std::string>& OutFailures);
	};

	/** The referee on its own. */
	const std::vector<FScenario>& GetMatchScenarios();

	/** The whole match: movement, combat, holds, stamina and AI. */
	const std::vector<FScenario>& GetCombatScenarios();

	inline std::vector<FScenario> GetAllScenarios()
	{
		std::vector<FScenario> All = GetMatchScenarios();
		All.insert(All.end(), GetCombatScenarios().begin(), GetCombatScenarios().end());
		return All;
	}
}

#endif
