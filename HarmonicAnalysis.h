#pragma once
#include "src/firmware/Config.h"
#include <algorithm>
#include <cmath>
#include "SpectrumSummary.h"

namespace soundanomaly {
// Read-only spectral descriptors. No missing-fundamental inference or source identification.
struct HarmonicView {
  bool ready=false, deviationReady=false, stabilityReady=false;
  int count=0;
  float fundamentalHz=0, coverage=0, bandRatioDb=0, deviationPct=0, stabilityPct=0;
  float shares[6]={};
  bool changeReady=false;
  int dominantOrder=0;
  float overtonePct=0, centroidOrder=0, changePct=0;
  float detunePct[6]={}; // signed; valid only for matched bands

};
struct HarmonicAnalysis {
  static constexpr int PARTIALS=6, WINDOW=8;
  HarmonicView view;
  float track[WINDOW]={};
  int head=0, count=0;
  void reset(){view=HarmonicView{};head=count=0;}
  static bool peak(const float* p,int k){return k>1&&k<N/2-1&&p[k]>p[k-1]&&p[k]>=p[k+1];}
  static float offset(const float* p,int k){
    if(p[k-1]<=0||p[k+1]<=0)return 0;
    float a=std::log(p[k-1]),b=std::log(p[k]),c=std::log(p[k+1]);
    float den=a-2*b+c;
    return den < -1e-6f?std::fmax(-.5f,std::fmin(.5f,.5f*(a-c)/den)):0;
  }
  bool update(const float* p,bool usable){
    if(!usable){reset();return false;}
    return update(p,SpectrumSummary::scan(p));
  }
  bool update(const float* p,const SpectrumSummary& summary){
    if(!summary.valid){reset();return false;}
    const float total=summary.total;
    constexpr float bin=float(FS)/N;
    HarmonicView best; float bestF=0;
    // Search observed peaks only, nominal 125–2000 Hz. At most 61 candidates,
    // further gated by 6% fundamental power. Bands are disjoint (spacing >=4 bins).
    for(int k=4;k<=64;++k){
      if(!peak(p,k)||(p[k-1]+p[k]+p[k+1])/total<.06f)continue;
      float f=k+offset(p,k);if(f<4||f>64)continue;
      HarmonicView cand; cand.fundamentalHz=f*bin;
      for(int h=1;h<=PARTIALS;++h){
        int center=int(h*f+.5f);if(center<2||center>=N/2-1)break;
        float share=(p[center-1]+p[center]+p[center+1])/total;
        int pk=center-1;for(int j=center;j<=center+1;++j)if(p[j]>p[pk])pk=j;
        // Only count bands with a locally peaked component and >=1% power.
        if(share<.01f||!peak(p,pk))continue;
        cand.shares[h-1]=share;cand.coverage+=share;++cand.count;
      }
      if(cand.shares[0]<.06f||cand.coverage<.65f)continue;
      // Prefer lower observed candidate on near ties, not inferred subharmonics.
      if(best.ready&&cand.coverage<=best.coverage+.02f)continue;
      cand.ready=true;cand.coverage=std::fmin(1.f,cand.coverage);
      best=cand;bestF=f;
    }
    if(!best.ready){reset();return false;}
    // Interpolate accepted partials only for the winning candidate.
    best.bandRatioDb=10*std::log10(best.coverage/std::fmax(1e-6f,1-best.coverage));
    float matched=0,weightedOrder=0,err=0,weight=0,maxShare=0;
    for(int i=0;i<PARTIALS;++i){
      const float q=best.shares[i];if(q<=0)continue;
      const int h=i+1, center=int(h*bestF+.5f);int pk=center-1;
      for(int j=center;j<=center+1;++j)if(p[j]>p[pk])pk=j;
      matched+=q;weightedOrder+=h*q;
      if(q>maxShare){maxShare=q;best.dominantOrder=h;}
      if(i){best.detunePct[i]=100*(pk+offset(p,pk)-h*bestF)/(h*bestF);err+=q*std::fabs(best.detunePct[i]);weight+=q;}
    }
    best.overtonePct=100*(matched-best.shares[0])/matched;
    best.centroidOrder=weightedOrder/matched;
    if(weight>0){best.deviationReady=true;best.deviationPct=err/weight;}
    // Compare normalized shapes only across continuous candidates.
    if(view.ready&&std::fabs(best.fundamentalHz-view.fundamentalHz)<=2*bin){
      float prev=0,distance=0;for(float q:view.shares)prev+=q;
      for(int i=0;i<PARTIALS;++i)distance+=std::fabs(best.shares[i]/matched-view.shares[i]/prev);
      best.changeReady=true;best.changePct=std::fmin(100.f,50*distance);
    }
    // Don't combine abrupt changes in the candidate into a stability estimate.
    if(count&&std::fabs(best.fundamentalHz-track[(head+WINDOW-1)%WINDOW])>2*bin)head=count=0;
    track[head]=best.fundamentalHz;head=(head+1)%WINDOW;if(count<WINDOW)++count;
    if(count==WINDOW){float mean=0,var=0;for(float x:track)mean+=x/WINDOW;for(float x:track){float d=x-mean;var+=d*d/WINDOW;}best.stabilityReady=true;best.stabilityPct=100*std::sqrt(var)/mean;}
    view=best;return true;
  }
};

} // namespace soundanomaly
