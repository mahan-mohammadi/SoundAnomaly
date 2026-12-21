#pragma once
#include "Types.h"
#include <stddef.h>

namespace soundanomaly {
void executeCommand(int c);
void executeLabel(const LabelEdit &edit);
// Set the alarm threshold directly, in tenths (20..120 = 2.0..12.0). Reported like any command.
void executeThreshold(unsigned tenths);

} // namespace soundanomaly
