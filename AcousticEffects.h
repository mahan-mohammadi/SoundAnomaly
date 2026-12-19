#pragma once
#include "src/firmware/Config.h"
#include <algorithm>
#include <cmath>
#include "SpectrumSummary.h"

namespace soundanomaly {
// Read-only acoustic cues. No ranging, direction, velocity or semantic classification.
struct EffectsView {
  bool ready=false, toneReady=false, shiftReady=false, repeatReady=false, levelReady=false, modulationReady=false;
  float toneHz=0, concentration=0, shiftHz=0, shiftRate=0;
  float levelChangeDb=0, crest=0, modulation=0, repetition=0;
};
struct AcousticEffects {
  static constexpr int WINDOW=32, SHIFT_HOPS=8;
  float envelope[WINDOW]={};
  int count=0, head=0, toneCount=0;
  float anchorHz=0, lastTone=0, lastRms=0, heldShift=0, heldRate=0;
  bool shiftValid=false;
  EffectsView view;
  void reset(){count=head=toneCount=0;anchorHz=lastTone=lastRms=heldShift=heldRate=0;shiftValid=false;view=EffectsView{};}
  bool update(const float* power,float rms,float crest,bool usable){
    if(!usable){reset();return false;}
    return update(power,rms,crest,SpectrumSummary::scan(power));
  }
  bool update(const float* power,float rms,float crest,const SpectrumSummary& summary){
    if(!summary.valid||!std::isfinite(rms)||rms<=0||!std::isfinite(crest)||crest<0){reset();return false;}
    const float total=summary.total;const int peak=summary.peak;
    EffectsView v; v.ready=true;v.crest=crest;
    if(count){v.levelReady=true;v.levelChangeDb=20*(std::log10(rms)-std::log10(lastRms));}
    lastRms=rms;
    envelope[head]=std::log(rms);head=(head+1)%WINDOW;if(count<WINDOW)++count;
    // Tonal frequency estimate: only use isolated, interior, concentrated peaks.
    if(peak>1 && peak<N/2-1){
      v.concentration=(power[peak-1]+power[peak]+power[peak+1])/total;
      if(v.concentration>=.65f && power[peak-1]>0 && power[peak+1]>0){
        float a=std::log(power[peak-1]),b=std::log(power[peak]),c=std::log(power[peak+1]);
        float den=a-2*b+c;
        if(den < -1e-6f){float d=std::fmax(-.5f,std::fmin(.5f,.5f*(a-c)/den));v.toneHz=(peak+d)*(float(FS)/N);v.toneReady=true;}
      }
    }
    if(!v.toneReady){toneCount=0;shiftValid=false;}
    else {
      // Reject large inter-frame jumps; a changing dominant source is not a continuous tone.
      if(!toneCount||std::fabs(v.toneHz-lastTone)>2*float(FS)/N){anchorHz=v.toneHz;toneCount=1;shiftValid=false;}
      else if(++toneCount==SHIFT_HOPS+1){heldShift=v.toneHz-anchorHz;heldRate=heldShift/(SHIFT_HOPS*float(HOP)/FS);anchorHz=v.toneHz;toneCount=1;shiftValid=true;}
      lastTone=v.toneHz;v.shiftReady=shiftValid; if(shiftValid){v.shiftHz=heldShift;v.shiftRate=heldRate;}
    }
    // Envelope modulation and repetition: not echo identification or time-of-flight.
    // Bounded window and lag set; no extra FFT or audio buffer.
    if(count==WINDOW){
      float mean=0;for(float x:envelope)mean+=x/WINDOW;
      float var=0;for(float x:envelope){float d=x-mean;var+=d*d/WINDOW;}
      v.modulationReady=true;v.modulation=std::sqrt(var)*20/std::log(10.f);
      if(var>1e-4f){
        float best=0;
        for(int lag=4;lag<=16;++lag){float ab=0,aa=0,bb=0;for(int j=0;j<WINDOW-lag;++j){float a=envelope[(head+j)%WINDOW]-mean,b=envelope[(head+j+lag)%WINDOW]-mean;ab+=a*b;aa+=a*a;bb+=b*b;}if(aa>0&&bb>0)best=std::fmax(best,ab/std::sqrt(aa*bb));}
        v.repeatReady=true;v.repetition=std::fmin(1.f,best);
      }
    }
    view=v;return true;
  }
};

} // namespace soundanomaly
