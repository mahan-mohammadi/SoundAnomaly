#include "State.h"
#include "NumericAndDspInit.h"

namespace soundanomaly {

float clampf(float x,float lo,float hi) { return fminf(hi,fmaxf(lo,x)); }
uint32_t random32() { rng^=rng<<13; rng^=rng>>17; rng^=rng<<5; return rng; }
float randWeight() { return (float(random32() & 65535)/32767.5f-1)*0.25f; }
float median(float a[],int n) {
  std::sort(a,a+n); return 0.5f*(a[(n-1)/2]+a[n/2]);
}
float featureFloor(int j) { return j==0 ? 2.0f : (j==1 ? 0.5f : 0.65f); }
float hzToMel(float hz) { return 2595*log10f(1+hz/700); }
float melToHz(float m) { return 700*(powf(10,m/2595)-1); }

void initDSP() {
  for(int i=0;i<N;++i) hann[i]=0.5f-0.5f*cosf(2*PI_F*i/(N-1));
  for(int k=0;k<N/2;++k) { twRe[k]=cosf(-2*PI_F*k/N); twIm[k]=sinf(-2*PI_F*k/N); }
  for(int i=0;i<FFT_HALF;++i) {unsigned v=i,r=0;for(int b=0;b<8;++b){r=(r<<1)|(v&1);v>>=1;}fftReverse[i]=r;}
  float edges[MEL+2], lo=hzToMel(60), hi=hzToMel(7600);
  for(int m=0;m<MEL+2;++m) edges[m]=melToHz(lo+(hi-lo)*m/(MEL+1));
  int used=0;
  for(int m=0;m<MEL;++m) {
    float sum=0; melStart[m]=0; melCount[m]=0; melOffset[m]=used;
    for(int k=1;k<N/2;++k) {
      float hz=float(k)*FS/N;
      float w=fmaxf(0,fminf((hz-edges[m])/(edges[m+1]-edges[m]),
                            (edges[m+2]-hz)/(edges[m+2]-edges[m+1])));
      if(w>0) {
        if(!melCount[m]) melStart[m]=k;
        // Defensive bound check: this should never fail for triangular filters.
        if(used>=MEL_CAP || k!=melStart[m]+melCount[m]) {
          Serial.println("# Invalid Mel table"); while(true) delay(1000);
        }
        melWeights[used++]=w; ++melCount[m]; sum+=w;
      }
    }
    for(int k=melOffset[m];k<used;++k) melWeights[k]/=fmaxf(sum,0.001f);
  }
  const float edgesHz[BANDS+1]={0,125,250,500,1000,2000,3000,5000,8001};
  int band=0;
  for(int k=0;k<N/2;++k) {
    while(band<BANDS-1 && k*float(FS)/N>=edgesHz[band+1]) ++band;
    bandForBin[k]=band;
  }
  // C1..C13, excluding C0 because overall level is a separate feature.
  for(int c=0;c<MFCC;++c) for(int m=0;m<MEL;++m)
    dct[c][m]=sqrtf(2.0f/MEL)*cosf(PI_F*(c+1)*(m+0.5f)/MEL);
}

} // namespace soundanomaly
