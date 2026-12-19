#pragma once
#include "src/firmware/Config.h"
#include <cmath>

namespace soundanomaly {
// Shared positive-bin validation; callers may reuse the summary for the same frame.
struct SpectrumSummary {
  float total=0;
  int peak=1;
  bool valid=false;
  static SpectrumSummary scan(const float* p){
    SpectrumSummary s;
    for(int k=1;k<N/2;++k){
      if(!std::isfinite(p[k])||p[k]<0)return s;
      s.total+=p[k];if(p[k]>p[s.peak])s.peak=k;
    }
    s.valid=std::isfinite(s.total)&&s.total>0;return s;
  }
};

} // namespace soundanomaly
