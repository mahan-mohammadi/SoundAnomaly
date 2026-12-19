#pragma once
#include "Types.h"
#include <stddef.h>

namespace soundanomaly {
void fft();
float realBinPower(int k);
bool features(float x[],float &rms,bool telemetry=true);

} // namespace soundanomaly
