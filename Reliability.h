#pragma once
#include <stdint.h>
#include <limits.h>

namespace soundanomaly {
// Audio-task owned; copied into the existing synchronized telemetry snapshot.
constexpr uint32_t ADC_RETRY_MS=1000, ADC_TIMEOUT_LIMIT=3;
enum AdcFaultStage : uint8_t { ADC_NONE=0, ADC_ALLOC, ADC_CONFIG, ADC_CALLBACK, ADC_START, ADC_STOP, ADC_DEINIT, ADC_READ, ADC_TIMEOUT, ADC_OVERFLOW, ADC_PACKET };
struct Reliability {
  uint32_t failures=0, recoveryRequests=0, retryAttempts=0, starts=0, timeoutStreak=0;
  uint32_t lastFaultMs=0, retryAt=0, minInternal=UINT32_MAX, minLargest=UINT32_MAX, loopStack=0;
  int32_t lastError=0; uint8_t lastStage=0; bool retryPending=false, running=false;
  static void bump(uint32_t &n){if(n!=UINT32_MAX)++n;}
  void fault(AdcFaultStage stage,int32_t error,uint32_t now){bump(failures);lastStage=stage;lastError=error;lastFaultMs=now;}
  void schedule(uint32_t now){retryPending=true;retryAt=now;}
  bool due(uint32_t now) const {return retryPending&&uint32_t(now-retryAt)>=ADC_RETRY_MS;}
  void started(){running=true;retryPending=false;timeoutStreak=0;bump(starts);}
  void heap(uint32_t free,uint32_t largest){if(free<minInternal)minInternal=free;if(largest<minLargest)minLargest=largest;}
};

} // namespace soundanomaly
