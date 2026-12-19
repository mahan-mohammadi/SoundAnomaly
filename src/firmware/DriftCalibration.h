#pragma once
#include "Types.h"
#include <stddef.h>

namespace soundanomaly {
void fitDrift(Model &m);
float updateDrift(const Model &m,int profile,const float x[],bool quiet,bool &ready);
void calibrateModel(Model &m);

} // namespace soundanomaly
