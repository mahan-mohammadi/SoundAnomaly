#include "State.h"
#include "ModelStorage.h"
#include "Condition.h"
#include "TrainingWorkspace.h"
#include "EventArchive.h"
#include "../../ProfileBackup.h"

namespace soundanomaly {

int TRAIN=MIN_TRAIN, FIT=800, CAL=1000, trainingCapacity=0;
int fittingPercent=0, fittingPhase=0;
uint32_t rejectedTraining=0, quietTraining=0, trainingGaps=0, invalidFrames=0;
uint32_t splitQuiet[3]={};
FeatureRow *training=nullptr;
float *scratch=nullptr;
int *fitOrder=nullptr;
bool trainingExternal=false;
bool *quietFrame=nullptr;

// Single allocation, aligned 4-byte regions followed by the bool flags.
// Keep the workspace outside internal SRAM whenever PSRAM is available.
void *trainingBlock=nullptr;
size_t workspaceBytes(int n) {return n>0&&n<=MAX_TRAIN?size_t(n)*(sizeof(FeatureRow)+sizeof(float)+sizeof(int)+sizeof(uint32_t)+sizeof(bool)):0;}
bool allocateWorkspace(int n, bool external) {
  // Boot-time ownership: reject invalid sizes and a second allocation.
  if(trainingBlock||n<MIN_TRAIN||n>MAX_TRAIN)return false;
  void *block=heap_caps_malloc(workspaceBytes(n), (external?MALLOC_CAP_SPIRAM:MALLOC_CAP_INTERNAL)|MALLOC_CAP_8BIT);
  if(!block)return false;
  trainingBlock=block; trainingCapacity=n; trainingExternal=external;
  training=static_cast<FeatureRow*>(block);
  scratch=reinterpret_cast<float*>(training+n);
  fitOrder=reinterpret_cast<int*>(scratch+n);
  trainingTick=reinterpret_cast<uint32_t*>(fitOrder+n);
  quietFrame=reinterpret_cast<bool*>(trainingTick+n);
  return true;
}
bool setTrainingGoal(int goal) {
  if(goal<MIN_TRAIN||goal>trainingCapacity)return false;
  TRAIN=goal; FIT=goal*2/3; CAL=goal-(goal-FIT)/2;
  return true;
}
int commandGoal(int c) {
  switch(c) {case '1':return MIN_TRAIN;case '2':return 3750;case '5':return 9375;case '0':return MAX_TRAIN;default:return 0;}
}
bool finiteFeatures(const float x[],float rms) {
  if(!std::isfinite(rms))return false;
  for(int j=0;j<FEATURE_DIM;++j)if(!std::isfinite(x[j]))return false;
  return true;
}
void beginCollection() {
  endEvidence(); collecting=true; fitPending=false; learned=collectSkip=0;
  rejectedTraining=quietTraining=trainingGaps=0; memset(splitQuiet,0,sizeof(splitQuiet));
  fittingPercent=fittingPhase=0;
  Serial.printf("# Learning profile %u: %d accepted windows (~%.1f s)\n",(unsigned)store.count+1,TRAIN,TRAIN*0.032f);
}
void resetStore() {
  clearProfileMetadata();
  resetCondition();  memset(&scaleStore,0,sizeof(scaleStore));resetScales();
  memset(&store,0,sizeof(store)); store.magic=MAGIC; store.threshold=4.5f;
  memset(drift,0,sizeof(drift)); memset(adaptHealth,0,sizeof(adaptHealth)); paused=false; beginCollection();
}

} // namespace soundanomaly
