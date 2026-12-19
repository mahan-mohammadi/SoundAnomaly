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

// Only the last slot can be removed, keeping earlier profile numbers stable.
void executeLifecycle(const ProfileEdit &e){
  if(e.boot!=bootId||e.revision!=profileRevision){profileResult=4;return;}
  if(!paused||alarmActive||collecting||fitPending||evaluation.live.label||!e.id||e.id>store.count||modelSaveError)return;
  const unsigned i=e.id-1;
  if(e.expectedHash!=hashBytes(&store.profiles[i],sizeof(Model))){profileResult=4;return;}
  const bool removing=e.action==PROFILE_DELETE;
  if(removing){if(store.count<=1||e.id!=store.count)return;}
  else if(e.action==PROFILE_REPLACE){
    if(!validBackup(e.backup))return;
    for(unsigned j=0;j<store.count;++j)if(!memcmp(&store.profiles[j],&e.backup.model,sizeof(Model)))return;
  }else return;
  stopADC();
  // Clear historical observation identities before reusing a slot.
  if(!(e.keepOtherHistory?migrateLongHistory(i):eraseLongHistory())){profileResult=6;startADC();return;}
  if(e.keepOtherHistory)migrateCondition(i);else resetCondition();
  portENTER_CRITICAL(&snapshotMux);evaluation.invalidate();portEXIT_CRITICAL(&snapshotMux);
  static Model prior;prior=store.profiles[i];
  const unsigned oldCount=store.count;
  if(removing){store.profiles[i]=Model{};--store.count;}
  else store.profiles[i]=e.backup.model;
  store.checksum=checksumStore();
  Preferences p;bool ok=p.begin("sound-v8",false,"sounddata");
  if(ok){ok=p.putBytes("profiles",&store,sizeof(store))==sizeof(store);p.end();}
  if(!ok){store.count=oldCount;store.profiles[i]=prior;store.checksum=checksumStore();modelSaveError=true;profileResult=7;startADC();return;}
  modelSaveError=false;
  scaleStore.profiles[i]=removing?ScaleProfile{}:e.backup.scale;
  profileNames[i]=ProfileName{};
  if(!removing){profileNames[i].hash=hashBytes(&store.profiles[i],sizeof(Model));strcpy(profileNames[i].name,e.backup.name);initAdaptiveProfile(i);}
  memset(&drift[i],0,sizeof(DriftState));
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
