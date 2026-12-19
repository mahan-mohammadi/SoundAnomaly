#include "State.h"
#include "TemporalModel.h"
#include "MultiscaleModel.h"
#include "FrameProcessing.h"
#include "ModelStorage.h"
#include "RecurrentModel.h"
#include "AdaptiveModel.h"
#include "DriftCalibration.h"
#include "PredictorModel.h"
#include "Condition.h"
#include "FeatureExtraction.h"
#include "TrainingWorkspace.h"
#include "Snapshot.h"
#include "EventArchive.h"
#include "../../ProfileBackup.h"

namespace soundanomaly {

bool retainProfile(int active,float current,float best,float threshold) {
  return active>=0 && current<0.7f*threshold && current<=best+PROFILE_MARGIN;
}
void processFrame() {
  uint32_t started=micros();
  ++frameTick;
  float x[FEATURE_DIM],rms,z[FEATURE_DIM]; bool clip=features(x,rms,!collecting&&store.count>0),quiet=rms<QUIET;
  uint32_t featureElapsed=micros()-started;
  lastStatic=lastTemporal=lastPrediction=lastRecurrent=lastDrift=0;temporalReady=predictionReady=recurrentReady=driftReady=false;calibrationFactor=1;
  bool finite=finiteFeatures(x,rms);
  if(!finite||collecting||!store.count) { spectral.reset(); effects.reset(); harmonic.reset(); pattern.reset(); }
  if(!finite)++invalidFrames;
  if(clip)++clippedFrames;
  if(clip||!finite) {frameTick+=RING; if(collecting&&!fitPending)++trainingGaps;}
  float score=0,ae=0;lastBaseline=lastWorking=0;adaptState=0;
  if(collecting) {
    if(!fitPending && ((collectSkip^=1)==0)) {
      if(clip||!finite)++rejectedTraining;
      else {
        memcpy(training[learned],x,sizeof(x)); quietFrame[learned]=quiet; trainingTick[learned]=frameTick;
        if(quiet){++quietTraining;++splitQuiet[learned<FIT?0:learned<CAL?1:2];}
        if(++learned==TRAIN) fitPending=true;
      }
    }
  } else if(clip||!finite||!store.count) { endEvidence(); }
  else {
    int best=-1; score=1e9f; float currentScore=1e9f,currentAE=0,currentBase=0,currentWork=0;
    for(unsigned i=0;i<store.count;++i) {
      float e,b,w;float candidate=guardedScore(i,x,quiet,e,b,w);
      if(int(i)==activeProfile) {currentScore=candidate;currentAE=e;currentBase=b;currentWork=w;}
      if(candidate<score) {score=candidate;ae=e;best=i;lastBaseline=b;lastWorking=w;}
    }
    // Avoid near-tie profile oscillations, but never retain a profile close to alarm threshold.
    if(retainProfile(activeProfile,currentScore,score,store.threshold)) {
      best=activeProfile;score=currentScore;ae=currentAE;lastBaseline=currentBase;lastWorking=currentWork;
    }
    if(best!=activeProfile) { resetScales();if(activeProfile>=0) ++profileSwitches; activeProfile=best; stableFrames=accepted=adaptSafeFrames=0; }
    if(stableFrames<1000) ++stableFrames;
    lastStatic=score;
    // Select profile by static score, then evaluate its temporal model only
    // after a stable same-profile interval. Ordinary mode changes get a grace period.
    const Model &m=store.profiles[best]; calibrationFactor=m.calibration;
    lastTemporal=temporalScoreFor(m,x,quiet,best,temporalReady)/calibrationFactor;
    lastPrediction=predictionScoreFor(m,x,quiet,best,predictionReady)/calibrationFactor;
    lastRecurrent=recurrentScoreFor(m,x,quiet,best,recurrentReady)/calibrationFactor;
    score=fmaxf(score,fmaxf(lastTemporal,fmaxf(lastPrediction,lastRecurrent)));
    memcpy(previous[ringHead],x,sizeof(x)); previousQuiet[ringHead]=quiet;previousProfile[ringHead]=best;
    previousStaticNormal[ringHead]=lastStatic<store.threshold;
    ringHead=(ringHead+1)%RING; if(ringCount<RING) ++ringCount;
    updateScales(m,best,x,quiet);
    const float t=store.threshold;
    // Exponential smoothing gives persistent borderline changes more weight.
    smoothScore=0.90f*smoothScore+0.10f*fminf(score,2*t);
    bool wasAlarm=alarmActive;
    if(score>=t) { if(above<3) ++above; } else above=0;
    if(above>=3 || score>=2*t || (smoothScore>=0.85f*t && score>=0.8f*t)) alarmActive=true;
    if(score<0.70f*t && smoothScore<0.65f*t) { if(below<8) ++below; } else below=0;
    if(below>=8) alarmActive=false;
    if(!wasAlarm && alarmActive) {
      history[eventHead]={++events,millis(),0,score,best,bootId,0,false};
      memset(fingerprint,0,sizeof(fingerprint));fingerprintFrames=0;
      eventHead=(eventHead+1)%HISTORY; if(eventCount<HISTORY) ++eventCount;
    }
    if(alarmActive && score>=0.8f*t) accumulateFingerprint(x);
    if((alarmActive || wasAlarm) && eventCount) {
      Event &e=history[(eventHead+HISTORY-1)%HISTORY];
      e.peak=fmaxf(e.peak,score); e.durationMs=millis()-e.startMs;
    }
    if(wasAlarm && !alarmActive) finishEvent(false);
    portENTER_CRITICAL(&snapshotMux);evaluation.record(score,alarmActive);portEXIT_CRITICAL(&snapshotMux);
    recordCondition(best,lastBaseline,x[0]-m.center[0],alarmActive);
    // Freeze the drift accumulator during alarms and profile transitions.
    if(!alarmActive&&!wasAlarm&&stableFrames>=16&&score<0.8f*t)
      lastDrift=updateDrift(m,best,x,quiet,driftReady);
    // Learn only after stable, low-error, drift-checked frames. An alarm,
    // gap, profile change, drift or manual pause restarts the safe streak.
    bool detectorsReady=(!(m.time[0].valid||m.time[1].valid)||temporalReady)&&
      (!m.pred.valid||predictionReady)&&(!m.rnn.valid||recurrentReady);
    bool eligible=scalesNormal()&&!alarmActive&&!wasAlarm&&!quiet&&stableFrames>=RING&&detectorsReady&&
      score<0.55f*t&&smoothScore<0.55f*t&&lastBaseline<0.55f*t;
    adaptState=adaptationGate(paused,adaptHealth[best].locked,driftReady,lastDrift,eligible,adaptSafeFrames);
    if(adaptState==5&&!scalesNormal())adaptState=8;
    if(adaptState==6){
      if(++accepted==8){accepted=0;normalize(m,x,z,false);
        if(!onlineUpdate(best,z)){adaptState=2;adaptSafeFrames=0;}}
    }else accepted=0;
  }
  // Publish every frame; Serial output is decimated for plotting.
  frameUs=micros()-started;peakFrameUs=std::max(peakFrameUs,frameUs);if(frameUs>=16000) ++slowFrames;
  if(!finite) {adcDC=adcRms=adcClipPct=0;memset(spectrum,0,sizeof(spectrum));memset(heat,0,sizeof(heat));}
  publish(score,ae,finite?x[0]:0,clip,finite&&!clip&&!collecting&&store.count>0);
  if(++reportFrames>=6) {
    Serial.printf("Score:%.2f\tStatic:%.2f\tTemporal:%.2f\tPredict:%.2f\tRNN:%.2f\tDrift:%.2f\tSmooth:%.2f\tThreshold:%.2f\tLevel:%.2f\tAnomaly:%d\tClip:%d\tProfile:%d\tTraining:%d\tEvents:%lu\tErrors:%lu\n",
      score,lastStatic,lastTemporal,lastPrediction,lastRecurrent,lastDrift,smoothScore,store.threshold,x[0],int(alarmActive),int(clip),activeProfile+1,
      collecting?100*learned/TRAIN:100,(unsigned long)events,(unsigned long)dropped);
    reportFrames=0;
  }
  // Includes publication and the occasional serial report. Published on the next frame.
  totalFrameUs=micros()-started;peakTotalFrameUs=std::max(peakTotalFrameUs,totalFrameUs);if(totalFrameUs>=16000)++slowTotalFrames;
  recordPerf(featureElapsed,frameUs-featureElapsed,totalFrameUs-frameUs,totalFrameUs);
}

} // namespace soundanomaly
