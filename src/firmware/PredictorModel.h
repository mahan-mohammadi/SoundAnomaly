#pragma once
#include "Types.h"
#include <stddef.h>

namespace soundanomaly {
float predictionResidual(const Model &m,const float x[],const float a[],const float b[],bool quiet);
bool predictionTriple(int i);
bool quietTriple(int i);
void fitPredictor(Model &m);
float predictionScoreFor(const Model &m,const float x[],bool quiet,int profile,bool &ready);

} // namespace soundanomaly
