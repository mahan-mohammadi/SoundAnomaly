#include "State.h"
#include "TemporalModel.h"
#include "MultiscaleModel.h"
#include "ModelStorage.h"
#include "RecurrentModel.h"
#include "AdaptiveModel.h"
#include "DriftCalibration.h"
#include "PredictorModel.h"
#include "NumericAndDspInit.h"
#include "Snapshot.h"
#include "ModelFitting.h"
#include "../../ProfileBackup.h"

namespace soundanomaly {

void fitModel() {
  Model &model=store.profiles[store.count];
  memset(&model,0,sizeof(model));
  // Chronological split; all available rows participate in robust statistics/calibration.
  fittingPhase=1; fittingPercent=0;
  if(fitPending)publish(0,0,0,false,false);
  for(int j=0;j<FEATURE_DIM;++j) {
    delay(1);
    int n=0;
    for(int i=0;i<FIT;++i) if(j==0 || !quietFrame[i]) scratch[n++]=training[i][j];
    if(!n) { model.center[j]=0; model.scale[j]=featureFloor(j); continue; }
    model.center[j]=median(scratch,n); n=0;
    for(int i=0;i<FIT;++i) if(j==0 || !quietFrame[i]) scratch[n++]=fabsf(training[i][j]-model.center[j]);
    model.scale[j]=fmaxf(featureFloor(j),1.4826f*median(scratch,n));
  }
  for(int k=0;k<H;++k) for(int j=0;j<FEATURE_DIM;++j) { model.w1[k][j]=randWeight(); model.w2[j][k]=randWeight(); }
  fittingPhase=2;
  int *order=fitOrder; for(int i=0;i<FIT;++i) order[i]=i;
  for(int epoch=0;epoch<EPOCHS;++epoch) {
    for(int i=FIT-1;i>0;--i) std::swap(order[i],order[random32()%(i+1)]);
    for(int i=0;i<std::min(FIT,FIT_BUDGET);++i) {
      if(i%256==0)delay(1);
      int t=order[i]; float z[FEATURE_DIM]; normalize(model,training[t],z,quietFrame[t]);
      trainStep(model,z,FIT_LR);
    }
    fittingPercent=5+45*(epoch+1)/EPOCHS;
    if(fitPending)publish(0,0,0,false,false);
    delay(1); // yield to system tasks while the ADC is stopped
  }
  int n=0;
  for(int i=FIT;i<CAL;++i) if(!quietFrame[i]) {
    float z[FEATURE_DIM]; normalize(model,training[i],z,false); scratch[n++]=errorFor(model,z);
  }
  if(n>=10) {
    model.errorCenter=median(scratch,n);
    for(int i=0;i<n;++i) scratch[i]=fabsf(scratch[i]-model.errorCenter);
    model.errorScale=fmaxf(0.15f,1.4826f*median(scratch,n));
  } else { model.errorCenter=0.5f; model.errorScale=0.25f; }
  for(int a=0;a<ANCHORS;++a) {
    int i=a*FIT/ANCHORS;
    normalize(model,training[i],model.anchor[a],quietFrame[i]);
  }
  fittingPhase=3; fittingPercent=50;if(fitPending)publish(0,0,0,false,false);
  fitTemporal(model); fitPredictor(model);
  fittingPhase=4; fittingPercent=60;if(fitPending)publish(0,0,0,false,false);
  fitRecurrent(model);
  fittingPhase=5; fittingPercent=90;if(fitPending)publish(0,0,0,false,false);
  fitDrift(model); calibrateModel(model);
  fittingPhase=7;fittingPercent=94;if(fitPending)publish(0,0,0,false,false);
  fitScales(model,store.count);
  fittingPhase=6; fittingPercent=98;if(fitPending)publish(0,0,0,false,false);
  memset(&drift[store.count],0,sizeof(DriftState));
  Serial.printf("# Recurrent predictor ready %u\n",(unsigned)model.rnn.valid);
  Serial.printf("# Profile calibration factor %.2f; predictor ready %u\n",model.calibration,(unsigned)model.pred.valid);
  initAdaptiveProfile(store.count);
  profileNames[store.count]=ProfileName{};
  ++store.count;
  bool saved=saveStore();
  refreshProfileCache();
  collecting=false; fitPending=false; learned=TRAIN; fittingPercent=100; fittingPhase=0;
  Serial.printf("# Profile %u trained; validation signal frames: %d; saved: %d\n",(unsigned)store.count,n,int(saved));
}
float profileScore(const Model &m,const float x[],bool quiet,float &ae) {
  float z[FEATURE_DIM]; normalize(m,x,z,quiet); ae=quiet ? 0 : errorFor(m,z);
  return fmaxf(fabsf(z[0]),quiet ? 0 : fmaxf(0,(ae-m.errorCenter)/m.errorScale));
}

} // namespace soundanomaly
