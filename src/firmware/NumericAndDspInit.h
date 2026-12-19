#pragma once
#include "Types.h"
#include <stddef.h>

namespace soundanomaly {
float clampf(float x,float lo,float hi);
uint32_t random32();
float randWeight();
float median(float a[],int n);
float featureFloor(int j);
float hzToMel(float hz);
float melToHz(float m);
void initDSP();

} // namespace soundanomaly
