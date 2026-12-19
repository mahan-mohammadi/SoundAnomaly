#pragma once
#include <stdint.h>
#include <cmath>
#include <algorithm>
#include <cstring>

namespace soundanomaly {
// V18: bounded, boot-local, operator-labeled evaluation. No changes to the alarm.
constexpr unsigned EVAL_LIMIT=32, EVAL_HOPS=3750, EVAL_BINS=9;
struct EvalTrial {
  uint32_t startMs=0, frames=0, alarms=0, first=UINT32_MAX;
  float peak=0; uint8_t label=0; // 1 normal, 2 abnormal; first is zero-based hop
};
struct EvalTotals {
  uint32_t trials=0, frames=0, alarms=0, detected=0, latencyHops=0;
  uint32_t bins[EVAL_BINS]={};
};
struct Evaluation {
  EvalTrial live, rows[EVAL_LIMIT]; EvalTotals totals[2];
  uint32_t liveBins[EVAL_BINS]={}, count=0, aborted=0;
  float threshold=0; bool invalidated=false;
  bool start(unsigned label,float t,uint32_t now){
    if(live.label||count>=EVAL_LIMIT||invalidated||label<1||label>2||!std::isfinite(t)||t<=0||(count&&threshold!=t))return false;
    threshold=t;live=EvalTrial{};live.label=label;live.startMs=now;memset(liveBins,0,sizeof(liveBins));return true;
  }
  void abort(){if(live.label){if(aborted<UINT32_MAX)++aborted;live=EvalTrial{};}}
  void invalidate(){abort();if(count)invalidated=true;}
  bool finish(){
    if(!live.label)return false;
    if(!live.frames){abort();return false;}
    auto &a=totals[live.label-1];++a.trials;a.frames+=live.frames;a.alarms+=live.alarms;
    if(live.first!=UINT32_MAX){++a.detected;a.latencyHops+=live.first;}
    for(unsigned i=0;i<EVAL_BINS;++i)a.bins[i]+=liveBins[i];
    rows[count++]=live;live=EvalTrial{};return true;
  }
  void record(float score,bool alarmActive){
    if(!live.label)return;
    if(!std::isfinite(score)||score<0){abort();return;}
    if(alarmActive){++live.alarms;if(live.first==UINT32_MAX)live.first=live.frames;}
    live.peak=fmaxf(live.peak,score);
    // Half-threshold bins [0,.5), ... [3.5,4), [4,infinity).
    unsigned b=unsigned(fminf(EVAL_BINS-1,score/threshold*2));++liveBins[b];
    if(++live.frames>=EVAL_HOPS)finish();
  }
};
struct EvalView {
  EvalTotals totals[2]; uint32_t count,aborted,frames; unsigned label; float threshold; bool invalidated;
};
inline EvalView evalView(const Evaluation &e){return {{e.totals[0],e.totals[1]},e.count,e.aborted,e.live.frames,e.live.label,e.threshold,e.invalidated};}

} // namespace soundanomaly
