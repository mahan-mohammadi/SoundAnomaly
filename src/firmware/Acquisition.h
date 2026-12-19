#pragma once
#include "Types.h"
#include <stddef.h>
#include "esp_adc/adc_continuous.h"

namespace soundanomaly {
void stopADC();
bool startADC();
void recoverADC(AdcFaultStage stage,esp_err_t err);
void pollAudio();

} // namespace soundanomaly
