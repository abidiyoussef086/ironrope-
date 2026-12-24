#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "MatchScenarios.h"

// Lists every shared scenario as its own entry under Ironrope.MatchCore.
IMPLEMENT_COMPLEX_AUTOMATION_TEST(
	FIronropeMatchCoreTest,
	"Ironrope.MatchCore",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

void FIronropeMatchCoreTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
	for (const Ironrope::Tests::FScenario& Scenario : Ironrope::Tests::GetAllScenarios())
	{
		OutBeautifiedNames.Add(ANSI_TO_TCHAR(Scenario.Name));
		OutTestCommands.Add(ANSI_TO_TCHAR(Scenario.Name));
	}
}

bool FIronropeMatchCoreTest::RunTest(const FString& Parameters)
{
	for (const Ironrope::Tests::FScenario& Scenario : Ironrope::Tests::GetAllScenarios())
	{
		if (Parameters != ANSI_TO_TCHAR(Scenario.Name))
		{
			continue;
		}

		std::vector<std::string> Failures;
		Scenario.Run(Failures);
		for (const std::string& Failure : Failures)
		{
			AddError(ANSI_TO_TCHAR(Failure.c_str()));
		}
		return Failures.empty();
	}

	AddError(FString::Printf(TEXT("Unknown scenario '%s'"), *Parameters));
	return false;
}

#endif
