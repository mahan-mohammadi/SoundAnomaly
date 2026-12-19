#include "State.h"
#include "CommandMailbox.h"
#include "Runtime.h"
#include "ModelStorage.h"
#include "Commands.h"
#include "NumericAndDspInit.h"
#include "ProfileCommands.h"
#include "TrainingWorkspace.h"
#include "Snapshot.h"
#include "EventArchive.h"
#include "Network.h"
#include "Acquisition.h"
#include "ModelFitting.h"
#include "../../LongHistory.h"
#include "../../ProfileBackup.h"

namespace soundanomaly {

void firmwareSetup() {
  Serial.begin(115200); delay(800);bootResetReason=int(esp_reset_reason());
  if(!allocateWorkspace(MAX_TRAIN,true)&&!allocateWorkspace(9375,true)&&
     !allocateWorkspace(DEFAULT_TRAIN,true)&&!allocateWorkspace(MIN_TRAIN,false)) {
    Serial.println("# Training workspace allocation failed; enable OPI PSRAM");while(true) delay(1000);
  }
  setTrainingGoal(trainingCapacity>=DEFAULT_TRAIN?DEFAULT_TRAIN:MIN_TRAIN);
  Serial.printf("# Training workspace: %u bytes (%s), capacity %d\n",(unsigned)workspaceBytes(trainingCapacity),trainingExternal?"PSRAM":"internal SRAM",trainingCapacity);
  initDSP();
  if(loadStore()) {loadLongHistory();collecting=false;learned=TRAIN;Serial.printf("# Loaded %u profiles\n",(unsigned)store.count);}
  else resetStore();
  loadProfileMetadata();refreshProfileCache();
  bootId=esp_random(); loadArchive(); archiveSaveError=storageError; lastCheckpoint=millis();
  publish(0,0,0,false,false); startDashboard(); startADC();publish(0,0,0,false,false);
}
void firmwareLoop() {
  while(Serial.available()) {int c=Serial.read();if(c!='\n'&&c!='\r')executeCommand(c);}
  dispatchPendingCommand();
  const uint32_t now=millis();
  if(!reliability.running){
    if(reliability.due(now)){Reliability::bump(reliability.retryAttempts);startADC();}
    publish(0,0,0,false,false);delay(50);return;
  }
  const bool archiveDue=archiveDirty&&uint32_t(now-lastCheckpoint)>=CHECKPOINT_MS;
  const bool longDue=longCheckpointDue(now);
  if((archiveDue||longDue)&&!evaluation.live.label&&!alarmActive&&!collecting&&!fitPending&&stableFrames>=12) {
    // Coalesce due writes; make the acquisition gap explicit.
    stopADC();publish(0,0,0,false,false);if(archiveDue)saveArchive();if(longDue)saveLongHistory();startADC();
  }
  if(!reliability.running)return;
  if(fitPending) {stopADC(); publish(0,0,0,false,false);fitModel();publish(0,0,0,false,false);startADC();return;}
  pollAudio();
}

} // namespace soundanomaly
