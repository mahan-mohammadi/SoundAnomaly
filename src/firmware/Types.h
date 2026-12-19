#pragma once
#include "Config.h"
#include "../../Reliability.h"
#include "../../Evaluation.h"
#include "../../SpectralAnalysis.h"
#include "../../AcousticEffects.h"
#include "../../HarmonicAnalysis.h"
#include "../../PatternClassification.h"

namespace soundanomaly {

// Shared records. Persisted fields and ordering are intentionally frozen.
struct DriftState {float mean[FEATURE_DIM]; uint32_t count;};
struct PerfStats {uint32_t count,bins[PERF_BINS],featureUs,analysisUs,outputUs;uint64_t totalUs;};
struct Temporal {
  float center[FEATURE_DIM], scale[FEATURE_DIM], errorCenter, errorScale;
  uint32_t valid;
};
struct Predictor {
  float bias[FEATURE_DIM], a[FEATURE_DIM], b[FEATURE_DIM], residualScale[FEATURE_DIM];
  float errorCenter, errorScale;
  uint32_t valid;
};
struct Recurrent {
  float wx[RH][FEATURE_DIM], wh[RH][RH], bh[RH], wy[FEATURE_DIM][RH], by[FEATURE_DIM];
  float errorCenter,errorScale; uint32_t valid;
};
struct Model {
  float center[FEATURE_DIM], scale[FEATURE_DIM];
  float w1[H][FEATURE_DIM], b1[H], w2[FEATURE_DIM][H], b2[FEATURE_DIM];
  float errorCenter, errorScale;
  float anchor[ANCHORS][FEATURE_DIM];
  Temporal time[LAGS];
  Predictor pred; Recurrent rnn; float driftBase[FEATURE_DIM]; float calibration;
};
struct Store {
  uint32_t magic, count;
  float threshold;
  Model profiles[MAX_PROFILES];
  uint32_t checksum;
};
struct ScaleModel { float center[FEATURE_DIM], spread[FEATURE_DIM], limit; uint32_t fitBlocks, calBlocks, enabled; };
struct ScaleProfile { uint32_t modelHash; ScaleModel scales[SCALE_COUNT]; };
struct ScaleStore { uint32_t magic; ScaleProfile profiles[MAX_PROFILES]; uint32_t checksum; };
struct ScaleState { float sum[FEATURE_DIM], score; int count; bool ready; };
struct AdaptHealth {uint32_t updates, rejected, rollbacks; float movement, anchorMean; bool locked;};
struct Event {
  uint32_t id, startMs, durationMs; float peak; int profile;
  uint32_t boot; int cluster; bool interrupted;
};
struct Cluster { float center[FEATURE_DIM]; uint32_t count; };
struct Archive {
  uint32_t magic, total, head, count, clusterCount;
  Event recent[HISTORY]; Cluster clusters[MAX_CLUSTERS]; uint32_t checksum;
};
struct ClusterMeta { char label[LABEL_MAX+1]; uint8_t frozen; };
struct LabeledArchive { uint32_t magic; Archive data; ClusterMeta meta[MAX_CLUSTERS]; uint32_t checksum; };
struct LabelEdit { uint32_t boot,revision; int id; ClusterMeta meta; };
struct ConditionWindow {
  uint32_t endMs, index; int profile;
  float mean, peak, levelDelta, alarmPct, fast, slow, threshold;
};
struct ConditionSummary {
  uint32_t windows, discarded, lastMs;
  float mean, peak, levelDelta, alarmPct, fast, slow, threshold;
};
struct ConditionAccumulator {int profile=-1, count=0, alarmCount=0;float sum=0,peak=0,levelSum=0;};
struct Snapshot {
  Reliability reliability; int resetReason;
  SpectralView spectral;
  EffectsView effects;
  HarmonicView harmonic;
  PatternView pattern;
  EvalView eval;
  ConditionSummary condition[MAX_PROFILES]; int conditionProfile,conditionFrames,conditionHistoryCount;
  PerfStats perf;
  float score, smooth, threshold, level, ae, bands[BANDS], staticScore, temporalScore, heat[HEAT_BANDS];
  uint32_t overflows, frameUs, peakFrameUs, slowFrames, totalFrameUs, peakTotalFrameUs, slowTotalFrames; bool temporalReady, predictionReady;
  float predictionScore, calibration, recurrentScore, driftScore; bool recurrentReady, driftReady;
  int profile, profiles, progress, eventCount;
  int trainGoal, trainAccepted, trainCapacity, fitPercent, fitPhase;
  uint32_t trainQuiet, trainRejected, trainGaps, invalidFrames, splitQuiet[3];
  uint32_t updatedMs, clippedFrames, readTimeouts, profileSwitches, freeInternal, freeExternal, largestInternal;
  float adcDC, adcRms, adcClipPct;
  bool trainingExternal, modelSaveError, archiveSaveError;
  int adaptState; float baselineScore, workingScore;
  AdaptHealth modelHealth[MAX_PROFILES];
  float scaleRatio[SCALE_COUNT]; int scaleProgress[SCALE_COUNT];
  bool scaleEnabled[SCALE_COUNT],scaleReady[SCALE_COUNT],scaleSaveError;
  uint32_t scaleFitBlocks[SCALE_COUNT],scaleCalBlocks[SCALE_COUNT];
  bool alarmActive, clip, collecting, fitting, paused, valid;
  uint32_t events, errors;
  Event recent[HISTORY];
  uint32_t clusterCounts[MAX_CLUSTERS], boot, commandSequence;
  ClusterMeta clusterMeta[MAX_CLUSTERS]; float clusterSeparation[MAX_CLUSTERS];
  uint32_t archiveRevision,labelSequence; int labelResult;
  int clusterCount, commandResult; bool archiveDirty, storageError;
};

// These fixed layouts are the existing V8/V12/V13 persistence ABI. A change must
// fail compilation until a deliberate, versioned storage migration is designed.
static_assert(sizeof(float)==4 && sizeof(Model)==3308 && sizeof(Store)==13248,"Fitted model storage ABI changed");
static_assert(sizeof(ScaleProfile)==412 && sizeof(ScaleStore)==1656,"Multiscale storage ABI changed");
static_assert(sizeof(Archive)==1560 && sizeof(LabeledArchive)==1880,"Event archive storage ABI changed");

} // namespace soundanomaly
