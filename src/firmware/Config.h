#pragma once
#include <stdint.h>

namespace soundanomaly {

// Stable DSP dimensions, storage identifiers and runtime policy constants.
constexpr int FS=16000, N=512, HOP=256;
constexpr int MEL=24, MFCC=13, FEATURE_DIM=15, H=5;
constexpr int MIN_TRAIN=1200, MAX_TRAIN=18750, DEFAULT_TRAIN=3750;
constexpr int EPOCHS=24, ANCHORS=16, FIT_BUDGET=2400;
constexpr float PI_F=3.14159265358979323846f, QUIET=5.0f;
constexpr float FIT_LR=0.012f, ONLINE_LR=0.0006f;
constexpr uint32_t MAGIC=0x53413801;
constexpr int MAX_PROFILES=4, HISTORY=24, BANDS=8;
constexpr bool ENABLE_DASHBOARD=true;
constexpr int MAX_CLUSTERS=12;
constexpr int LAGS=2, LAG_HOPS[LAGS]={8,32}, RING=33, HEAT_BANDS=32;
constexpr float TEMP_FLOOR=0.6f;
constexpr int RH=6, STEPS=8, RNN_EPOCHS=12, DRIFT_FRAMES=1875;
constexpr float RNN_LR=0.008f, DRIFT_LIMIT=1.5f;
constexpr int PERF_BINS=17;
constexpr float MATCH_RADIUS=1.5f;
constexpr uint32_t CHECKPOINT_MS=60000;
constexpr uint32_t ARCHIVE_MAGIC=0x41523801;
constexpr int FFT_HALF=N/2;
static_assert(N==512,"Packed FFT table assumes 512 samples");
constexpr int MEL_CAP=2*(N/2);
using FeatureRow = float[FEATURE_DIM];
constexpr float PROFILE_MARGIN=0.25f;
constexpr int SCALE_COUNT=3, SCALE_ROWS[SCALE_COUNT]={8,32,128};
constexpr int SCALE_MIN_BLOCKS=4;
constexpr uint32_t SCALE_MAGIC=0x53434c12;
constexpr float BASELINE_FLOOR=0.8f, ADAPT_DRIFT_LIMIT=1.0f, MAX_WEIGHT_RMS=0.04f;
constexpr int ADAPT_SAFE_FRAMES=125;
constexpr int LABEL_MAX=24;
constexpr uint32_t LABEL_ARCHIVE_MAGIC=0x41521301;
constexpr int CONDITION_FRAMES=3750, CONDITION_HISTORY=60;

} // namespace soundanomaly
