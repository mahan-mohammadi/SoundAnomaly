#pragma once
#include "Types.h"
#include <stddef.h>

namespace soundanomaly {
void fitModel();
float profileScore(const Model &m,const float x[],bool quiet,float &ae);

} // namespace soundanomaly
