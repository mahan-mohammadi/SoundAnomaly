// Host-only feature extraction microbenchmark, also compilable against V25.
#ifdef LEGACY_AMALGAMATION
#include "Firmware.cpp"
#else
#include "src/firmware/Internal.h"
#endif
#include <chrono>
#include <cstdio>
#include <algorithm>
#ifdef SA_NAMESPACED
using namespace soundanomaly;
#else
#define alarmActive alarm
#define FEATURE_DIM F
#endif

int main(){
  initDSP();
  constexpr int frames=32, iterations=12000;
  static float input[frames][N];
  for(int j=0;j<frames;++j)for(int k=0;k<N;++k){
    const float t=float(k)/FS,f=440+2*j;
    input[j][k]=2048+90*sinf(2*PI_F*f*t)+120*sinf(4*PI_F*f*t)+40*sinf(6*PI_F*f*t)+10*sinf(2*PI_F*2710*t);
  }
  volatile float sink=0;
  auto run=[&](bool telemetry){
    float elapsed[5];
    for(int r=0;r<5;++r){
      harmonic.reset();effects.reset();spectral.reset();
#ifdef V27_BENCH
      pattern.reset();
#endif
      auto begin=std::chrono::steady_clock::now();
      for(int i=0;i<iterations;++i){float x[FEATURE_DIM],rms;memcpy(audio,input[i%frames],sizeof(audio));
#ifdef V26_BENCH
        features(x,rms,telemetry);
#else
        features(x,rms);
#endif
        sink+=x[2];
      }
      elapsed[r]=std::chrono::duration<float,std::micro>(std::chrono::steady_clock::now()-begin).count()/iterations;
    }
    std::sort(elapsed,elapsed+5);return elapsed[2];
  };
  printf("monitor_us=%.3f\n",run(true));
#ifdef V26_BENCH
  printf("training_us=%.3f\n",run(false));
#endif
  printf("harmonic_state_bytes=%zu harmonic_view_bytes=%zu snapshot_bytes=%zu checksum=%.3f\n",sizeof(HarmonicAnalysis),sizeof(HarmonicView),sizeof(Snapshot),float(sink));
}
