#include "State.h"
#include "TemporalModel.h"
#include "PredictorModel.h"
#include "NumericAndDspInit.h"

namespace soundanomaly {

float predictionResidual(const Model &m,const float x[],const float a[],const float b[],bool quiet) {
  const Predictor &p=m.pred; float level=0,sum=0;
  for(int j=0;j<(quiet?1:FEATURE_DIM);++j) {
    float u=clampf((a[j]-m.center[j])/m.scale[j],-8,8);
    float v=clampf((b[j]-m.center[j])/m.scale[j],-8,8);
    float y=(x[j]-m.center[j])/m.scale[j];
    float e=(y-p.bias[j]-p.a[j]*u-p.b[j]*v)/p.residualScale[j];
    if(j==0) level=fabsf(e); else sum+=e*e;
  }
  return quiet?level:fmaxf(level,sqrtf(sum/(FEATURE_DIM-1)));
}
bool predictionTriple(int i) {return trainingPair(i,1)&&trainingPair(i-1,1);}
bool quietTriple(int i) {return quietFrame[i]||quietFrame[i-1]||quietFrame[i-2];}
void fitPredictor(Model &m) {
  Predictor &p=m.pred; p.valid=0; p.errorCenter=0; p.errorScale=0.6f;
  // Fit independent AR(2) regressions; ridge regularization prevents singular fits.
  for(int j=0;j<FEATURE_DIM;++j) {
    delay(1);
    double su=0,sv=0,sy=0,suu=0,svv=0,suv=0,suy=0,svy=0; int n=0;
    for(int i=2;i<FIT;++i) if(predictionTriple(i)&&(j==0||!quietTriple(i))) {
      double u=clampf((training[i-1][j]-m.center[j])/m.scale[j],-8,8);
      double v=clampf((training[i-2][j]-m.center[j])/m.scale[j],-8,8);
      double y=clampf((training[i][j]-m.center[j])/m.scale[j],-8,8);
      ++n; su+=u;sv+=v;sy+=y;suu+=u*u;svv+=v*v;suv+=u*v;suy+=u*y;svy+=v*y;
    }
    p.bias[j]=p.a[j]=p.b[j]=0;p.residualScale[j]=0.5f;
    if(n<32) continue;
    double aa=suu-su*su/n+0.02*n, bb=svv-sv*sv/n+0.02*n, ab=suv-su*sv/n;
    double ay=suy-su*sy/n, by=svy-sv*sy/n, det=aa*bb-ab*ab;
    if(det>1e-9) {p.a[j]=(ay*bb-by*ab)/det;p.b[j]=(by*aa-ay*ab)/det;}
    p.bias[j]=(sy-p.a[j]*su-p.b[j]*sv)/n;
    n=0;
    for(int i=2;i<FIT;++i) if(predictionTriple(i)&&(j==0||!quietTriple(i))) {
      float u=clampf((training[i-1][j]-m.center[j])/m.scale[j],-8,8);
      float v=clampf((training[i-2][j]-m.center[j])/m.scale[j],-8,8);
      float y=(training[i][j]-m.center[j])/m.scale[j];
      scratch[n++]=fabsf(y-p.bias[j]-p.a[j]*u-p.b[j]*v);
    }
    p.residualScale[j]=fmaxf(0.5f,1.4826f*median(scratch,n));
  }
  int n=0;
  for(int i=FIT+2;i<CAL;++i) if(predictionTriple(i))
    scratch[n++]=predictionResidual(m,training[i],training[i-1],training[i-2],quietTriple(i));
  if(n>=32) {
    p.errorCenter=median(scratch,n);
    for(int i=0;i<n;++i) scratch[i]=fabsf(scratch[i]-p.errorCenter);
    p.errorScale=fmaxf(0.6f,1.4826f*median(scratch,n));p.valid=1;
  }
}
float predictionScoreFor(const Model &m,const float x[],bool quiet,int profile,bool &ready) {
  ready=false;
  if(!m.pred.valid||ringCount<4||stableFrames<=4) return 0;
  int a=(ringHead+RING-2)%RING,b=(ringHead+RING-4)%RING;
  if(previousProfile[a]!=profile||previousProfile[b]!=profile||!previousStaticNormal[a]||!previousStaticNormal[b]) return 0;
  ready=true;
  return fmaxf(0,(predictionResidual(m,x,previous[a],previous[b],quiet||previousQuiet[a]||previousQuiet[b])-m.pred.errorCenter)/m.pred.errorScale);
}
// Elman RNN: predict the next normalized feature vector from eight prior vectors.
// A 32 ms stride matches calibration. Backpropagation is unrolled over all eight steps.

} // namespace soundanomaly
