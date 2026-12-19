#include "State.h"

namespace soundanomaly {

float lastRecurrent=0,lastDrift=0; bool recurrentReady=false,driftReady=false;
uint32_t frameTick=0, *trainingTick=nullptr;
float previous[RING][FEATURE_DIM]={}; bool previousQuiet[RING]={}, previousStaticNormal[RING]={};
int previousProfile[RING]={}, ringHead=0, ringCount=0;
float lastPrediction=0, calibrationFactor=1; bool predictionReady=false;
uint32_t frameUs=0, peakFrameUs=0, slowFrames=0;
uint32_t totalFrameUs=0, peakTotalFrameUs=0, slowTotalFrames=0;
PerfStats perf={};
void recordPerf(uint32_t feature,uint32_t analysis,uint32_t output,uint32_t total) {
  if(perf.count==UINT32_MAX)return;
  ++perf.count;++perf.bins[std::min(uint32_t(PERF_BINS-1),total/1000)];
  perf.totalUs+=total;perf.featureUs=feature;perf.analysisUs=analysis;perf.outputUs=output;
}
uint32_t perfP95(const PerfStats &p) {
  if(!p.count)return 0;
  uint32_t target=p.count-p.count/20, cumulative=0;
  for(int i=0;i<PERF_BINS;++i){cumulative+=p.bins[i];if(cumulative>=target)return i+1;}
  return PERF_BINS;
}
float lastStatic=0,lastTemporal=0, heat[HEAT_BANDS]={};
bool temporalReady=false;
uint32_t clippedFrames=0, readTimeouts=0;
uint32_t profileSwitches=0, freeInternal=0, freeExternal=0, largestInternal=0;
uint32_t lastHealthMs=0; bool modelSaveError=false, archiveSaveError=false;
int filled=0, learned=0, collectSkip=0, above=0, below=0, accepted=0;
int reportFrames=0, activeProfile=-1, stableFrames=0;
bool alarmActive=false, paused=false, fitPending=false, collecting=true;
float smoothScore=0, spectrum[BANDS]={};
uint32_t events=0, dropped=0, rng=0x438ab123;
int bootResetReason=0;
uint32_t archiveRevision=0,labelSequence=0; int labelResult=0;
uint32_t bootId=0, lastCheckpoint=0;

} // namespace soundanomaly
