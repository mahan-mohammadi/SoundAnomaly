#include "State.h"
#include "Condition.h"
#include "../../LongHistory.h"

namespace soundanomaly {

ConditionAccumulator conditionAcc;
ConditionSummary conditionSummary[MAX_PROFILES]={};
ConditionWindow conditionHistory[CONDITION_HISTORY]={};
int conditionHead=0, conditionCount=0;

// Audio loop owns the accumulator and summaries. Only completed history is shared.
void discardCondition(){
  if(conditionAcc.count&&conditionAcc.profile>=0){auto &c=conditionSummary[conditionAcc.profile];if(c.discarded<UINT32_MAX)++c.discarded;}
  conditionAcc=ConditionAccumulator{};
}
void resetCondition(){
  conditionAcc=ConditionAccumulator{};memset(conditionSummary,0,sizeof(conditionSummary));
  portENTER_CRITICAL(&snapshotMux);conditionHead=conditionCount=0;portEXIT_CRITICAL(&snapshotMux);
}
void migrateCondition(int profile){
  // Acquisition has already stopped; an incomplete window cannot cross the gap.
  discardCondition();conditionSummary[profile]=ConditionSummary{};
  portENTER_CRITICAL(&snapshotMux);
  removeProfileRows(conditionHistory,conditionHead,conditionCount,CONDITION_HISTORY,profile);
  portEXIT_CRITICAL(&snapshotMux);
}
void recordCondition(int profile,float baseline,float levelDelta,bool alarmNow){
  if(profile<0||profile>=MAX_PROFILES||!std::isfinite(baseline)||!std::isfinite(levelDelta)){discardCondition();return;}
  if(conditionAcc.profile!=profile){discardCondition();conditionAcc.profile=profile;}
  // Bound outliers for descriptive summaries only; the original scores remain untouched.
  baseline=fminf(100,fmaxf(0,baseline));levelDelta=fminf(120,fmaxf(-120,levelDelta));
  auto &a=conditionAcc;a.sum+=baseline;a.peak=fmaxf(a.peak,baseline);a.levelSum+=levelDelta;a.alarmCount+=alarmNow;
  if(++a.count<CONDITION_FRAMES)return;
  auto &c=conditionSummary[profile];
  c.mean=a.sum/CONDITION_FRAMES;c.peak=a.peak;c.levelDelta=a.levelSum/CONDITION_FRAMES;c.alarmPct=100.0f*a.alarmCount/CONDITION_FRAMES;
  if(!c.windows)c.fast=c.slow=c.mean;
  else {c.fast+=(c.mean-c.fast)/3.0f;c.slow+=(c.mean-c.slow)*(2.0f/31.0f);}
  if(c.windows<UINT32_MAX)++c.windows;
  c.lastMs=millis();c.threshold=store.threshold;
  ConditionWindow w={c.lastMs,c.windows,profile,c.mean,c.peak,c.levelDelta,c.alarmPct,c.fast,c.slow,c.threshold};
  portENTER_CRITICAL(&snapshotMux);
  conditionHistory[conditionHead]=w;conditionHead=(conditionHead+1)%CONDITION_HISTORY;
  if(conditionCount<CONDITION_HISTORY)++conditionCount;
  portEXIT_CRITICAL(&snapshotMux);
  recordLong(w);
  conditionAcc=ConditionAccumulator{};conditionAcc.profile=profile;
}

} // namespace soundanomaly
