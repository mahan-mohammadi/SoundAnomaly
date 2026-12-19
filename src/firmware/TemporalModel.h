#pragma once
#include "Types.h"
#include <stddef.h>

namespace soundanomaly {
float temporalResidual(const Temporal &t,const float a[],const float b[],bool quiet);
bool trainingPair(int i,int lag);
void fitTemporal(Model &m);
float temporalScoreFor(const Model &m,const float x[],bool quiet,int profile,bool &ready);

} // namespace soundanomaly
