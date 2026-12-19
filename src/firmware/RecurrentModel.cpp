#include "State.h"
#include "TemporalModel.h"
#include "RecurrentModel.h"
#include "AdaptiveModel.h"
#include "NumericAndDspInit.h"
#include "Snapshot.h"

namespace soundanomaly {

void recurrentForward(const Recurrent &r,const float seq[][FEATURE_DIM],float h[][RH],float y[]) {
  memset(h[0],0,RH*sizeof(float));
  for(int t=0;t<STEPS;++t) for(int k=0;k<RH;++k) {
    float a=r.bh[k];
    for(int j=0;j<FEATURE_DIM;++j) a+=r.wx[k][j]*clampf(seq[t][j],-8,8);
    for(int l=0;l<RH;++l) a+=r.wh[k][l]*h[t][l];
    h[t+1][k]=tanhf(a);
  }
  for(int j=0;j<FEATURE_DIM;++j) {
    y[j]=r.by[j];for(int k=0;k<RH;++k)y[j]+=r.wy[j][k]*h[STEPS][k];
  }
}
void recurrentTrainStep(Recurrent &r,const float seq[][FEATURE_DIM],const float target[],float lr) {
  float h[STEPS+1][RH],y[FEATURE_DIM],dy[FEATURE_DIM],dh[RH]={}; recurrentForward(r,seq,h,y);
  float gx[RH][FEATURE_DIM]={},gh[RH][RH]={},gb[RH]={};
  for(int j=0;j<FEATURE_DIM;++j) {
    dy[j]=2*clampf(y[j]-clampf(target[j],-8,8),-4,4)/FEATURE_DIM;
    for(int k=0;k<RH;++k)dh[k]+=r.wy[j][k]*dy[j];
  }
  for(int t=STEPS-1;t>=0;--t) {
    float next[RH]={};
    for(int k=0;k<RH;++k) {
      float d=clampf(dh[k]*(1-h[t+1][k]*h[t+1][k]),-2,2);
      gb[k]+=d;
      for(int j=0;j<FEATURE_DIM;++j) gx[k][j]+=d*clampf(seq[t][j],-8,8);
      for(int l=0;l<RH;++l) {gh[k][l]+=d*h[t][l];next[l]+=r.wh[k][l]*d;}
    }
    memcpy(dh,next,sizeof(dh));
  }
  for(int j=0;j<FEATURE_DIM;++j) {
    r.by[j]-=lr*dy[j];for(int k=0;k<RH;++k) r.wy[j][k]-=lr*dy[j]*h[STEPS][k];
  }
  for(int k=0;k<RH;++k) {
    r.bh[k]-=lr*clampf(gb[k],-2,2);
    for(int j=0;j<FEATURE_DIM;++j)r.wx[k][j]-=lr*clampf(gx[k][j],-2,2);
    for(int l=0;l<RH;++l)r.wh[k][l]=clampf(r.wh[k][l]-lr*clampf(gh[k][l],-2,2),-1.5f,1.5f);
  }
}
float recurrentResidual(const Model &m,const float seq[][FEATURE_DIM],const float target[]) {
  float h[STEPS+1][RH],y[FEATURE_DIM],sum=0;recurrentForward(m.rnn,seq,h,y);
  for(int j=1;j<FEATURE_DIM;++j) {float d=target[j]-y[j];sum+=d*d;}
  return fmaxf(fabsf(target[0]-y[0]),sqrtf(sum/(FEATURE_DIM-1)));
}
bool recurrentTrainingSequence(const Model &m,int i,int start,float seq[][FEATURE_DIM],float target[]) {
  if(i<start+STEPS || quietFrame[i]) return false;
  for(int t=0;t<STEPS;++t) {
    int k=i-STEPS+t;
    if(quietFrame[k]||!trainingPair(k+1,1))return false;
    normalize(m,training[k],seq[t],false);
  }
  normalize(m,training[i],target,false);return true;
}
void fitRecurrent(Model &m) {
  Recurrent &r=m.rnn;memset(&r,0,sizeof(r));r.errorScale=0.25f;
  float seq[STEPS][FEATURE_DIM],target[FEATURE_DIM];int count=0;
  for(int i=STEPS;i<FIT;++i){if(recurrentTrainingSequence(m,i,0,seq,target))++count;if(i%256==0)delay(1);}
  if(count<64)return;
  for(int k=0;k<RH;++k) {
    for(int j=0;j<FEATURE_DIM;++j){r.wx[k][j]=randWeight();r.wy[j][k]=randWeight();}
    for(int l=0;l<RH;++l)r.wh[k][l]=(k==l?0.35f:0)+0.25f*randWeight();
  }
  // Fit only on the training region. Validation sequences never cross the split.
  for(int e=0;e<RNN_EPOCHS;++e) {
    int offset=random32()%(FIT-STEPS);
    const int steps=std::min(FIT-STEPS,FIT_BUDGET);
    for(int k=0;k<steps;++k) {
      // Evenly distributed targets, randomized cyclic offset. Each context remains contiguous.
      int i=STEPS+(int((int64_t(k)*(FIT-STEPS))/steps)+offset)%(FIT-STEPS);
      if(recurrentTrainingSequence(m,i,0,seq,target))recurrentTrainStep(r,seq,target,RNN_LR);
      if(k%64==0)delay(1);
    }
    fittingPercent=60+30*(e+1)/RNN_EPOCHS;
    if(fitPending)publish(0,0,0,false,false);
  }
  int n=0;
  for(int i=FIT+STEPS;i<CAL;++i){if(recurrentTrainingSequence(m,i,FIT,seq,target))scratch[n++]=recurrentResidual(m,seq,target);if(i%128==0)delay(1);}
  if(n>=32) {
    r.errorCenter=median(scratch,n);
    for(int k=0;k<n;++k)scratch[k]=fabsf(scratch[k]-r.errorCenter);
    r.errorScale=fmaxf(0.25f,1.4826f*median(scratch,n));r.valid=1;
  }
}
float recurrentScoreFor(const Model &m,const float x[],bool quiet,int profile,bool &ready) {
  ready=false;
  if(!m.rnn.valid||quiet||ringCount<2*STEPS||stableFrames<=2*STEPS)return 0;
  float seq[STEPS][FEATURE_DIM],target[FEATURE_DIM];
  for(int t=0;t<STEPS;++t) {
    int k=(ringHead+RING-2*(STEPS-t))%RING;
    if(previousProfile[k]!=profile||previousQuiet[k]||!previousStaticNormal[k])return 0;
    normalize(m,previous[k],seq[t],false);
  }
  normalize(m,x,target,false);ready=true;
  return fmaxf(0,(recurrentResidual(m,seq,target)-m.rnn.errorCenter)/m.rnn.errorScale);
}
// Drift is a separate advisory, not a fault probability or alarm trigger.
// Compare a long-term mean to the fixed training mean, even if the AE adapts.

} // namespace soundanomaly
