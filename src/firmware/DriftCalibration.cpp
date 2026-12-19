#include "State.h"
#include "TemporalModel.h"
#include "RecurrentModel.h"
#include "AdaptiveModel.h"
#include "DriftCalibration.h"
#include "PredictorModel.h"
#include "NumericAndDspInit.h"
#include "ModelFitting.h"

namespace soundanomaly {

DriftState drift[MAX_PROFILES]={};

void fitDrift(Model &m) {
  memset(m.driftBase,0,sizeof(m.driftBase));
  for(int i=0;i<FIT;++i) {
    float z[FEATURE_DIM];normalize(m,training[i],z,quietFrame[i]);
    for(int j=0;j<FEATURE_DIM;++j)m.driftBase[j]+=clampf(z[j],-8,8)/FIT;
  }
}
float updateDrift(const Model &m,int profile,const float x[],bool quiet,bool &ready) {
  DriftState &d=drift[profile];float z[FEATURE_DIM];normalize(m,x,z,quiet);
  if(d.count==0)memcpy(d.mean,m.driftBase,sizeof(d.mean));
  if(d.count<DRIFT_FRAMES)++d.count;
  float sum=0;
  for(int j=0;j<FEATURE_DIM;++j) {
    d.mean[j]+=(clampf(z[j],-8,8)-d.mean[j])/DRIFT_FRAMES;
    if(j){float v=d.mean[j]-m.driftBase[j];sum+=v*v;}
  }
  ready=d.count>=DRIFT_FRAMES;
  return fmaxf(fabsf(d.mean[0]-m.driftBase[0]),sqrtf(sum/(FEATURE_DIM-1)));
}
// Held-out empirical calibration of the maximum of the four detectors.
// This is not a guaranteed false-alarm probability: adjacent samples are correlated.
void calibrateModel(Model &m) {
  int n=0;
  for(int i=CAL;i<TRAIN;++i) {
    if(i%128==0)delay(1);
    float ae,score=profileScore(m,training[i],quietFrame[i],ae);
    for(int l=0;l<LAGS;++l) {
      int lag=LAG_HOPS[l]/2;const Temporal &t=m.time[l];
      if(t.valid&&i>=CAL+lag&&trainingPair(i,lag))
        score=fmaxf(score,(temporalResidual(t,training[i],training[i-lag],quietFrame[i]||quietFrame[i-lag])-t.errorCenter)/t.errorScale);
    }
    if(m.pred.valid&&i>=CAL+2&&predictionTriple(i))
      score=fmaxf(score,(predictionResidual(m,training[i],training[i-1],training[i-2],quietTriple(i))-m.pred.errorCenter)/m.pred.errorScale);
    float seq[STEPS][FEATURE_DIM],target[FEATURE_DIM];
    if(m.rnn.valid&&recurrentTrainingSequence(m,i,CAL,seq,target))
      score=fmaxf(score,(recurrentResidual(m,seq,target)-m.rnn.errorCenter)/m.rnn.errorScale);
    scratch[n++]=score;
  }
  std::sort(scratch,scratch+n);
  float q=scratch[(n-1)*99/100];
  m.calibration=clampf((q+0.75f)/4.5f,1,30);
}

} // namespace soundanomaly
