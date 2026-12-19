#pragma once
#include "src/firmware/Config.h"
#include <cmath>
#include <algorithm>
#include "SpectrumSummary.h"

namespace soundanomaly {
// Read-only spectral telemetry. The fitted feature vector and alarm are unchanged.
struct SpectralView {
  bool ready=false, fluxReady=false;
  float centroidHz=0, bandwidthHz=0, rolloffHz=0, dominantHz=0;
  float entropy=0, flux=0, shares[4]={};
};
struct SpectralAnalysis {
  float previous[N/2]={};
  bool havePrevious=false;
  SpectralView view;
  void reset(){havePrevious=false;view=SpectralView{};}
  // Positive bins 1..255 only, as in the original MFCC pipeline.
  bool update(const float power[], bool usable) {
    if(!usable){reset();return false;}
    return update(power,SpectrumSummary::scan(power));
  }
  bool update(const float* power,const SpectrumSummary& summary){
    if(!summary.valid){reset();return false;}
    const float inv=1.f/summary.total;
    SpectralView v; float mean=0, second=0, cumulative=0, entropy=0, flux=0;
    int roll=0;
    for(int k=1;k<N/2;++k){
      const float p=std::isfinite(inv)?power[k]*inv:power[k]/summary.total;
      mean+=k*p;second+=k*k*p;cumulative+=p;
      if(!roll&&cumulative>=.85f)roll=k;
      if(p>0)entropy-=p*logf(p);
      if(havePrevious)flux+=fabsf(p-previous[k]);
      previous[k]=p;
      v.shares[k<16?0:k<64?1:k<128?2:3]+=p;
    }
    const float hz=float(FS)/N;
    v.centroidHz=mean*hz;v.bandwidthHz=sqrtf(fmaxf(0,second-mean*mean))*hz;
    v.rolloffHz=(roll?roll:N/2-1)*hz;v.dominantHz=summary.peak*hz;
    v.entropy=fminf(1,fmaxf(0,entropy/logf(float(N/2-1))));
    v.flux=fminf(1,.5f*flux);v.fluxReady=havePrevious;v.ready=true;
    havePrevious=true;view=v;return true;
  }
};

} // namespace soundanomaly
