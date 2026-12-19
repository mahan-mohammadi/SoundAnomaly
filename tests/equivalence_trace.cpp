// Build this identical deterministic scenario against V27, V28 and V29.
#ifdef LEGACY_AMALGAMATION
#include "Firmware.cpp"
#else
#include "src/firmware/Internal.h"
#endif
#include <cassert>
#include <cstdio>
#include <iostream>
#include <iomanip>
#include <fstream>

#ifdef SA_NAMESPACED
using namespace soundanomaly;
#else
#define alarmActive alarm
#define FEATURE_DIM F
#endif

static void synth(int frame, int kind) {
  for(int i=0;i<N;++i) {
    float t=float(frame*HOP+i)/FS;
    float f=500.f+float(frame%7)*.5f;
    float v=70*sinf(2*PI_F*f*t)+30*sinf(4*PI_F*f*t);
    if(kind==1)v+=190*sinf(2*PI_F*2330*t);
    if(kind==2)v=0;
    if(kind==3)v=i==0?2047:0;
    audio[i]=2048+v;
  }
}
static void saveBytes(const char *name,const void *data,size_t size){
  std::ofstream out(name,std::ios::binary);out.write(static_cast<const char*>(data),size);assert(out.good());
}
int main(){
  firmwareSetup(); assert(setTrainingGoal(MIN_TRAIN));
  std::cout << "ABI "<<sizeof(Model)<<' '<<sizeof(Store)<<' '<<sizeof(ScaleStore)<<' '<<sizeof(LongStore)<<' '<<sizeof(ProfileBackup)<<' '<<sizeof(ProfileNames)<<' '<<sizeof(LabeledArchive)<<' '<<sizeof(Snapshot)<<'\n';
  std::cout << "Offsets "<<offsetof(Model,time)<<' '<<offsetof(Model,pred)<<' '<<offsetof(Model,rnn)<<' '<<offsetof(Model,calibration)<<' '<<offsetof(Store,checksum)<<' '<<offsetof(LongStore,checksum)<<' '<<offsetof(ProfileBackup,checksum)<<'\n';
  std::cout << std::hexfloat;
  for(int i=0;i<TRAIN;++i){synth(2*i,0);float rms;assert(!features(training[i],rms,false));quietFrame[i]=false;trainingTick[i]=2*i;}
  learned=TRAIN;fitModel();assert(store.count==1&&!modelSaveError);assert(loadStore());
  saveBytes("fitted.bin",&store,sizeof(store));saveBytes("scales.bin",&scaleStore,sizeof(scaleStore));
  refreshProfileCache();saveBytes("profile.bin",&profileCache[0],sizeof(ProfileBackup));
  for(int i=0;i<512;++i){
    const int kind=i<160?0:i<300?1:i<340?2:i<350?3:0;
    mockMillis+=16;synth(i,kind);processFrame();
    std::cout<<i<<' '<<snapshot.score<<' '<<snapshot.staticScore<<' '<<snapshot.temporalScore<<' '<<snapshot.predictionScore<<' '<<snapshot.recurrentScore<<' '<<snapshot.driftScore<<' '<<snapshot.smooth<<' '<<snapshot.baselineScore<<' '<<snapshot.workingScore<<' '<<snapshot.alarmActive<<' '<<snapshot.valid<<' '<<snapshot.profile<<' '<<unsigned(snapshot.pattern.kind)<<' '<<snapshot.harmonic.fundamentalHz<<' '<<snapshot.harmonic.changePct<<'\n';
  }
  publish(0,0,0,false,false);serveStatus();assert(server.status==200);std::ofstream("status.json")<<server.response;
  serveProfiles();assert(server.status==200);std::ofstream("profiles.json")<<server.response;
  serveCSV();assert(server.status==200);std::ofstream("events.csv")<<server.response;
  assert(saveArchive());saveBytes("archive.bin",&archive,sizeof(archive));
  stopADC();free(trainingBlock);
}
