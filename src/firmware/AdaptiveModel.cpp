#include "State.h"
#include "TemporalModel.h"
#include "AdaptiveModel.h"
#include "NumericAndDspInit.h"
#include "ModelFitting.h"

namespace soundanomaly {

Model liveModels[MAX_PROFILES];
AdaptHealth adaptHealth[MAX_PROFILES]={};
int adaptSafeFrames=0, adaptState=0;
float lastBaseline=0,lastWorking=0;

float temporalResidual(const Temporal &t,const float a[],const float b[],bool quiet);
float temporalScoreFor(const Model &m,const float x[],bool quiet,int profile,bool &ready);
void fitTemporal(Model &m);
void normalize(const Model &model,const float x[],float z[],bool quiet) {
  for(int j=0;j<FEATURE_DIM;++j)
    z[j]=(quiet && j!=0) ? 0 : clampf((x[j]-model.center[j])/model.scale[j],-30,30);
}
void forward(const Model &model,const float z[],float h[],float y[]) {
  for(int k=0;k<H;++k) {
    float a=model.b1[k];
    for(int j=0;j<FEATURE_DIM;++j) a+=model.w1[k][j]*clampf(z[j],-8,8);
    h[k]=tanhf(a);
  }
  for(int j=0;j<FEATURE_DIM;++j) {
    y[j]=model.b2[j];
    for(int k=0;k<H;++k) y[j]+=model.w2[j][k]*h[k];
  }
}
float errorFor(const Model &model,const float z[]) {
  float h[H],y[FEATURE_DIM],e=0; forward(model,z,h,y);
  for(int j=0;j<FEATURE_DIM;++j) { float d=y[j]-z[j]; e+=d*d; }
  return sqrtf(e/FEATURE_DIM);
}
void trainStep(Model &model,const float z[],float lr) {
  float h[H],y[FEATURE_DIM],d[FEATURE_DIM],dh[H]; forward(model,z,h,y);
  // Backpropagation of mean squared reconstruction loss; bounded gradients.
  for(int j=0;j<FEATURE_DIM;++j) d[j]=clampf(y[j]-clampf(z[j],-8,8),-4,4)*2/FEATURE_DIM;
  for(int k=0;k<H;++k) {
    float g=0;
    for(int j=0;j<FEATURE_DIM;++j) g+=model.w2[j][k]*d[j];
    dh[k]=clampf(g*(1-h[k]*h[k]),-2,2);
  }
  for(int j=0;j<FEATURE_DIM;++j) {
    model.b2[j]-=lr*d[j];
    for(int k=0;k<H;++k) model.w2[j][k]-=lr*d[j]*h[k];
  }
  for(int k=0;k<H;++k) {
    model.b1[k]-=lr*dh[k];
    for(int j=0;j<FEATURE_DIM;++j) model.w1[k][j]-=lr*dh[k]*clampf(z[j],-8,8);
  }
}

// Guard every candidate against the immutable baseline, not a moving reference.
float anchorMean(const Model &m,const Model &base) {
  float sum=0; for(int a=0;a<ANCHORS;++a)sum+=errorFor(m,base.anchor[a]); return sum/ANCHORS;
}
float weightMovement(const Model &m,const Model &base) {
  float sum=0; int n=0;
  for(int k=0;k<H;++k){float d=m.b1[k]-base.b1[k];sum+=d*d;++n;
    for(int j=0;j<FEATURE_DIM;++j){d=m.w1[k][j]-base.w1[k][j];sum+=d*d;++n;d=m.w2[j][k]-base.w2[j][k];sum+=d*d;++n;}}
  for(int j=0;j<FEATURE_DIM;++j){float d=m.b2[j]-base.b2[j];sum+=d*d;++n;}
  return sqrtf(sum/n);
}
void initAdaptiveProfile(int i) {
  liveModels[i]=store.profiles[i]; adaptHealth[i]={};
  adaptHealth[i].anchorMean=anchorMean(liveModels[i],store.profiles[i]);
}
bool candidateSafe(const Model &m,const Model &base) {
  float d=weightMovement(m,base); if(!std::isfinite(d)||d>MAX_WEIGHT_RMS)return false;
  for(int a=0;a<ANCHORS;++a){float ref=errorFor(base,base.anchor[a]), now=errorFor(m,base.anchor[a]);
    if(!std::isfinite(ref)||!std::isfinite(now)||now>1.15f*ref+0.12f)return false;}
  return true;
}
bool onlineUpdate(int i,const float z[]) {
  AdaptHealth &h=adaptHealth[i]; if(h.locked)return false;
  Model &m=liveModels[i];const Model &base=store.profiles[i];
  trainStep(m,z,ONLINE_LR);trainStep(m,base.anchor[random32()%ANCHORS],ONLINE_LR);
  if(!candidateSafe(m,base)){
    ++h.rejected;++h.rollbacks;h.locked=true;m=base;h.movement=0;h.anchorMean=anchorMean(m,base);return false;
  }
  ++h.updates;h.movement=weightMovement(m,base);h.anchorMean=anchorMean(m,base);return true;
}
void rollbackAdaptive() {
  for(unsigned i=0;i<store.count;++i){liveModels[i]=store.profiles[i];AdaptHealth &h=adaptHealth[i];
    ++h.rollbacks;h.locked=false;h.movement=0;h.anchorMean=anchorMean(liveModels[i],store.profiles[i]);}
  paused=true;adaptSafeFrames=accepted=0;adaptState=1;
}
float guardedScore(int i,const float x[],bool quiet,float &ae,float &baseline,float &working) {
  const Model &base=store.profiles[i];float ignored;
  baseline=profileScore(base,x,quiet,ignored)/base.calibration;
  working=profileScore(liveModels[i],x,quiet,ae)/base.calibration;
  return fmaxf(working,BASELINE_FLOOR*baseline);
}
// Gate state codes are stable API values shared with the dashboard.
int adaptationGate(bool userPaused,bool locked,bool driftAvailable,float driftScore,bool eligible,int &safeFrames) {
  int reason=0;
  if(userPaused)reason=1;
  else if(locked)reason=2;
  else if(!driftAvailable)reason=3;
  else if(!std::isfinite(driftScore)||driftScore>=ADAPT_DRIFT_LIMIT)reason=4;
  else if(!eligible)reason=5;
  if(reason){safeFrames=0;return reason;}
  if(safeFrames<ADAPT_SAFE_FRAMES)++safeFrames;
  return safeFrames>=ADAPT_SAFE_FRAMES?6:7;
}

} // namespace soundanomaly
