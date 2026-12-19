#pragma once
#include "Types.h"
#include <stddef.h>

namespace soundanomaly {
bool retainProfile(int active,float current,float best,float threshold);
void processFrame();

} // namespace soundanomaly
