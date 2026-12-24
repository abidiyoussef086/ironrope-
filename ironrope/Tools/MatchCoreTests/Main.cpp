#include "MatchScenarios.h"

#include <cstdio>

int main()
{
	int FailedCount = 0;
	const std::vector<Ironrope::Tests::FScenario> Scenarios = Ironrope::Tests::GetAllScenarios();
	for (const Ironrope::Tests::FScenario& Scenario : Scenarios)
	{
		std::vector<std::string> Failures;
		Scenario.Run(Failures);
		std::printf("[%s] %s\n", Failures.empty() ? "PASS" : "FAIL", Scenario.Name);
		for (const std::string& Failure : Failures)
		{
			std::printf("       %s\n", Failure.c_str());
		}
		FailedCount += Failures.empty() ? 0 : 1;
	}
	std::printf("%d of %d scenarios passed\n", static_cast<int>(Scenarios.size()) - FailedCount, static_cast<int>(Scenarios.size()));
	return FailedCount == 0 ? 0 : 1;
}
