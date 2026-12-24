#include "MatchRules.h"

namespace Ironrope
{
	ERulesError ValidateRules(const FMatchRules& Rules)
	{
		if (Rules.PinCountTarget <= 0 || Rules.PinCountIntervalTicks <= 0)
		{
			return ERulesError::PinCountMustBePositive;
		}
		if (Rules.bRingOutEnabled && (Rules.RingOutCountTarget <= 0 || Rules.RingOutCountIntervalTicks <= 0))
		{
			return ERulesError::RingOutCountMustBePositive;
		}
		if (Rules.TimeLimitTicks < 0)
		{
			return ERulesError::TimeLimitMustNotBeNegative;
		}
		return ERulesError::None;
	}
}
