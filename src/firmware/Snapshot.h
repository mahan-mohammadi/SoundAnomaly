#pragma once
#include "Types.h"
#include <stddef.h>

namespace soundanomaly {
void publish(float score,float ae,float level,bool clip,bool valid);
void copySnapshot(Snapshot &out);

} // namespace soundanomaly
