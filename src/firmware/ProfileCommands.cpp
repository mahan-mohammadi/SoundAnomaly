#include "State.h"
#include "ModelStorage.h"
#include "AdaptiveModel.h"
#include "Condition.h"
#include "ProfileCommands.h"
#include "Snapshot.h"
#include "Acquisition.h"
#include "../../LongHistory.h"
#include "../../ProfileBackup.h"

namespace soundanomaly {

// Remove slot i and close the gap, moving every per-slot RAM structure together so
// profile numbers stay contiguous. The caller has already stopped acquisition.
static void closeSlot(unsigned i){
  const unsigned last=store.count-1;
  for(unsigned j=i;j<last;++j){
    store.profiles[j]=store.profiles[j+1];scaleStore.profiles[j]=scaleStore.profiles[j+1];profileNames[j]=profileNames[j+1];
    drift[j]=drift[j+1];liveModels[j]=liveModels[j+1];adaptHealth[j]=adaptHealth[j+1];
  }
  store.profiles[last]=Model{};scaleStore.profiles[last]=ScaleProfile{};profileNames[last]=ProfileName{};
  drift[last]=DriftState{};liveModels[last]=Model{};adaptHealth[last]=AdaptHealth{};
  --store.count;
}
// Exact inverse of closeSlot for a failed model save (the removed slot's adaptive session restarts).
static void reopenSlot(unsigned i,unsigned oldCount,const Model &model,const ScaleProfile &scale,const ProfileName &name,const DriftState &d){
  for(unsigned j=oldCount-1;j>i;--j){
    store.profiles[j]=store.profiles[j-1];scaleStore.profiles[j]=scaleStore.profiles[j-1];profileNames[j]=profileNames[j-1];
    drift[j]=drift[j-1];liveModels[j]=liveModels[j-1];adaptHealth[j]=adaptHealth[j-1];
  }
  store.profiles[i]=model;scaleStore.profiles[i]=scale;profileNames[i]=name;drift[i]=d;
  store.count=oldCount;initAdaptiveProfile(i);
}

// Any profile can be deleted. Deleting before the last slot renumbers later profiles, so
// slot-based history cannot be kept and the "reset all history" policy is mandatory.
void executeLifecycle(const ProfileEdit &e){
  if(e.boot!=bootId||e.revision!=profileRevision){profileResult=4;return;}
  if(!paused||alarmActive||collecting||fitPending||evaluation.live.label||!e.id||e.id>store.count||modelSaveError)return;
  const unsigned i=e.id-1;
  if(e.expectedHash!=hashBytes(&store.profiles[i],sizeof(Model))){profileResult=4;return;}
  const bool removing=e.action==PROFILE_DELETE;
  if(removing){if(store.count<=1||(e.id!=store.count&&e.keepOtherHistory))return;}
  else if(e.action==PROFILE_REPLACE){
    if(!validBackup(e.backup))return;
    for(unsigned j=0;j<store.count;++j)if(!memcmp(&store.profiles[j],&e.backup.model,sizeof(Model)))return;
  }else return;
  stopADC();
  // Clear historical observation identities before reusing a slot.
  if(!(e.keepOtherHistory?migrateLongHistory(i):eraseLongHistory())){profileResult=6;startADC();return;}
  if(e.keepOtherHistory)migrateCondition(i);else resetCondition();
  portENTER_CRITICAL(&snapshotMux);evaluation.invalidate();portEXIT_CRITICAL(&snapshotMux);
  static Model prior;static ScaleProfile priorScale;static ProfileName priorName;static DriftState priorDrift;
  prior=store.profiles[i];priorScale=scaleStore.profiles[i];priorName=profileNames[i];priorDrift=drift[i];
  const unsigned oldCount=store.count;
  if(removing)closeSlot(i);
  else store.profiles[i]=e.backup.model;
  store.checksum=checksumStore();
  Preferences p;bool ok=p.begin("sound-v8",false,"sounddata");
  if(ok){ok=p.putBytes("profiles",&store,sizeof(store))==sizeof(store);p.end();}
  if(!ok){
    if(removing)reopenSlot(i,oldCount,prior,priorScale,priorName,priorDrift);else store.profiles[i]=prior;
    store.count=oldCount;store.checksum=checksumStore();modelSaveError=true;profileResult=7;startADC();return;
  }
  modelSaveError=false;
  if(removing){
    // Detector state refers to slot numbers; reselect the best profile on the next frame.
    activeProfile=-1;
  }else{
    scaleStore.profiles[i]=e.backup.scale;
    profileNames[i]=ProfileName{};
    profileNames[i].hash=hashBytes(&store.profiles[i],sizeof(Model));strcpy(profileNames[i].name,e.backup.name);initAdaptiveProfile(i);
    memset(&drift[i],0,sizeof(DriftState));
  }
  const bool scaleOK=saveScales(),nameOK=saveProfileMetadata();
  ++profileRevision;profileResult=scaleOK&&nameOK?1:8;
  startADC();
}
void executeProfile(const ProfileEdit &e){
  ++profileSequence;profileResult=2;
  if(evaluation.live.label){refreshProfileCache(false);return;}
  if(e.action!=PROFILE_LEGACY){executeLifecycle(e);refreshProfileCache(false);publish(0,0,0,false,false);return;}
  if(!e.id){portENTER_CRITICAL(&snapshotMux);evaluation.invalidate();portEXIT_CRITICAL(&snapshotMux);}
  if(e.boot!=bootId||e.revision!=profileRevision)profileResult=4;
  else if(!alarmActive&&!fitPending&&(!collecting||(!store.count&&!e.id))){
    if(e.id){
      if(e.id<=store.count){unsigned i=e.id-1;ProfileName old=profileNames[i];stopADC();
        profileNames[i].hash=hashBytes(&store.profiles[i],sizeof(Model));strcpy(profileNames[i].name,e.backup.name);
        if(saveProfileMetadata()){++profileRevision;profileResult=1;}else{profileNames[i]=old;profileResult=3;}
        startADC();}
    }else if(store.count<MAX_PROFILES&&validBackup(e.backup)){
      bool duplicate=false;for(unsigned i=0;i<store.count;++i)if(!memcmp(&store.profiles[i],&e.backup.model,sizeof(Model)))duplicate=true;
      if(!duplicate){
        stopADC();unsigned i=store.count;const bool wasCollecting=collecting,oldModelError=modelSaveError;
        Model old=store.profiles[i];ScaleProfile oldScale=scaleStore.profiles[i];ProfileName oldName=profileNames[i];
        store.profiles[i]=e.backup.model;scaleStore.profiles[i]=e.backup.scale;++store.count;
        // Save advisory first: if model save fails, the extra advisory is ignored on restart.
        bool scaleOK=saveScales();bool modelOK=false;
        if(scaleOK){store.checksum=checksumStore();Preferences p;if(p.begin("sound-v8",false,"sounddata")){modelOK=p.putBytes("profiles",&store,sizeof(store))==sizeof(store);p.end();}}
        if(modelOK){modelSaveError=false;initAdaptiveProfile(i);memset(&drift[i],0,sizeof(DriftState));collecting=false;fitPending=false;learned=TRAIN;fittingPercent=100;fittingPhase=0;
          profileNames[i].hash=hashBytes(&store.profiles[i],sizeof(Model));strcpy(profileNames[i].name,e.backup.name);
          ++profileRevision;profileResult=saveProfileMetadata()?1:5;
        }else{--store.count;store.profiles[i]=old;scaleStore.profiles[i]=oldScale;profileNames[i]=oldName;store.checksum=checksumStore();collecting=wasCollecting;modelSaveError=oldModelError||scaleOK;profileResult=3;}
        startADC();
      }
    }
  }
  refreshProfileCache(false);publish(0,0,0,false,false);
}

} // namespace soundanomaly
