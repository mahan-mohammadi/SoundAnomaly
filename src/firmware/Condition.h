#pragma once
#include "Types.h"
#include <stddef.h>

namespace soundanomaly {
void discardCondition();
void resetCondition();
void migrateCondition(int profile);
void recordCondition(int profile,float baseline,float levelDelta,bool alarmNow);

} // namespace soundanomaly
