#include "State.h"
#include "FeatureExtraction.h"

namespace soundanomaly {

float audio[N], re[FFT_HALF], im[FFT_HALF], hann[N], twRe[N/2], twIm[N/2];
uint8_t fftReverse[FFT_HALF];
float melWeights[MEL_CAP], dct[MFCC][MEL];
int melStart[MEL], melCount[MEL], melOffset[MEL];
uint8_t bandForBin[N/2];
float adcDC=0, adcRms=0, adcClipPct=0;
SpectralAnalysis spectral;
AcousticEffects effects;
HarmonicAnalysis harmonic;
PatternClassification pattern;

// Input is packed as even + i*odd, in bit-reversed order.
// A 256-point complex transform suffices for a 512-point real signal.
void fft() {
  for(int len=2;len<=FFT_HALF;len<<=1) {
    const int step=N/len, half=len/2;
    for(int i=0;i<FFT_HALF;i+=len) {
      // Unity twiddle: exact add/subtract, no complex multiplication.
      float ar=re[i],ai=im[i],br=re[i+half],bi=im[i+half];
      re[i]=ar+br;im[i]=ai+bi;re[i+half]=ar-br;im[i+half]=ai-bi;
      for(int j=1;j<half;++j) {
        const int a=i+j,b=a+half,k=j*step;
        const float tr=twRe[k]*re[b]-twIm[k]*im[b];
        const float ti=twRe[k]*im[b]+twIm[k]*re[b];
        re[b]=re[a]-tr;im[b]=im[a]-ti;re[a]+=tr;im[a]+=ti;
      }
    }
  }
}
// Recover only the positive-frequency bins used by V13, without changing
// the packed spectrum while its conjugate partners are still needed.
float realBinPower(int k) {
  const int q=FFT_HALF-k;
  const float a=re[k],b=im[k],c=re[q],d=im[q];
  const float u=a-c,v=b+d;
  const float xr=0.5f*(a+c+twRe[k]*v+twIm[k]*u);
  const float xi=0.5f*(b-d+twIm[k]*v-twRe[k]*u);
  return xr*xr+xi*xi;
}


bool features(float x[],float &rms,bool telemetry) {
  float dc=0, energy=0, peak=0;
  int clips=0;
  for(int i=0;i<N;++i) { dc+=audio[i]; clips+=(audio[i]<=5 || audio[i]>=4090); }
  dc/=N;
  for(int i=0;i<N;++i) {
    float a=audio[i]-dc; energy+=a*a; peak=fmaxf(peak,fabsf(a));
    const int k=fftReverse[i/2];
    if(i&1) im[k]=a*hann[i];else re[k]=a*hann[i];
  }
  rms=sqrtf(energy/N);
  adcDC=dc; adcRms=rms; adcClipPct=100.0f*clips/N;
  x[0]=20*log10f(fmaxf(rms,1));
  x[1]=peak/fmaxf(rms,1);
  fft();
  // Recover conjugate partners together before overwriting re with power.
  // The next packed FFT input overwrites every re/im slot.
  for(int k=1;k<FFT_HALF/2;++k){const int q=FFT_HALF-k;
    const float a=realBinPower(k), b=realBinPower(q);re[k]=a;re[q]=b;
  }
  re[FFT_HALF/2]=realBinPower(FFT_HALF/2);re[0]=0;
  const float* power=re;
  float total=0,bandPower[BANDS]={},heatPower[HEAT_BANDS]={};
  bool usable=telemetry&&!clips&&rms>=QUIET&&std::isfinite(rms);
  SpectrumSummary summary;
  // Keep the original accumulation order for learned features and plots.
  for(int k=1;k<FFT_HALF;++k){const float p=power[k];total+=p;bandPower[bandForBin[k]]+=p;heatPower[k/8]+=p;
    if(usable){if(!std::isfinite(p)||p<0)usable=false;else if(p>power[summary.peak])summary.peak=k;}
  }
  summary.total=total;summary.valid=usable&&std::isfinite(total)&&total>0;
  spectral.update(power,summary);
  effects.update(power,rms,x[1],summary);
  harmonic.update(power,summary);
  pattern.update(spectral.view,effects.view,harmonic.view);
  const float denom=fmaxf(total,1);
  for(int b=0;b<BANDS;++b) spectrum[b]=10*log10f(fmaxf(bandPower[b]/denom,1e-8f));
  for(int b=0;b<HEAT_BANDS;++b) heat[b]=10*log10f(fmaxf(heatPower[b]/denom,1e-8f));
  float logMel[MEL];
  for(int m=0;m<MEL;++m) {
    float e=0;
    for(int k=0;k<melCount[m];++k) e+=melWeights[melOffset[m]+k]*power[melStart[m]+k];
    logMel[m]=logf(e/fmaxf(total,1)+0.000001f);
  }
  for(int c=0;c<MFCC;++c) {
    x[2+c]=0;
    for(int m=0;m<MEL;++m) x[2+c]+=dct[c][m]*logMel[m];
  }
  return clips>0;
}

} // namespace soundanomaly
