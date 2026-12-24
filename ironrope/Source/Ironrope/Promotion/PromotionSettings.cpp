#include "Promotion/PromotionSettings.h"

Ironrope::FMatchRules FPromotionDefinition::MakeRules() const
{
	Ironrope::FMatchRules Rules;
	Rules.bRingOutEnabled = bRingOutEnabled;
	Rules.RingOutCountTarget = RingOutCount;
	Rules.bPinsAllowedOutside = bFallsCountAnywhere;
	Rules.TimeLimitTicks = TimeLimitMinutes * 60 * Ironrope::TicksPerSecond;
	return Rules;
}
