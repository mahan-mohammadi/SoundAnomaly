#include "State.h"
#include "TemporalModel.h"
#include "NumericAndDspInit.h"

namespace soundanomaly {

// Compare feature differences, not absolute features. Spectral shape is
// unreliable when either endpoint is very quiet; use level only then.
float temporalResidual(const Temporal &t,const float a[],const float b[],bool quiet) {
  float level=fabsf((a[0]-b[0]-t.center[0])/t.scale[0]);
  if(quiet) return level;
  float sum=0;
  for(int j=1;j<FEATURE_DIM;++j) {float z=(a[j]-b[j]-t.center[j])/t.scale[j];sum+=z*z;}
  return fmaxf(level,sqrtf(sum/(FEATURE_DIM-1)));
}
bool trainingPair(int i,int lag) {
  return i>=lag && uint32_t(trainingTick[i]-trainingTick[i-lag])==uint32_t(2*lag);
}
void fitTemporal(Model &m) {
  for(int l=0;l<LAGS;++l) {
    Temporal &t=m.time[l]; int lag=LAG_HOPS[l]/2;
    t.valid=0;t.errorCenter=0;t.errorScale=TEMP_FLOOR;
    for(int j=0;j<FEATURE_DIM;++j) {
      int n=0;
      for(int i=lag;i<FIT;++i) if(trainingPair(i,lag) && (j==0||(!quietFrame[i]&&!quietFrame[i-lag])))
        scratch[n++]=training[i][j]-training[i-lag][j];
      t.center[j]=n?median(scratch,n):0;
      for(int k=0;k<n;++k) scratch[k]=fabsf(scratch[k]-t.center[j]);
      t.scale[j]=fmaxf(featureFloor(j),n?1.4826f*median(scratch,n):0);
      delay(1);
    }
    int n=0;
    // Both endpoints are held out from fitting, and must be contiguous.
    for(int i=FIT+lag;i<CAL;++i) if(trainingPair(i,lag))
      scratch[n++]=temporalResidual(t,training[i],training[i-lag],quietFrame[i]||quietFrame[i-lag]);
    if(n>=32) {
      t.errorCenter=median(scratch,n);
      for(int k=0;k<n;++k) scratch[k]=fabsf(scratch[k]-t.errorCenter);
      t.errorScale=fmaxf(TEMP_FLOOR,1.4826f*median(scratch,n));t.valid=1;
    }
  }
}
float temporalScoreFor(const Model &m,const float x[],bool quiet,int profile,bool &ready) {
  float score=0;ready=false;
  for(int l=0;l<LAGS;++l) {
    int lag=LAG_HOPS[l];const Temporal &t=m.time[l];
    if(!t.valid || ringCount<lag || stableFrames<=lag) continue;
    int k=(ringHead+RING-lag)%RING;
    if(previousProfile[k]!=profile || !previousStaticNormal[k]) continue;
    float e=temporalResidual(t,x,previous[k],quiet||previousQuiet[k]);
    score=fmaxf(score,(e-t.errorCenter)/t.errorScale);ready=true;
  }
  return score;
}
// Predictor uses normalized features and a per-feature residual scale.

} // namespace soundanomaly
