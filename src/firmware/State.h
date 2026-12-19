#pragma once
// Internal shared state; definitions are linked once in their owning .cpp files.
#include "Types.h"
#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WebServer.h>
#include "esp_random.h"
#include "esp_system.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdarg.h>
#include <cmath>
#include <algorithm>
#include <string.h>
#include <stddef.h>
#include "esp_adc/adc_continuous.h"
#include "soc/soc_caps.h"

namespace soundanomaly {

extern int TRAIN, FIT, CAL, trainingCapacity;
extern int fittingPercent, fittingPhase;
extern uint32_t rejectedTraining, quietTraining, trainingGaps, invalidFrames;
extern uint32_t splitQuiet[3];
extern float lastRecurrent,lastDrift; extern bool recurrentReady,driftReady;
extern DriftState drift[MAX_PROFILES];
extern uint32_t frameTick, *trainingTick;
extern float previous[RING][FEATURE_DIM]; extern bool previousQuiet[RING], previousStaticNormal[RING];
extern int previousProfile[RING], ringHead, ringCount;
extern float lastPrediction, calibrationFactor; extern bool predictionReady;
extern uint32_t frameUs, peakFrameUs, slowFrames;
extern uint32_t totalFrameUs, peakTotalFrameUs, slowTotalFrames;
extern PerfStats perf;
void recordPerf(uint32_t feature,uint32_t analysis,uint32_t output,uint32_t total);
uint32_t perfP95(const PerfStats &p);
extern float lastStatic,lastTemporal, heat[HEAT_BANDS];
extern bool temporalReady;
extern volatile uint32_t adcOverflows;
extern float audio[N], re[FFT_HALF], im[FFT_HALF], hann[N], twRe[N/2], twIm[N/2];
extern uint8_t fftReverse[FFT_HALF];
extern float melWeights[MEL_CAP], dct[MFCC][MEL];
extern int melStart[MEL], melCount[MEL], melOffset[MEL];
extern uint8_t bandForBin[N/2];
extern FeatureRow *training;
extern float *scratch;
extern int *fitOrder;
extern bool trainingExternal;
extern uint32_t clippedFrames, readTimeouts;
extern float adcDC, adcRms, adcClipPct;
extern uint32_t profileSwitches, freeInternal, freeExternal, largestInternal;
extern uint32_t lastHealthMs; extern bool modelSaveError, archiveSaveError;
extern bool *quietFrame;
extern int filled, learned, collectSkip, above, below, accepted;
extern int reportFrames, activeProfile, stableFrames;
extern bool alarmActive, paused, fitPending, collecting;
extern float smoothScore, spectrum[BANDS];
extern uint32_t events, dropped, rng;
extern Reliability reliability;
extern int bootResetReason;
extern Store store;
extern Model liveModels[MAX_PROFILES];
extern ScaleStore scaleStore;
extern ScaleState scaleState[SCALE_COUNT];
extern int scaleSkip; extern bool scaleSaveError;
extern AdaptHealth adaptHealth[MAX_PROFILES];
extern int adaptSafeFrames, adaptState;
extern float lastBaseline,lastWorking;
extern Archive archive;
extern ClusterMeta clusterMeta[MAX_CLUSTERS];
extern float clusterSeparation[MAX_CLUSTERS];
extern uint32_t archiveRevision,labelSequence; extern int labelResult;
extern LabelEdit pendingLabel;
extern uint32_t bootId, lastCheckpoint;
extern bool archiveDirty, storageError;
extern float fingerprint[FEATURE_DIM]; extern uint32_t fingerprintFrames;
extern char controlToken[17]; extern char pendingCommand;
extern int commandResult; extern uint32_t commandSequence;
extern Event history[HISTORY];
extern int eventCount, eventHead;
extern ConditionAccumulator conditionAcc;
extern ConditionSummary conditionSummary[MAX_PROFILES];
extern ConditionWindow conditionHistory[CONDITION_HISTORY];
extern int conditionHead, conditionCount;
extern Evaluation evaluation;
extern SpectralAnalysis spectral;
extern AcousticEffects effects;
extern HarmonicAnalysis harmonic;
extern PatternClassification pattern;
extern Snapshot snapshot;
extern portMUX_TYPE snapshotMux;

} // namespace soundanomaly
