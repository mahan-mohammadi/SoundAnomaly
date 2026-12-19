#pragma once
#include "Types.h"
#include <stddef.h>

namespace soundanomaly {
float scaleDistance(const ScaleModel &m,const float mean[]);
int scaleFeatureBlocks(const Model &m,int rows,int j,float center,bool absolute);
void fitScales(const Model &m,int profile);
void updateScales(const Model &m,int profile,const float x[],bool quiet);
bool scalesNormal();

} // namespace soundanomaly
