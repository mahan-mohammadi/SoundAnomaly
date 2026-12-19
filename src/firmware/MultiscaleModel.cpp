#include "State.h"
#include "TemporalModel.h"
#include "MultiscaleModel.h"
#include "ModelStorage.h"
#include "AdaptiveModel.h"
#include "NumericAndDspInit.h"

namespace soundanomaly {

ScaleState scaleState[SCALE_COUNT]={};
int scaleSkip=0; bool scaleSaveError=false;

// Fit robust block statistics on FIT only; use the final chronological split for limits.
// A block never crosses a rejected frame, acquisition gap, or split boundary.
float scaleDistance(const ScaleModel &m,const float mean[]){
  float v=fabsf((mean[0]-m.center[0])/m.spread[0]),sum=0;
  for(int j=1;j<FEATURE_DIM;++j){float d=(mean[j]-m.center[j])/m.spread[j];sum+=d*d;}
  return fmaxf(v,sqrtf(sum/(FEATURE_DIM-1)));
}
int scaleFeatureBlocks(const Model &m,int rows,int j,float center,bool absolute){
  int count=0,n=0;float sum=0;
  for(int i=0;i<FIT;++i){
    if(i&& !trainingPair(i,1)){count=0;sum=0;}
    float z=(quietFrame[i]&&j!=0)?0:clampf((training[i][j]-m.center[j])/m.scale[j],-30,30);
    sum+=z;
    if(++count==rows){float mean=sum/rows;scratch[n++]=absolute?fabsf(mean-center):mean;count=0;sum=0;}
  }
  return n;
}
void fitScales(const Model &m,int profile){
  ScaleProfile &sp=scaleStore.profiles[profile];memset(&sp,0,sizeof(sp));
  sp.modelHash=hashBytes(&m,sizeof(Model));
  for(int k=0;k<SCALE_COUNT;++k){
    ScaleModel &sm=sp.scales[k];int rows=SCALE_ROWS[k];
    for(int j=0;j<FEATURE_DIM;++j){
      int n=scaleFeatureBlocks(m,rows,j,0,false);sm.fitBlocks=n;
      if(n<SCALE_MIN_BLOCKS)break;
      sm.center[j]=median(scratch,n);
      n=scaleFeatureBlocks(m,rows,j,sm.center[j],true);
      sm.spread[j]=fmaxf(0.25f,1.4826f*median(scratch,n));delay(1);
    }
    if(sm.fitBlocks<SCALE_MIN_BLOCKS)continue;
    float sum[FEATURE_DIM]={};int count=0,n=0;
    for(int i=CAL;i<TRAIN;++i){
      if(i%128==0)delay(1);
      if(i>CAL&&!trainingPair(i,1)){count=0;memset(sum,0,sizeof(sum));}
      float z[FEATURE_DIM];normalize(m,training[i],z,quietFrame[i]);for(int j=0;j<FEATURE_DIM;++j)sum[j]+=z[j];
      if(++count==rows){for(float &v:sum)v/=rows;scratch[n++]=scaleDistance(sm,sum);count=0;memset(sum,0,sizeof(sum));}
    }
    sm.calBlocks=n;if(n<SCALE_MIN_BLOCKS)continue;
    // Empirical maximum for small sets; conservative advisory floor, not a probability.
    std::sort(scratch,scratch+n);sm.limit=fmaxf(4.5f,scratch[(99*n+99)/100-1]+0.75f);sm.enabled=1;
  }
}
void updateScales(const Model &m,int profile,const float x[],bool quiet){
  // Match training cadence (one nonoverlapping 32 ms audio frame per feature vector).
  if((scaleSkip^=1)!=0)return;
  float z[FEATURE_DIM];normalize(m,x,z,quiet);
  for(int k=0;k<SCALE_COUNT;++k){
    const ScaleModel &sm=scaleStore.profiles[profile].scales[k];if(!sm.enabled)continue;
    ScaleState &st=scaleState[k];for(int j=0;j<FEATURE_DIM;++j)st.sum[j]+=z[j];
    if(++st.count==SCALE_ROWS[k]){for(float &v:st.sum)v/=SCALE_ROWS[k];st.score=scaleDistance(sm,st.sum)/sm.limit;st.ready=true;st.count=0;memset(st.sum,0,sizeof(st.sum));}
  }
}
bool scalesNormal(){for(const ScaleState &st:scaleState)if(st.ready&&st.score>=1)return false;return true;}

} // namespace soundanomaly
