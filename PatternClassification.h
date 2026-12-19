#pragma once
#include <stdint.h>
#include <cmath>
#include "SpectralAnalysis.h"
#include "AcousticEffects.h"
#include "HarmonicAnalysis.h"

namespace soundanomaly {
// Read-only acoustic morphology; no source, fault or probability inference.
enum PatternKind : uint8_t { PATTERN_UNKNOWN=0, PATTERN_TONAL=1, PATTERN_HARMONIC=2,
  PATTERN_BROADBAND=3, PATTERN_TRANSIENT=4, PATTERN_MODULATED=5, PATTERN_MIXED=6 };
struct PatternView { bool ready=false; uint8_t kind=0, candidate=0, streak=0; };
struct PatternClassification {
  static constexpr uint8_t REQUIRED=4;
  PatternView view;
  void reset(){view=PatternView{};}
  bool update(const SpectralView &s,const EffectsView &e,const HarmonicView &h){
    if(!s.ready||!e.ready||!std::isfinite(s.entropy)||!std::isfinite(e.crest)||!std::isfinite(e.concentration)||
       (s.fluxReady&&!std::isfinite(s.flux))||(e.levelReady&&!std::isfinite(e.levelChangeDb))||
       (e.modulationReady&&!std::isfinite(e.modulation))||(e.repeatReady&&!std::isfinite(e.repetition))||
       (h.ready&&(!std::isfinite(h.coverage)||!std::isfinite(h.overtonePct)))){reset();return false;}
    uint8_t k=PATTERN_MIXED;
    if((e.crest>=4.f&&s.fluxReady&&s.flux>=.35f)||(e.levelReady&&std::fabs(e.levelChangeDb)>=8.f))k=PATTERN_TRANSIENT;
    else if(e.modulationReady&&e.repeatReady&&e.modulation>=2.f&&e.repetition>=.65f)k=PATTERN_MODULATED;
    else if(h.ready&&h.count>=2&&h.coverage>=.65f&&h.overtonePct>=20.f)k=PATTERN_HARMONIC;
    else if(e.concentration>=.65f)k=PATTERN_TONAL;
    else if(s.entropy>=.80f&&e.concentration<=.25f)k=PATTERN_BROADBAND;
    if(k!=view.candidate){view.candidate=k;view.streak=1;}
    else if(view.streak<REQUIRED)++view.streak;
    // Transients are intentionally immediate; sustained classes require four consecutive frames.
    view.ready=k==PATTERN_TRANSIENT||view.streak>=REQUIRED;view.kind=view.ready?k:0;
    return view.ready;
  }
};

} // namespace soundanomaly
