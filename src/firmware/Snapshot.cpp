#include "State.h"
#include "Snapshot.h"

namespace soundanomaly {

Snapshot snapshot={};
portMUX_TYPE snapshotMux=portMUX_INITIALIZER_UNLOCKED;
Evaluation evaluation;

void publish(float score,float ae,float level,bool clip,bool valid) {
  uint32_t now=millis();
  if(!lastHealthMs || uint32_t(now-lastHealthMs)>=1000) {
    lastHealthMs=now;
    freeInternal=heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    largestInternal=heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    freeExternal=heap_caps_get_free_size(MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    reliability.heap(freeInternal,largestInternal);reliability.loopStack=uxTaskGetStackHighWaterMark(nullptr);
  }
  Snapshot s={}; s.reliability=reliability;s.resetReason=bootResetReason; if(valid) { s.spectral=spectral.view; s.effects=effects.view; s.harmonic=harmonic.view; s.pattern=pattern.view; } memcpy(s.condition,conditionSummary,sizeof(conditionSummary));s.conditionProfile=conditionAcc.profile;s.conditionFrames=conditionAcc.count;s.conditionHistoryCount=conditionCount; s.updatedMs=now;s.clippedFrames=clippedFrames;s.readTimeouts=readTimeouts;
  s.profileSwitches=profileSwitches;s.freeInternal=freeInternal;s.freeExternal=freeExternal;s.largestInternal=largestInternal;
  s.adcDC=adcDC;s.adcRms=adcRms;s.adcClipPct=adcClipPct;s.trainingExternal=trainingExternal;
  s.modelSaveError=modelSaveError;s.archiveSaveError=archiveSaveError;
  s.adaptState=adaptState;s.baselineScore=lastBaseline;s.workingScore=lastWorking;
  memcpy(s.modelHealth,adaptHealth,sizeof(adaptHealth));
  s.scaleSaveError=scaleSaveError;
  if(activeProfile>=0&&activeProfile<int(store.count))for(int k=0;k<SCALE_COUNT;++k){
    const ScaleModel &sm=scaleStore.profiles[activeProfile].scales[k];const ScaleState &st=scaleState[k];
    s.scaleEnabled[k]=sm.enabled;s.scaleReady[k]=valid&&st.ready;s.scaleRatio[k]=st.score;
    s.scaleProgress[k]=100*st.count/SCALE_ROWS[k];s.scaleFitBlocks[k]=sm.fitBlocks;s.scaleCalBlocks[k]=sm.calBlocks;
  }
  s.score=score; s.smooth=smoothScore; s.threshold=store.threshold;
  s.level=level; s.ae=ae; s.staticScore=lastStatic; s.temporalScore=lastTemporal;
  s.temporalReady=temporalReady; s.predictionReady=predictionReady; s.predictionScore=lastPrediction; s.calibration=calibrationFactor;
  s.recurrentScore=lastRecurrent;s.recurrentReady=recurrentReady;s.driftScore=lastDrift;s.driftReady=driftReady;
  s.frameUs=frameUs;s.peakFrameUs=peakFrameUs;s.slowFrames=slowFrames; s.overflows=adcOverflows; memcpy(s.heat,heat,sizeof(heat)); s.profile=activeProfile; s.profiles=store.count;
  s.perf=perf;
  s.totalFrameUs=totalFrameUs;s.peakTotalFrameUs=peakTotalFrameUs;s.slowTotalFrames=slowTotalFrames;
  s.progress=collecting ? 100*learned/TRAIN : 100;
  s.trainGoal=TRAIN;s.trainAccepted=learned;s.trainCapacity=trainingCapacity;
  s.fitPercent=fittingPercent;s.fitPhase=fittingPhase;s.trainQuiet=quietTraining;
  s.trainRejected=rejectedTraining;s.trainGaps=trainingGaps;s.invalidFrames=invalidFrames;
  memcpy(s.splitQuiet,splitQuiet,sizeof(splitQuiet));
  s.alarmActive=alarmActive; s.clip=clip; s.collecting=collecting; s.fitting=fitPending; s.paused=paused; s.valid=valid;
  s.events=events; s.errors=dropped; s.eventCount=eventCount;
  s.boot=bootId;s.clusterCount=archive.clusterCount;s.archiveDirty=archiveDirty;s.storageError=modelSaveError||archiveSaveError||scaleSaveError;
  s.commandSequence=commandSequence;s.commandResult=commandResult;
  for(int i=0;i<s.clusterCount;++i) s.clusterCounts[i]=archive.clusters[i].count;
  memcpy(s.clusterMeta,clusterMeta,sizeof(clusterMeta));memcpy(s.clusterSeparation,clusterSeparation,sizeof(clusterSeparation));
  s.archiveRevision=archiveRevision;s.labelSequence=labelSequence;s.labelResult=labelResult;
  memcpy(s.bands,spectrum,sizeof(s.bands));
  for(int i=0;i<eventCount;++i) s.recent[i]=history[(eventHead+HISTORY-1-i)%HISTORY];
  portENTER_CRITICAL(&snapshotMux); s.eval=evalView(evaluation); snapshot=s; portEXIT_CRITICAL(&snapshotMux);
}

void copySnapshot(Snapshot &out) {
  portENTER_CRITICAL(&snapshotMux);out=snapshot;portEXIT_CRITICAL(&snapshotMux);
}

} // namespace soundanomaly
