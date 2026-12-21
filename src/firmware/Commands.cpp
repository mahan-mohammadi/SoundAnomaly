#include "State.h"
#include "ModelStorage.h"
#include "Commands.h"
#include "AdaptiveModel.h"
#include "Condition.h"
#include "TrainingWorkspace.h"
#include "Snapshot.h"
#include "EventArchive.h"
#include "Acquisition.h"
#include "../../LongHistory.h"
#include "../../ProfileBackup.h"

namespace soundanomaly {

char controlToken[17]={};
int commandResult=0; uint32_t commandSequence=0;

void executeCommand(int c) {
  if(c=='?' || c=='i' || c=='I') {Serial.printf("# 1/2/5/0 start or restart 38.4s/2min/5min/10min; n add with last duration, c cancel additional, p pause adaptation, b restore baseline and pause, +/- sensitivity, s save, r erase profiles, x erase archive, u normal trial, v abnormal trial, y finish trial, z reset evaluation; profiles %u/%d\n",(unsigned)store.count,MAX_PROFILES);return;}
  if(c>='A'&&c<='Z') c+='a'-'A';
  if(!strchr("rncp+-sxb1250uvyz",c) || !c) return;
  commandResult=1; ++commandSequence;
  if(strchr("uvyz",c)) {
    portENTER_CRITICAL(&snapshotMux);
    if(c=='u'||c=='v'){
      if(!paused||collecting||fitPending||alarmActive||!store.count||!snapshot.valid||uint32_t(millis()-snapshot.updatedMs)>1000||!evaluation.start(c=='u'?1:2,store.threshold,millis()))commandResult=2;
    }else if(c=='y'){if(!evaluation.finish())commandResult=2;}
    else if(evaluation.live.label)commandResult=2;
    else evaluation=Evaluation{};
    portEXIT_CRITICAL(&snapshotMux);
    return;
  }
  if(evaluation.live.label){commandResult=2;return;}
  // Retain results for export, but require a new session after any potentially
  // model-changing operation (including unsuccessful attempts).
  if(strchr("rncpb+-1250",c)){portENTER_CRITICAL(&snapshotMux);evaluation.invalidate();portEXIT_CRITICAL(&snapshotMux);}
  if(commandGoal(c)) {
    if(fitPending||(!collecting&&store.count>=MAX_PROFILES)||!setTrainingGoal(commandGoal(c))) commandResult=2;
    else {beginCollection();filled=0;publish(0,0,0,false,false);}
  } else if(c=='r') {
    stopADC(); Preferences prefs; bool ok=false;
    if(prefs.begin("sound-v8",false,"sounddata")) {ok=!prefs.isKey("profiles")||prefs.remove("profiles");if(ok)scaleSaveError=prefs.isKey("scales12")&&!prefs.remove("scales12");prefs.end();}
    if(ok) {modelSaveError=false; resetStore();bool names=saveProfileMetadata();refreshProfileCache();bool h=eraseLongHistory();if(scaleSaveError||!h||!names)commandResult=3;} else {modelSaveError=true;commandResult=3;}
    publish(0,0,0,false,false); startADC();
   } else if(c=='x') {
    if(alarmActive||collecting) commandResult=2;
    else {
      stopADC();Preferences prefs;bool ok=false;
      if(prefs.begin("sound-v8",false,"sounddata")) {ok=!prefs.isKey("events")||prefs.remove("events");prefs.end();}
      if(ok) {
        memset(&archive,0,sizeof(archive));memset(history,0,sizeof(history));memset(clusterMeta,0,sizeof(clusterMeta));refreshSeparation();++archiveRevision;
        eventCount=eventHead=0;events=0;archiveDirty=archiveSaveError=false;lastCheckpoint=millis();
      } else commandResult=3;
      publish(0,0,0,false,false);startADC();
    }
  } else if(c=='n') {
    if(collecting||store.count>=MAX_PROFILES) commandResult=2;
    else {beginCollection();filled=0;publish(0,0,0,false,false);}
  } else if(c=='c') {
    if(collecting&&store.count>0) {collecting=fitPending=false;learned=0;quietTraining=rejectedTraining=trainingGaps=0;memset(splitQuiet,0,sizeof(splitQuiet));fittingPercent=fittingPhase=0;filled=0;endEvidence();}
    else commandResult=2;
  } else if(c=='b') {
    if(!store.count||collecting||fitPending||alarmActive)commandResult=2;
    else {rollbackAdaptive();endEvidence();publish(0,0,0,false,false);}
  } else if(c=='p') {paused=!paused;adaptSafeFrames=accepted=0;}
  else if(c=='+'||c=='-') {const float next=c=='+'?fminf(12,store.threshold+0.5f):fmaxf(2,store.threshold-0.5f);if(next!=store.threshold){discardCondition();store.threshold=next;}}
  else if(c=='s') {
    if(!store.count||collecting||alarmActive) commandResult=2;
    else {stopADC();publish(0,0,0,false,false);bool m=saveStore(),a=saveArchive(),h=saveLongHistory();if(!m||!a||!h) commandResult=3;startADC();}
  }
  Serial.printf("# Command %c result %d\n",c,commandResult);
}
void executeThreshold(unsigned tenths){
  commandResult=1;++commandSequence;
  if(tenths<20||tenths>120||evaluation.live.label){commandResult=2;}
  else{
    portENTER_CRITICAL(&snapshotMux);evaluation.invalidate();portEXIT_CRITICAL(&snapshotMux);
    const float next=float(tenths)/10.0f;
    if(next!=store.threshold){discardCondition();store.threshold=next;}
  }
  Serial.printf("# Sensitivity threshold %u.%u result %d\n",tenths/10,tenths%10,commandResult);
}
void executeLabel(const LabelEdit &edit){
  ++labelSequence;labelResult=2;
  if(evaluation.live.label)return;
  if(edit.boot!=bootId||edit.revision!=archiveRevision){labelResult=4;return;}
  if(alarmActive||collecting||fitPending||edit.id<1||unsigned(edit.id)>archive.clusterCount||!validLabel(edit.meta.label)||edit.meta.frozen>1)return;
  ClusterMeta &m=clusterMeta[edit.id-1];
  if(!strcmp(m.label,edit.meta.label)&&m.frozen==edit.meta.frozen){labelResult=1;return;}
  const ClusterMeta old=m;stopADC();publish(0,0,0,false,false);m=edit.meta;
  if(saveArchive()){++archiveRevision;labelResult=1;}
  else {m=old;labelResult=3;}
  publish(0,0,0,false,false);startADC();
}

} // namespace soundanomaly
