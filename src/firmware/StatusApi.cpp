#include "State.h"
#include "HttpApi.h"
#include "Snapshot.h"

namespace soundanomaly {
void serveStatus() {
  Snapshot s;
  copySnapshot(s);
  uint32_t age=millis()-s.updatedMs;
  bool stale=age>(s.fitting?30000u:1000u);
  if(stale) s.valid=false;
  char buf[STATUS_JSON_CAP]; size_t used=0; buf[0]=0;
  appendJson(buf,sizeof(buf),used,"{\"score\":%.3f,\"smooth\":%.3f,\"threshold\":%.2f,\"level\":%.2f,\"profile\":%d,\"profiles\":%d,\"progress\":%d,\"events\":%lu,\"errors\":%lu,\"alarm\":%d,\"clip\":%d,\"collecting\":%d,\"fitting\":%d,\"paused\":%d,\"valid\":%d,\"bands\":[",s.score,s.smooth,s.threshold,s.level,s.profile+1,s.profiles,s.progress,(unsigned long)s.events,(unsigned long)s.errors,s.alarmActive,s.clip,s.collecting,s.fitting,s.paused,s.valid);
  for(int i=0;i<BANDS;++i) appendJson(buf,sizeof(buf),used,"%s%.1f",i?",":"",s.bands[i]);
  appendJson(buf,sizeof(buf),used,"],\"heat\":[");
  for(int i=0;i<HEAT_BANDS;++i) appendJson(buf,sizeof(buf),used,"%s%.1f",i?",":"",s.heat[i]);
  appendJson(buf,sizeof(buf),used,"],\"staticScore\":%.3f,\"temporalScore\":%.3f,\"temporalReady\":%d,\"overflows\":%lu,\"history\":[",s.staticScore,s.temporalScore,s.temporalReady,(unsigned long)s.overflows);
  for(int i=0;i<s.eventCount;++i) {
    const Event &e=s.recent[i];
    appendJson(buf,sizeof(buf),used,"%s{\"id\":%lu,\"start\":%lu,\"duration\":%lu,\"peak\":%.2f,\"profile\":%d,\"boot\":%lu,\"cluster\":%d,\"interrupted\":%d}",i?",":"",(unsigned long)e.id,(unsigned long)e.startMs,(unsigned long)e.durationMs,e.peak,e.profile+1,(unsigned long)e.boot,e.cluster,int(e.interrupted));
  }
  appendJson(buf,sizeof(buf),used,"],\"clusters\":[");
  for(int i=0;i<s.clusterCount;++i) appendJson(buf,sizeof(buf),used,"%s%lu",i?",":"",(unsigned long)s.clusterCounts[i]);
  appendJson(buf,sizeof(buf),used,"],\"clusterMeta\":[");
  for(int i=0;i<s.clusterCount;++i)appendJson(buf,sizeof(buf),used,"%s{\"label\":\"%s\",\"frozen\":%d,\"separation\":%.3f}",i?",":"",s.clusterMeta[i].label,s.clusterMeta[i].frozen,s.clusterSeparation[i]);
  appendJson(buf,sizeof(buf),used,"],\"archiveRevision\":%lu,\"labelSequence\":%lu,\"labelResult\":%d",(unsigned long)s.archiveRevision,(unsigned long)s.labelSequence,s.labelResult);
  appendJson(buf,sizeof(buf),used,",\"predictionScore\":%.3f,\"predictionReady\":%d,\"calibration\":%.3f,\"frameUs\":%lu,\"peakFrameUs\":%lu,\"slowFrames\":%lu",s.predictionScore,s.predictionReady,s.calibration,(unsigned long)s.frameUs,(unsigned long)s.peakFrameUs,(unsigned long)s.slowFrames);
  appendJson(buf,sizeof(buf),used,",\"recurrentScore\":%.3f,\"recurrentReady\":%d,\"driftScore\":%.3f,\"driftReady\":%d",s.recurrentScore,s.recurrentReady,s.driftScore,s.driftReady);
  appendJson(buf,sizeof(buf),used,",\"ageMs\":%lu,\"stale\":%d,\"freeInternal\":%lu,\"largestInternal\":%lu,\"freeExternal\":%lu,\"trainingExternal\":%d,\"adcDC\":%.2f,\"adcRms\":%.2f,\"adcClipPct\":%.3f,\"clippedFrames\":%lu,\"readTimeouts\":%lu,\"profileSwitches\":%lu,\"modelSaveError\":%d,\"archiveSaveError\":%d",(unsigned long)age,stale,(unsigned long)s.freeInternal,(unsigned long)s.largestInternal,(unsigned long)s.freeExternal,s.trainingExternal,s.adcDC,s.adcRms,s.adcClipPct,(unsigned long)s.clippedFrames,(unsigned long)s.readTimeouts,(unsigned long)s.profileSwitches,s.modelSaveError,s.archiveSaveError);
  appendJson(buf,sizeof(buf),used,",\"boot\":%lu,\"totalFrameUs\":%lu,\"peakTotalFrameUs\":%lu,\"slowTotalFrames\":%lu",(unsigned long)s.boot,(unsigned long)s.totalFrameUs,(unsigned long)s.peakTotalFrameUs,(unsigned long)s.slowTotalFrames);
  appendJson(buf,sizeof(buf),used,",\"perf\":{\"count\":%lu,\"featureUs\":%lu,\"analysisUs\":%lu,\"outputUs\":%lu,\"meanUs\":%lu,\"p95Bin\":%lu,\"bins\":[",(unsigned long)s.perf.count,(unsigned long)s.perf.featureUs,(unsigned long)s.perf.analysisUs,(unsigned long)s.perf.outputUs,(unsigned long)(s.perf.count?s.perf.totalUs/s.perf.count:0),(unsigned long)perfP95(s.perf));
  for(int i=0;i<PERF_BINS;++i)appendJson(buf,sizeof(buf),used,"%s%lu",i?",":"",(unsigned long)s.perf.bins[i]);
  appendJson(buf,sizeof(buf),used,"]}");
  appendJson(buf,sizeof(buf),used,",\"conditionProfile\":%d,\"conditionFrames\":%d,\"conditionHistoryCount\":%d,\"condition\":[",s.conditionProfile+1,s.conditionFrames,s.conditionHistoryCount);
  for(int i=0;i<s.profiles;++i){const auto &c=s.condition[i];
    appendJson(buf,sizeof(buf),used,"%s{\"windows\":%lu,\"discarded\":%lu,\"lastMs\":%lu,\"mean\":%.3f,\"peak\":%.3f,\"levelDelta\":%.3f,\"alarmPct\":%.3f,\"fast\":%.3f,\"slow\":%.3f,\"threshold\":%.2f}",i?",":"",(unsigned long)c.windows,(unsigned long)c.discarded,(unsigned long)c.lastMs,c.mean,c.peak,c.levelDelta,c.alarmPct,c.fast,c.slow,c.threshold);}
  appendJson(buf,sizeof(buf),used,"]");
  appendJson(buf,sizeof(buf),used,",\"trainGoal\":%d,\"trainAccepted\":%d,\"trainCapacity\":%d,\"fitPercent\":%d,\"fitPhase\":%d,\"trainQuiet\":%lu,\"trainRejected\":%lu,\"trainGaps\":%lu,\"invalidFrames\":%lu,\"splitQuiet\":[%lu,%lu,%lu]",s.trainGoal,s.trainAccepted,s.trainCapacity,s.fitPercent,s.fitPhase,(unsigned long)s.trainQuiet,(unsigned long)s.trainRejected,(unsigned long)s.trainGaps,(unsigned long)s.invalidFrames,(unsigned long)s.splitQuiet[0],(unsigned long)s.splitQuiet[1],(unsigned long)s.splitQuiet[2]);
  appendJson(buf,sizeof(buf),used,",\"scaleSaveError\":%d,\"scales\":[",s.scaleSaveError);
  for(int k=0;k<SCALE_COUNT;++k)appendJson(buf,sizeof(buf),used,"%s{\"enabled\":%d,\"ready\":%d,\"ratio\":%.3f,\"progress\":%d,\"fitBlocks\":%lu,\"calBlocks\":%lu}",k?",":"",s.scaleEnabled[k],s.scaleReady[k]&&!stale,s.scaleRatio[k],s.scaleProgress[k],(unsigned long)s.scaleFitBlocks[k],(unsigned long)s.scaleCalBlocks[k]);
  appendJson(buf,sizeof(buf),used,"]");
  appendJson(buf,sizeof(buf),used,",\"adaptState\":%d,\"baselineScore\":%.3f,\"workingScore\":%.3f,\"modelHealth\":[",s.adaptState,s.baselineScore,s.workingScore);
  for(int i=0;i<s.profiles;++i){const AdaptHealth &h=s.modelHealth[i];
    appendJson(buf,sizeof(buf),used,"%s{\"updates\":%lu,\"rejected\":%lu,\"rollbacks\":%lu,\"movement\":%.5f,\"anchorMean\":%.4f,\"locked\":%d}",i?",":"",(unsigned long)h.updates,(unsigned long)h.rejected,(unsigned long)h.rollbacks,h.movement,h.anchorMean,h.locked);}
  appendJson(buf,sizeof(buf),used,"]");
  const auto &ev=s.eval;
  appendJson(buf,sizeof(buf),used,",\"evaluation\":{\"label\":%u,\"frames\":%lu,\"count\":%lu,\"aborted\":%lu,\"threshold\":%.2f,\"invalidated\":%d,\"totals\":[",ev.label,(unsigned long)ev.frames,(unsigned long)ev.count,(unsigned long)ev.aborted,ev.threshold,ev.invalidated);
  for(int i=0;i<2;++i){const auto &a=ev.totals[i];appendJson(buf,sizeof(buf),used,"%s{\"trials\":%lu,\"frames\":%lu,\"alarms\":%lu,\"detected\":%lu,\"latencyHops\":%lu,\"bins\":[",i?",":"",(unsigned long)a.trials,(unsigned long)a.frames,(unsigned long)a.alarms,(unsigned long)a.detected,(unsigned long)a.latencyHops);
    for(unsigned j=0;j<EVAL_BINS;++j){appendJson(buf,sizeof(buf),used,"%s%lu",j?",":"",(unsigned long)a.bins[j]);}appendJson(buf,sizeof(buf),used,"]}");}
  appendJson(buf,sizeof(buf),used,"]}");
  const Reliability &r=s.reliability;
  appendJson(buf,sizeof(buf),used,",\"reliability\":{\"running\":%d,\"retryPending\":%d,\"failures\":%lu,\"recoveries\":%lu,\"attempts\":%lu,\"starts\":%lu,\"timeoutStreak\":%lu,\"lastStage\":%u,\"lastError\":%ld,\"lastFaultMs\":%lu,\"minInternal\":%lu,\"minLargest\":%lu,\"loopStack\":%lu,\"webStack\":%lu,\"resetReason\":%d}",r.running,r.retryPending,(unsigned long)r.failures,(unsigned long)r.recoveryRequests,(unsigned long)r.retryAttempts,(unsigned long)r.starts,(unsigned long)r.timeoutStreak,unsigned(r.lastStage),(long)r.lastError,(unsigned long)r.lastFaultMs,(unsigned long)(r.minInternal==UINT32_MAX?0:r.minInternal),(unsigned long)(r.minLargest==UINT32_MAX?0:r.minLargest),(unsigned long)r.loopStack,(unsigned long)uxTaskGetStackHighWaterMark(nullptr),s.resetReason);
  const SpectralView v=s.valid?s.spectral:SpectralView{};
  appendJson(buf,sizeof(buf),used,",\"spectral\":{\"ready\":%d,\"fluxReady\":%d,\"centroidHz\":%.2f,\"bandwidthHz\":%.2f,\"rolloffHz\":%.2f,\"dominantHz\":%.2f,\"entropy\":%.5f,\"flux\":%.5f,\"shares\":[%.5f,%.5f,%.5f,%.5f]}",v.ready,v.fluxReady,v.centroidHz,v.bandwidthHz,v.rolloffHz,v.dominantHz,v.entropy,v.flux,v.shares[0],v.shares[1],v.shares[2],v.shares[3]);
  const EffectsView fx=s.valid?s.effects:EffectsView{};
  appendJson(buf,sizeof(buf),used,",\"effects\":{\"ready\":%d,\"toneReady\":%d,\"shiftReady\":%d,\"repeatReady\":%d,\"levelReady\":%d,\"modulationReady\":%d,\"toneHz\":%.2f,\"concentration\":%.4f,\"shiftHz\":%.2f,\"shiftRate\":%.2f,\"levelChangeDb\":%.3f,\"crest\":%.3f,\"modulation\":%.3f,\"repetition\":%.4f}",fx.ready,fx.toneReady,fx.shiftReady,fx.repeatReady,fx.levelReady,fx.modulationReady,fx.toneHz,fx.concentration,fx.shiftHz,fx.shiftRate,fx.levelChangeDb,fx.crest,fx.modulation,fx.repetition);
  const HarmonicView hv=s.valid?s.harmonic:HarmonicView{};
  appendJson(buf,sizeof(buf),used,",\"harmonic\":{\"ready\":%d,\"deviationReady\":%d,\"stabilityReady\":%d,\"count\":%d,\"fundamentalHz\":%.2f,\"coverage\":%.5f,\"bandRatioDb\":%.3f,\"deviationPct\":%.4f,\"stabilityPct\":%.4f,\"shares\":[",hv.ready,hv.deviationReady,hv.stabilityReady,hv.count,hv.fundamentalHz,hv.coverage,hv.bandRatioDb,hv.deviationPct,hv.stabilityPct);
  for(int j=0;j<6;++j)appendJson(buf,sizeof(buf),used,"%s%.5f",j?",":"",hv.shares[j]);
  appendJson(buf,sizeof(buf),used,"],\"changeReady\":%d,\"dominantOrder\":%d,\"overtonePct\":%.3f,\"centroidOrder\":%.4f,\"changePct\":%.3f,\"detunePct\":[",hv.changeReady,hv.dominantOrder,hv.overtonePct,hv.centroidOrder,hv.changePct);
  for(int j=0;j<6;++j)appendJson(buf,sizeof(buf),used,"%s%.4f",j?",":"",hv.detunePct[j]);
  appendJson(buf,sizeof(buf),used,"]}");
  const PatternView pv=s.valid?s.pattern:PatternView{};
  appendJson(buf,sizeof(buf),used,",\"pattern\":{\"ready\":%d,\"kind\":%u,\"candidate\":%u,\"streak\":%u}",pv.ready,unsigned(pv.kind),unsigned(pv.candidate),unsigned(pv.streak));
  appendJson(buf,sizeof(buf),used,",\"dirty\":%d,\"storageError\":%d,\"commandSequence\":%lu,\"commandResult\":%d,\"token\":\"%s\"}",s.archiveDirty,s.storageError,(unsigned long)s.commandSequence,s.commandResult,controlToken);
  server.sendHeader("Cache-Control","no-store"); if(used>=sizeof(buf)-1){server.send(500,"text/plain","Status capacity exceeded");return;} server.send(200,"application/json",buf);
}

} // namespace soundanomaly
