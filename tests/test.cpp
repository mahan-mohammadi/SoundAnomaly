#include "../src/firmware/Internal.h"
void setup();
void loop();
using namespace soundanomaly; // Test-only convenience; production headers never import it.
#include "dense_reference.h"
#include <cassert>
#include <iostream>
#include <random>
#include <fstream>
int main(){
 setup(); assert(training && trainingExternal && TRAIN==3750 && trainingCapacity==18750); initDense();
 // V27 classifier: all six classes, priority, readiness, reset and nonfinite input.
 {PatternClassification c;SpectralView sv;EffectsView ev;HarmonicView hv;sv.ready=ev.ready=true;ev.crest=1.5f;
  auto sustained=[&](uint8_t expected){for(int i=0;i<3;++i){assert(!c.update(sv,ev,hv)&&c.view.candidate==expected&&c.view.kind==0);}assert(c.update(sv,ev,hv)&&c.view.kind==expected&&c.view.streak==4);};
  ev.concentration=.8f;sustained(PATTERN_TONAL);
  hv.ready=true;hv.count=3;hv.coverage=.9f;hv.overtonePct=40;sustained(PATTERN_HARMONIC);
  ev.modulationReady=ev.repeatReady=true;ev.modulation=3;ev.repetition=.8f;sustained(PATTERN_MODULATED);
  ev.levelReady=true;ev.levelChangeDb=9;assert(c.update(sv,ev,hv)&&c.view.kind==PATTERN_TRANSIENT);
  ev.levelChangeDb=0;ev.modulationReady=false;hv.ready=false;ev.concentration=.05f;sv.entropy=.95f;sustained(PATTERN_BROADBAND);
  sv.entropy=.5f;sustained(PATTERN_MIXED);sv.entropy=NAN;assert(!c.update(sv,ev,hv)&&!c.view.candidate);
  sv.entropy=.5f;sv.ready=false;assert(!c.update(sv,ev,hv));
  std::cout<<"V27 six pattern rules, priority, transitions, nonfinite and unavailable reset passed; state "<<sizeof(PatternClassification)<<" bytes\n";
 }
 int taps=0;for(int m=0;m<MEL;++m){taps+=melCount[m];assert(melOffset[m]+melCount[m]<=MEL_CAP);}
 // V25 exact spectra and FFT integration.
 {
  HarmonicAnalysis h;float p[N/2]={};p[16]=4;p[32]=9;p[48]=3;p[64]=2;p[101]=2;
  assert(h.update(p,true)&&h.view.ready&&h.view.count==4&&h.view.fundamentalHz==500);
  assert(fabsf(h.view.coverage-.9f)<1e-6f&&fabsf(h.view.shares[1]-.45f)<1e-6f&&h.view.deviationReady&&h.view.deviationPct==0);
  assert(fabsf(h.view.bandRatioDb-10*log10f(9))<1e-4f&&!h.view.stabilityReady);
  for(int j=0;j<7;++j){h.update(p,true);}assert(h.view.stabilityReady&&h.view.stabilityPct==0);
  for(int j=1;j<N/2;++j){p[j]*=10;}assert(h.update(p,true)&&fabsf(h.view.coverage-.9f)<1e-6f);
  p[48]=0;p[49]=30;assert(h.update(p,true)&&h.view.deviationReady&&h.view.deviationPct>0);
  h.reset();for(float &v:p)v=0;p[32]=10;assert(h.update(p,true)&&h.view.count==1&&!h.view.deviationReady&&h.view.bandRatioDb>59);
  for(int j=1;j<N/2;++j){p[j]=1;}assert(!h.update(p,true)&&!h.view.ready&&!h.view.stabilityReady);
  p[32]=1000;assert(h.update(p,true));p[3]=NAN;assert(!h.update(p,true)&&!h.view.ready);
  p[3]=1;assert(h.update(p,true));assert(!h.update(p,false)&&!h.view.ready);
  float x[FEATURE_DIM],rms;for(int j=0;j<N;++j)audio[j]=2048+90*sinf(2*3.14159265f*500*j/FS)+140*sinf(2*3.14159265f*1000*j/FS)+60*sinf(2*3.14159265f*1500*j/FS);
  for(int j=0;j<8;++j){assert(!features(x,rms));}assert(harmonic.view.ready&&harmonic.view.count==3&&fabsf(harmonic.view.fundamentalHz-500)<.2f&&harmonic.view.stabilityReady);
  assert(pattern.view.ready&&pattern.view.kind==PATTERN_HARMONIC);
  endEvidence();assert(!harmonic.view.ready&&!pattern.view.ready);
  std::cout<<"V25 harmonic power, dominant overtone, residual ratio, deviation, stability, volume invariance, broadband rejection, reset and FFT integration passed; state "<<sizeof(HarmonicAnalysis)<<" bytes, view "<<sizeof(HarmonicView)<<" bytes\n";
 }
 // V26 fingerprint shape, signed offsets, discontinuity and telemetry gating.
 {
  HarmonicAnalysis h;float p[N/2]={};p[16]=4;p[32]=9;p[48]=3;p[64]=2;p[101]=2;
  assert(h.update(p,true));auto &v=h.view;
  assert(v.dominantOrder==2&&fabsf(v.overtonePct-100.f*14/18)<1e-4f&&fabsf(v.centroidOrder-39.f/18)<1e-5f&&!v.changeReady);
  for(float &q:p){q*=2;}assert(h.update(p,true)&&v.changeReady&&v.changePct<1e-4f);
  p[16]=18;p[32]=8;assert(h.update(p,true)&&v.dominantOrder==1&&fabsf(v.changePct-100.f*5/18)<1e-4f);
  p[48]=0;p[49]=6;assert(h.update(p,true)&&fabsf(v.detunePct[2]-100.f/48)<1e-5f);
  p[49]=0;p[47]=6;assert(h.update(p,true)&&v.detunePct[2]<0&&v.deviationPct>0);
  h.reset();for(float &q:p)q=0;p[32]=1;assert(h.update(p,true)&&v.overtonePct==0&&v.centroidOrder==1&&!v.changeReady);
  p[32]=0;p[48]=1;assert(h.update(p,true)&&!v.changeReady&&!v.stabilityReady);
  assert(h.update(p,true)&&v.changeReady&&v.changePct==0);assert(!h.update(p,false)&&!v.changeReady);
  p[3]=-1;assert(!h.update(p,true));p[3]=0;assert(h.update(p,true)&&!v.changeReady);
  // Highest candidate / out-of-range partials; no wrap or stale data.
  for(float &q:p){q=0;}p[64]=10;p[128]=5;p[192]=3;assert(h.update(p,true)&&v.count==3&&v.shares[3]==0&&v.detunePct[5]==0);
  // Telemetry disabled must not change fitted feature values, heat or bands.
  float a[FEATURE_DIM],b[FEATURE_DIM],r1,r2,sp[BANDS],ht[HEAT_BANDS];
  for(int j=0;j<N;++j)audio[j]=2048+90*sinf(2*PI_F*500*j/FS)+60*sinf(2*PI_F*1000*j/FS);
  assert(!features(a,r1,true)&&harmonic.view.ready);memcpy(sp,spectrum,sizeof(sp));memcpy(ht,heat,sizeof(ht));
  assert(!features(b,r2,false)&&!harmonic.view.ready&&!spectral.view.ready&&!effects.view.ready&&!pattern.view.ready);
  assert(r1==r2&&!memcmp(a,b,sizeof(a))&&!memcmp(sp,spectrum,sizeof(sp))&&!memcmp(ht,heat,sizeof(ht)));
  assert(!features(b,r2,true)&&harmonic.view.ready&&!harmonic.view.changeReady);
  endEvidence();assert(!harmonic.view.changeReady);
  std::cout<<"V26 harmonic shape, signed detuning, continuity, edge bands and identical telemetry-disabled DSP passed\n";
 }
 // V22 passive acoustic cues: exact synthetic power distributions and envelope checks.
 {
  AcousticEffects a;float p[N/2]={};
  p[31]=.25f;p[32]=1;p[33]=.25f;
  assert(a.update(p,100,1.4f,true)&&a.view.toneReady&&fabsf(a.view.toneHz-1000)<.001f&&!a.view.shiftReady&&!a.view.levelReady);
  for(int j=0;j<8;++j) assert(a.update(p,100,1.4f,true));
  assert(a.view.shiftReady&&fabsf(a.view.shiftHz)<.001f&&a.view.levelReady);
  a.reset();
  for(int j=0;j<=8;++j){float d=j*.04f; p[31]=expf(-4*(-1-d)*(-1-d));p[32]=expf(-4*d*d);p[33]=expf(-4*(1-d)*(1-d));assert(a.update(p,100,1.4f,true));}
  assert(a.view.shiftReady&&fabsf(a.view.shiftHz-10)<.01f&&fabsf(a.view.shiftRate-78.125f)<.1f);
  a.reset();
  for(int j=0;j<=8;++j){float d=-j*.04f;p[31]=expf(-4*(-1-d)*(-1-d));p[32]=expf(-4*d*d);p[33]=expf(-4*(1-d)*(1-d));assert(a.update(p,100,1.4f,true));}
  assert(a.view.shiftReady&&fabsf(a.view.shiftHz+10)<.01f);
  for(int k=1;k<N/2;++k)p[k]=1;
  assert(a.update(p,200,2,true)&&!a.view.toneReady&&!a.view.shiftReady&&fabsf(a.view.levelChangeDb-6.0206f)<.001f);
  a.reset();
  for(int j=0;j<32;++j)assert(a.update(p,100*expf(.3f*sinf(j*2*3.14159265f/8)),2,true));
  assert(a.view.modulationReady&&a.view.repeatReady&&a.view.repetition>.99f&&a.view.modulation>1);
  a.reset();for(int j=0;j<32;++j)a.update(p,100,2,true);assert(a.view.modulationReady&&!a.view.repeatReady&&a.view.modulation<.001f);
  p[3]=NAN;assert(!a.update(p,100,2,true)&&!a.view.ready&&!a.view.shiftReady);
  p[3]=1;assert(a.update(p,100,2,true));assert(!a.update(p,100,2,false)&&!a.view.ready);
  // Verify integration with the existing Hann/FFT pipeline on a synthetic 1 kHz tone.
  float x[FEATURE_DIM],rms;for(int j=0;j<N;++j)audio[j]=2048+100*sinf(2*3.14159265f*1000*j/FS);
  for(int j=0;j<9;++j)assert(!features(x,rms));
  assert(effects.view.toneReady&&effects.view.shiftReady&&fabsf(effects.view.toneHz-1000)<.1f);
  assert(pattern.view.ready&&pattern.view.kind==PATTERN_TONAL);
  endEvidence();assert(!effects.view.ready&&!effects.view.shiftReady&&!pattern.view.ready);
  std::mt19937 noise(27);std::uniform_int_distribution<int> u(-120,120);
  for(int i=0;i<8;++i){for(int j=0;j<N;++j)audio[j]=2048+u(noise);assert(!features(x,rms));}
  assert(pattern.view.ready&&pattern.view.kind==PATTERN_BROADBAND);
  for(int j=0;j<N;++j){audio[j]=2048;}assert(!features(x,rms)&&!pattern.view.ready&&!pattern.view.candidate);
  audio[0]=0;assert(features(x,rms)&&!pattern.view.ready);endEvidence();
  std::cout<<"V27 FFT integration: harmonic, tonal, seeded broadband, quiet and clipped reset passed\n";
  std::cout<<"V22 tonal shift, sign, warm-up, broadband rejection, level change, envelope repetition, constant envelope, invalid data and FFT integration passed; state "<<sizeof(AcousticEffects)<<" bytes, view "<<sizeof(EffectsView)<<" bytes\n";
 }
 // V19 exact spectral distributions and audio integration.
 {
  SpectralAnalysis a;float p[N/2]={};p[32]=1;
  assert(a.update(p,true)&&a.view.ready&&!a.view.fluxReady);
  assert(a.view.centroidHz==1000&&a.view.dominantHz==1000&&a.view.rolloffHz==1000&&a.view.bandwidthHz==0&&a.view.entropy==0&&a.view.shares[1]==1);
  p[32]=1000;assert(a.update(p,true)&&a.view.fluxReady&&a.view.flux==0);
  p[32]=0;p[96]=1;assert(a.update(p,true)&&a.view.flux==1&&a.view.shares[2]==1);
  p[32]=1;assert(a.update(p,true)&&fabsf(a.view.centroidHz-2000)<.001f&&fabsf(a.view.bandwidthHz-1000)<.001f&&a.view.rolloffHz==3000&&fabsf(a.view.flux-.5f)<.00001f);
  for(int k=1;k<N/2;++k)p[k]=1;
  assert(a.update(p,true)&&fabsf(a.view.entropy-1)<.00001f&&fabsf(a.view.centroidHz-4000)<.01f);
  float shares=0;for(float x:a.view.shares)shares+=x;assert(fabsf(shares-1)<.00001f);
  p[2]=NAN;assert(!a.update(p,true)&&!a.view.ready&&!a.havePrevious);p[2]=1;
  assert(a.update(p,true)&&!a.view.fluxReady);assert(!a.update(p,false)&&!a.view.ready);
  p[2]=-1;assert(!a.update(p,true));memset(p,0,sizeof(p));assert(!a.update(p,true));
  spectral.reset();float x[FEATURE_DIM],rms;
  for(int i=0;i<N;++i)audio[i]=2048+300*sin(2*PI_F*32*i/N);
  assert(!features(x,rms)&&spectral.view.ready&&!spectral.view.fluxReady&&spectral.view.dominantHz==1000&&fabsf(spectral.view.centroidHz-1000)<1);
  assert(!features(x,rms)&&spectral.view.fluxReady&&spectral.view.flux<.00001f);
  endEvidence();assert(!spectral.view.ready&&!spectral.havePrevious);
  assert(!features(x,rms)&&!spectral.view.fluxReady);
  audio[0]=4095;assert(features(x,rms)&&!spectral.view.ready);
  for(int i=0;i<N;++i) { audio[i]=2048; }
  assert(!features(x,rms)&&!spectral.view.ready);
  std::cout<<"V19 spectral exact bins, power invariance, entropy, band shares, flux, invalid/quiet/clipped audio and gap reset passed; state "<<sizeof(SpectralAnalysis)<<" bytes, view "<<sizeof(SpectralView)<<" bytes\n";
 }
 std::mt19937 gen(11); std::uniform_real_distribution<float> noise(-100,100);
 float maxErr=0;for(int f=0;f<250;++f){
  for(int i=0;i<N;++i) audio[i]=2048+(f%4==0?0:300*sin(2*PI_F*(100+f*29)*i/FS))+(f%4==1?0:noise(gen));
  if(f%17==0)audio[10]=4095;
  float a[FEATURE_DIM],b[FEATURE_DIM],r1,r2,sp[BANDS],ht[HEAT_BANDS];bool c1=features(a,r1);memcpy(sp,spectrum,sizeof(sp));memcpy(ht,heat,sizeof(ht));bool c2=denseFeatures(b,r2);
  assert(c1==c2&&r1==r2);for(int j=0;j<FEATURE_DIM;++j){maxErr=fmaxf(maxErr,fabsf(a[j]-b[j]));assert(fabsf(a[j]-b[j])<0.0002f);}
  for(int j=0;j<BANDS;++j)assert(fabsf(sp[j]-spectrum[j])<0.005f);
  for(int j=0;j<HEAT_BANDS;++j)assert(fabsf(ht[j]-heat[j])<0.005f);
 }
 std::cout<<"DSP equivalence: 250 frames, max feature difference "<<maxErr<<", nonzero taps "<<taps<<" vs "<<MEL*(N/2-1)<<"\n";
 // Additional numerical cases: silence, impulse, near silence, near-Nyquist tones,
 // alternating samples, DC offsets and noise.
 float maxExtra=0,maxBand=0,maxHeat=0;
 for(int frame=0;frame<1000;++frame){
  for(int i=0;i<N;++i){
   float tone=sin(2*PI_F*(frame%256)*i/N),v=0;
   switch(frame%8){case 0:v=0;break;case 1:v=i==frame%N?1500:0;break;
    case 2:v=.001f*tone;break;case 3:v=1000*tone;break;
    case 4:v=1000*(i%2?1:-1);break;case 5:v=noise(gen);break;
    case 6:v=500*tone+noise(gen);break;default:v=sin(2*PI_F*7999*i/FS)*1000;break;}
   audio[i]=2048+v;
  }
  float a[FEATURE_DIM],b[FEATURE_DIM],r1,r2,sp[BANDS],ht[HEAT_BANDS];bool c1=features(a,r1);memcpy(sp,spectrum,sizeof(sp));memcpy(ht,heat,sizeof(ht));bool c2=denseFeatures(b,r2);
  assert(c1==c2&&r1==r2);
  for(int j=0;j<FEATURE_DIM;++j)maxExtra=fmaxf(maxExtra,fabsf(a[j]-b[j]));
  for(int j=0;j<BANDS;++j)maxBand=fmaxf(maxBand,fabsf(sp[j]-spectrum[j]));
  for(int j=0;j<HEAT_BANDS;++j)maxHeat=fmaxf(maxHeat,fabsf(ht[j]-heat[j]));
 }
 assert(maxExtra<0.0002f&&maxBand<0.02f&&maxHeat<0.02f);
 std::cout<<"Additional 1000 FFT cases: max feature "<<maxExtra<<", band dB "<<maxBand<<", heat dB "<<maxHeat<<"\n";
 assert(perfP95(perf)==0);
 for(int i=0;i<95;++i)recordPerf(500,1000,500,2000);
 for(int i=0;i<4;++i)recordPerf(3000,4000,1000,8000);
 recordPerf(5000,10000,1000,16000);
 assert(perf.count==100&&perf.bins[2]==95&&perf.bins[8]==4&&perf.bins[16]==1&&perfP95(perf)==3&&perf.totalUs==238000);
 assert(perf.featureUs==5000&&perf.analysisUs==10000&&perf.outputUs==1000);
 for(int i=0;i<100;++i)recordPerf(6000,10000,1000,17000);
 assert(perfP95(perf)==17&&perf.bins[16]==101);
 perf={};for(int i=0;i<100;++i)recordPerf(800,1000,200,2000);
 std::cout<<"Latency histogram, percentile boundaries, stage measurements and overflow bucket passed\n";
 for(int i=0;i<TRAIN;++i){for(int j=0;j<FEATURE_DIM;++j)training[i][j]=(j==0?35:0)+0.4f*sin(i*0.08+j);quietFrame[i]=false;trainingTick[i]=2*i;}
 fitModel();assert(store.count==1&&store.profiles[0].rnn.valid&&store.profiles[0].pred.valid);assert(loadStore());
 // V12: training support, matching cadence, distinct scales and persistence.
 assert(sizeof(ScaleStore)<2048);
 for(int k=0;k<SCALE_COUNT;++k){const auto &sm=scaleStore.profiles[0].scales[k];assert(sm.enabled&&sm.fitBlocks==uint32_t(FIT/SCALE_ROWS[k])&&sm.calBlocks==uint32_t((TRAIN-CAL)/SCALE_ROWS[k]));}
 ScaleProfile savedScales=scaleStore.profiles[0];Model &m0=store.profiles[0];
 float normal[FEATURE_DIM],shifted[FEATURE_DIM];memcpy(normal,m0.center,sizeof(normal));memcpy(shifted,normal,sizeof(shifted));shifted[0]+=20*m0.scale[0];
 resetScales();for(int i=0;i<15;++i)updateScales(m0,0,shifted,false);assert(!scaleState[0].ready);
 updateScales(m0,0,shifted,false);assert(scaleState[0].ready&&scaleState[0].score>=1&&!scaleState[1].ready&&!scalesNormal());
 for(int i=16;i<256;++i)updateScales(m0,0,shifted,false);
 for(const auto &st:scaleState)assert(st.ready&&st.score>=1);
 for(int i=0;i<256;++i)updateScales(m0,0,normal,false);
 assert(scalesNormal());
 endEvidence();for(const auto &st:scaleState)assert(!st.ready&&st.count==0);
 // No continuity across a gap: artificially break every training pair.
 for(int i=0;i<TRAIN;++i)trainingTick[i]=3*i;
 fitScales(m0,0);for(const auto &sm:scaleStore.profiles[0].scales)assert(!sm.enabled);
 for(int i=0;i<TRAIN;++i)trainingTick[i]=2*i;
 // A short training run supports only the short and medium scale.
 int originalTrain=TRAIN;assert(setTrainingGoal(MIN_TRAIN));fitScales(m0,0);
 assert(scaleStore.profiles[0].scales[0].enabled&&scaleStore.profiles[0].scales[1].enabled&&!scaleStore.profiles[0].scales[2].enabled);
 assert(setTrainingGoal(originalTrain));scaleStore.profiles[0]=savedScales;assert(saveStore());
 auto storedSidecar=mockNvs["scales12"];mockNvs.erase("scales12");assert(loadStore()&&!scaleSaveError&&!scaleStore.profiles[0].scales[0].enabled);
 mockNvs["scales12"]=storedSidecar;assert(loadStore()&&scaleStore.profiles[0].scales[2].enabled);
 mockNvs["scales12"][10]^=1;assert(loadStore()&&scaleSaveError&&!scaleStore.profiles[0].scales[0].enabled);
 mockNvs["scales12"]=storedSidecar;assert(loadStore());
 scaleStore.profiles[0].modelHash^=1;assert(saveScales()&&loadStore()&&!scaleStore.profiles[0].scales[0].enabled);
 scaleStore.profiles[0]=savedScales;failScales=true;assert(!saveStore()&&scaleSaveError&&!modelSaveError);failScales=false;assert(saveStore());
 std::cout<<"Multiscale cadence, sustained shift/recovery, gap reset, short-session support, legacy import, checksum/hash and independent save failure passed; sidecar "<<sizeof(ScaleStore)<<" bytes, live accumulators "<<sizeof(scaleState)<<" bytes\n";
 // Change final split only; residual fitting remains unchanged when RNG reset.
 store.count=0; rng=123;fitModel();Model old=store.profiles[0];ScaleProfile oldScales=scaleStore.profiles[0];
 for(int i=CAL;i<TRAIN;++i)training[i][0]+=20;
 store.count=0;rng=123;fitModel();Model changed=store.profiles[0];
 assert(old.errorScale==changed.errorScale&&old.rnn.errorScale==changed.rnn.errorScale&&old.pred.errorScale==changed.pred.errorScale);assert(changed.calibration>old.calibration);
 for(int k=0;k<SCALE_COUNT;++k){const auto &a=oldScales.scales[k];const auto &b=scaleStore.profiles[0].scales[k];assert(!memcmp(a.center,b.center,sizeof(a.center))&&!memcmp(a.spread,b.spread,sizeof(a.spread)));assert(b.limit>a.limit);}
 std::cout<<"Independent final split: calibration "<<old.calibration<<" -> "<<changed.calibration<<"; residual scales unchanged\n";
 assert(retainProfile(0,1.1f,1.0f,4.5f));assert(!retainProfile(0,1.4f,1.0f,4.5f));assert(!retainProfile(0,3.3f,3.2f,4.5f));assert(!retainProfile(-1,1,1,4.5f));
 std::cout<<"Profile hysteresis boundary tests passed\n";
 // Baseline immutability and bounded online adaptation, including reboot semantics.
 Model baseline=store.profiles[0]; float z[FEATURE_DIM]={};
 assert(onlineUpdate(0,z)); assert(adaptHealth[0].updates==1&&adaptHealth[0].movement>0);
 assert(memcmp(&baseline,&store.profiles[0],sizeof(Model))==0);
 assert(saveStore());assert(loadStore());assert(adaptHealth[0].updates==0);
 assert(memcmp(&baseline,&liveModels[0],sizeof(Model))==0);
 Model unsafe=baseline;unsafe.b2[0]+=100;assert(!candidateSafe(unsafe,baseline));
 unsafe=baseline;unsafe.w1[0][0]=NAN;assert(!candidateSafe(unsafe,baseline));
 // A small global RMS displacement can still fail an individual anchor test.
 Model simple={};Model anchorBad=simple;for(int j=0;j<FEATURE_DIM;++j)anchorBad.b2[j]=0.13f;
 assert(weightMovement(anchorBad,simple)<MAX_WEIGHT_RMS);assert(!candidateSafe(anchorBad,simple));
 liveModels[0].b2[0]+=100;assert(!onlineUpdate(0,z));assert(adaptHealth[0].locked&&adaptHealth[0].rejected==1&&adaptHealth[0].rollbacks==1);
 assert(memcmp(&baseline,&liveModels[0],sizeof(Model))==0);assert(!onlineUpdate(0,z));
 assert(adaptHealth[0].rejected==1);executeCommand('b');assert(commandResult==1&&paused&&!adaptHealth[0].locked&&adaptHealth[0].rollbacks==2);
 executeCommand('p');assert(!paused);alarmActive=true;executeCommand('b');assert(commandResult==2&&!paused);alarmActive=false;
 float x[FEATURE_DIM],ae,b,w;memcpy(x,baseline.center,sizeof(x));x[0]+=10*baseline.scale[0];
 float g=guardedScore(0,x,false,ae,b,w);assert(g>=BASELINE_FLOOR*b&&g>=w);
 int streak=0;for(int i=1;i<ADAPT_SAFE_FRAMES;++i)assert(adaptationGate(false,false,true,0.2f,true,streak)==7);
 assert(adaptationGate(false,false,true,0.2f,true,streak)==6);
 assert(adaptationGate(false,false,true,1.0f,true,streak)==4&&streak==0);
 assert(adaptationGate(false,false,false,0,true,streak)==3);
 assert(adaptationGate(true,false,true,0,true,streak)==1);
 assert(adaptationGate(false,true,true,0,true,streak)==2);
 assert(adaptationGate(false,false,true,0,false,streak)==5);
 std::cout<<"Baseline immutability, save/reboot, anchor and weight guards, rollback, lock, score floor and eligibility tests passed; RAM model copies: "<<sizeof(liveModels)<<" bytes\n";

 failProfiles=true;assert(!saveStore());assert(saveArchive());assert(modelSaveError&&!archiveSaveError);failProfiles=false;assert(saveStore());failArchive=true;assert(!saveArchive());assert(!modelSaveError&&archiveSaveError);failArchive=false;assert(saveArchive());
 // V13: migration, frozen centroid, persistent labels and queue validation.
 memset(&archive,0,sizeof(archive));memset(clusterMeta,0,sizeof(clusterMeta));
 memset(fingerprint,0,sizeof(fingerprint));fingerprintFrames=1;
 assert(classifyFingerprint()==1);fingerprint[0]=40;assert(classifyFingerprint()==2);
 assert(clusterSeparation[0]>2&&clusterSeparation[0]==clusterSeparation[1]);
 events=2;eventHead=eventCount=2;history[0]={1,100,20,5,0,bootId,1,false};history[1]={2,200,30,6,0,bootId,2,false};
 assert(saveArchive());auto legacy=(const unsigned char*)&archive;mockNvs["events"]={legacy,legacy+sizeof(archive)};
 assert(loadArchive()&&archive.clusterCount==2&&!clusterMeta[0].label[0]);
 assert(validLabel("Fan rattle-1")&&validLabel("")&&!validLabel("=1+2")&&!validLabel(" a")&&!validLabel("A, B")&&!validLabel("A ")&&!validLabel("abcdefghijklmnopqrstuvwxy"));
 uint32_t v=0;assert(parseU32("4294967295",v)&&v==UINT32_MAX&&!parseU32("4294967296",v)&&!parseU32("-1",v)&&!parseU32("",v));
 LabelEdit edit={bootId,archiveRevision,1,{"Fan rattle",1}};
 executeLabel(edit);assert(labelResult==1&&archiveRevision==1&&clusterMeta[0].frozen&&!strcmp(clusterMeta[0].label,"Fan rattle"));
 assert(mockNvs["events"].size()==sizeof(LabeledArchive));
 fingerprint[0]=2;assert(classifyFingerprint()==1&&archive.clusters[0].center[0]==0&&archive.clusters[0].count==2);
 assert(saveArchive());memset(clusterMeta,0,sizeof(clusterMeta));assert(loadArchive()&&clusterMeta[0].frozen&&!strcmp(clusterMeta[0].label,"Fan rattle"));
 executeLabel(edit);assert(labelResult==4);edit.revision=archiveRevision;strcpy(edit.meta.label,"Changed");edit.meta.frozen=0;
 failArchive=true;executeLabel(edit);assert(labelResult==3&&clusterMeta[0].frozen&&!strcmp(clusterMeta[0].label,"Fan rattle")&&archiveRevision==1);failArchive=false;
 alarmActive=true;executeLabel(edit);assert(labelResult==2);alarmActive=false;
 server.args={{"token","wrong"},{"label","Changed"},{"frozen","0"},{"boot",std::to_string(bootId)},{"revision",std::to_string(archiveRevision)},{"id","1"}};
 serveLabel();assert(server.status==403);server.args["token"]=controlToken;server.args["label"]="=BAD";serveLabel();assert(server.status==400);server.args["label"]="Changed";serveLabel();assert(server.status==202&&pendingCommand=='l');serveLabel();assert(server.status==409);LabelEdit queued=pendingLabel;pendingCommand=0;executeLabel(queued);assert(labelResult==1&&!clusterMeta[0].frozen&&!strcmp(clusterMeta[0].label,"Changed"));
 fingerprint[0]=2;assert(classifyFingerprint()==1&&archive.clusters[0].center[0]>0);publish(1,0,30,false,true);serveCSV();assert(server.response.find("current_cluster_label")!=std::string::npos&&server.response.find(",Changed\r\n")!=std::string::npos);
 auto goodArchive=mockNvs["events"];mockNvs["events"][10]^=1;assert(!loadArchive()&&storageError&&!clusterMeta[0].label[0]);mockNvs["events"]=goodArchive;assert(loadArchive());
 edit.revision=archiveRevision;executeCommand('x');assert(commandResult==1&&!archive.clusterCount&&!clusterMeta[0].label[0]&&!mockNvs.count("events"));executeLabel(edit);assert(labelResult==4);
 memset(fingerprint,0,sizeof(fingerprint));fingerprintFrames=1;assert(classifyFingerprint()==1);edit.revision=archiveRevision;strcpy(edit.meta.label,"abcdefghijklmnopqrstuvwx");executeLabel(edit);assert(labelResult==1);
 std::cout<<"V13 migration/checksum, label validation, freeze/unfreeze, HTTP token/queue, stale edit, rollback, CSV and erase tests passed; labeled archive "<<sizeof(LabeledArchive)<<" bytes\n";
 // V15: independent condition aggregation, trend, gaps and bounded export.
 resetCondition();store.threshold=4.5f;
 for(int i=0;i<CONDITION_FRAMES-1;++i)recordCondition(0,2,3,i<750);
 assert(conditionCount==0&&conditionAcc.count==3749);
 recordCondition(0,4,3,false);assert(conditionCount==1&&conditionSummary[0].windows==1);
 auto &c=conditionSummary[0];assert(fabsf(c.mean-(2+2.0f/3750))<1e-5f&&c.peak==4&&c.levelDelta==3&&c.alarmPct==20&&c.fast==c.slow&&c.threshold==4.5f);
 float oldMean=c.mean;for(int i=0;i<CONDITION_FRAMES;++i)recordCondition(0,5,-2,false);
 assert(fabsf(c.fast-(oldMean+(5-oldMean)/3))<1e-5f&&fabsf(c.slow-(oldMean+(5-oldMean)*2/31))<1e-5f&&c.fast>c.slow);
 recordCondition(0,1,1,false);recordCondition(1,2,2,false);assert(c.discarded==1&&conditionAcc.profile==1);
 endEvidence();assert(conditionSummary[1].discarded==1&&!conditionAcc.count&&conditionCount==2);
 recordCondition(0,1,0,false);recordCondition(0,NAN,0,false);assert(c.discarded==2&&!conditionAcc.count);
 recordCondition(0,1,0,false);executeCommand('+');assert(c.discarded==3&&!conditionAcc.count&&store.threshold==5);executeCommand('-');
 for(int i=0;i<CONDITION_FRAMES;++i)recordCondition(1,200,-200,true);
 assert(conditionSummary[1].mean==100&&conditionSummary[1].peak==100&&conditionSummary[1].levelDelta==-120&&conditionSummary[1].alarmPct==100);
 for(int j=0;j<65;++j){mockMillis+=60000;for(int i=0;i<CONDITION_FRAMES;++i)recordCondition(0,j%2?100:0,120,true);}
 assert(conditionCount==CONDITION_HISTORY&&c.windows==67&&conditionHistory[conditionHead].index==8);
 serveConditionCSV();assert(server.status==200&&server.response.size()<8191);std::ofstream("condition.csv")<<server.response;
 assert(sizeof(conditionHistory)==CONDITION_HISTORY*sizeof(ConditionWindow));
 std::cout<<"V15 condition window, EMA, profile isolation, gap/nonfinite/threshold resets, caps and ring export passed; runtime state "<<sizeof(conditionHistory)+sizeof(conditionSummary)+sizeof(conditionAcc)<<" bytes\n";
 resetCondition();assert(!conditionCount&&!c.windows&&!conditionSummary[1].windows&&!conditionAcc.count);
 for(int i=0;i<CONDITION_FRAMES;++i)recordCondition(0,2,3,false);
 // Full archive payload: maximum event and cluster counts and max-length labels.
 for(int k=1;k<MAX_CLUSTERS;++k){fingerprint[0]=k*100;assert(classifyFingerprint()==k+1);strcpy(clusterMeta[k].label,"abcdefghijklmnopqrstuvwx");}
 events=HISTORY;eventCount=HISTORY;eventHead=0;for(int k=0;k<HISTORY;++k)history[k]={uint32_t(k+1),UINT32_MAX-1,UINT32_MAX-2,123.45f,0,UINT32_MAX,k%MAX_CLUSTERS+1,false};
 auto savedCount=store.count;store.count=MAX_PROFILES;publish(1,0,30,false,true);serveStatus();std::ofstream("full.json")<<server.response;assert(server.status==200&&server.response.size()<STATUS_JSON_CAP-1);std::cout<<"Full archive status response: "<<server.response.size()<<" / "<<STATUS_JSON_CAP<<" bytes\n";serveCSV();assert(server.response.size()<4095);store.count=savedCount;
 // Stress long-uptime counters with full archive, restoring the published snapshot afterwards.
 {Snapshot old=snapshot;auto &s=snapshot;
  s.events=s.errors=s.overflows=s.clippedFrames=s.readTimeouts=s.profileSwitches=s.invalidFrames=UINT32_MAX;
  s.frameUs=s.peakFrameUs=s.slowFrames=s.totalFrameUs=s.peakTotalFrameUs=s.slowTotalFrames=UINT32_MAX;
  s.archiveRevision=s.labelSequence=s.commandSequence=UINT32_MAX;
  for(int k=0;k<HISTORY;++k){s.recent[k].id=UINT32_MAX-k;s.recent[k].peak=1234567.89f;}
  for(int k=0;k<MAX_CLUSTERS;++k)s.clusterCounts[k]=UINT32_MAX;
  for(int k=0;k<MAX_PROFILES;++k){s.modelHealth[k].updates=s.modelHealth[k].rejected=s.modelHealth[k].rollbacks=UINT32_MAX;s.condition[k].windows=s.condition[k].discarded=s.condition[k].lastMs=UINT32_MAX;}
  s.harmonic.ready=s.harmonic.changeReady=s.harmonic.deviationReady=s.harmonic.stabilityReady=true;s.harmonic.count=6;s.harmonic.fundamentalHz=500;s.harmonic.dominantOrder=2;s.harmonic.centroidOrder=3.25f;s.harmonic.overtonePct=90;s.harmonic.changePct=100;
  for(int j=0;j<6;++j){s.harmonic.shares[j]=1.f/6;s.harmonic.detunePct[j]=j?-.25f:0;}
  serveStatus();assert(server.status==200&&server.response.size()<STATUS_JSON_CAP-1);std::ofstream("stress.json")<<server.response;std::cout<<"Long-uptime full status response: "<<server.response.size()<<" / "<<STATUS_JSON_CAP<<" bytes\n";snapshot=old;
 }
 {float p[N/2]={};p[32]=1;spectral.reset();spectral.update(p,true);spectral.update(p,true);p[31]=p[33]=.25f;effects.reset();for(int j=0;j<9;++j)effects.update(p,100,1.4f,true);harmonic.reset();for(int j=0;j<8;++j)harmonic.update(p,true);}
 for(int j=0;j<4;++j)pattern.update(spectral.view,effects.view,harmonic.view);
 publish(1,0,30,false,true);serveStatus();std::ofstream("fresh.json")<<server.response;mockMillis+=1500;serveStatus();std::ofstream("stale.json")<<server.response;
 assert(server.response.find("\"stale\":1")!=std::string::npos);assert(server.response.find("\"valid\":0")!=std::string::npos);
 loop();assert(readTimeouts==1);std::cout<<"Storage failure isolation, stale status and timeout tests passed\n";
 // All four duration commands and split bounds, plus explicit restart and cancel.
 for(int c: {int('1'),int('2'),int('5'),int('0')}) {executeCommand(c);assert(commandResult==1&&TRAIN==commandGoal(c)&&learned==0&&collecting);assert(FIT<CAL&&CAL<TRAIN&&TRAIN<=trainingCapacity);}
 executeCommand('1');for(int i=0;i<N;++i)audio[i]=2048;
 processFrame();processFrame();assert(learned==1&&quietTraining==1&&splitQuiet[0]==1);
 audio[0]=4095;processFrame();processFrame();assert(learned==1&&rejectedTraining==1&&trainingGaps==2);
 audio[0]=NAN;processFrame();processFrame();assert(learned==1&&rejectedTraining==2&&invalidFrames==2);
 audio[0]=2048;processFrame();processFrame();assert(learned==2&&!trainingPair(1,1));
 executeCommand('c');assert(commandResult==1&&!collecting&&learned==0);
 executeCommand('0');assert(TRAIN==18750&&collecting);
 for(int i=0;i<TRAIN;++i){for(int j=0;j<FEATURE_DIM;++j)training[i][j]=(j==0?35:0)+0.4f*sin(i*0.08+j);quietFrame[i]=false;trainingTick[i]=2*i;}
 learned=TRAIN;fitPending=true;fitModel();assert(store.count==2&&!collecting&&fittingPercent==100&&store.profiles[1].rnn.valid&&loadStore());
 std::cout<<"All durations, clipping/nonfinite rejection, sequence gaps, cancel and full 10-minute synthetic fit passed\n";
 store.count=MAX_PROFILES;executeCommand('1');assert(commandResult==2&&!collecting&&TRAIN==18750);store.count=2;
 // V17: isolated name edits, exact backup roundtrip, guarded import and persistence.
 refreshProfileCache();bootId=771;strcpy(controlToken,"test-token");alarmActive=false;collecting=false;fitPending=false;
 ProfileEdit pe={};pe.boot=bootId;pe.revision=profileRevision;pe.id=1;strcpy(pe.backup.name,"Fan low speed");
 const uint32_t firstHash=hashBytes(&store.profiles[0],sizeof(Model));executeProfile(pe);assert(profileResult==1&&profileNames[0].hash==firstHash&&!strcmp(profileNames[0].name,"Fan low speed"));
 assert(hashBytes(&store.profiles[0],sizeof(Model))==firstHash);executeProfile(pe);assert(profileResult==4);
 pe.revision=profileRevision;strcpy(pe.backup.name,"Rejected name");failNames=true;executeProfile(pe);failNames=false;assert(profileResult==3&&!strcmp(profileNames[0].name,"Fan low speed"));
 loadProfileMetadata();refreshProfileCache();assert(!strcmp(profileNames[0].name,"Fan low speed"));
 server.args={{"id","1"},{"boot",std::to_string(bootId)},{"revision",std::to_string(profileRevision)}};serveBackup();assert(server.status==200&&server.response.size()==BACKUP_TEXT);std::string hex=server.response;
 ProfileBackup backup={};assert(decodeBackup(hex.c_str(),backup)&&validBackup(backup));assert(!memcmp(&backup.model,&store.profiles[0],sizeof(Model))&&!strcmp(backup.name,"Fan low speed"));
 assert(!decodeBackup("abc",backup));auto bad=hex;bad[12]='z';assert(!decodeBackup(bad.c_str(),backup));assert(decodeBackup(hex.c_str(),backup));
 backup.model.center[0]=NAN;backup.checksum=hashBytes(&backup,offsetof(ProfileBackup,checksum));assert(!validBackup(backup));assert(decodeBackup(hex.c_str(),backup));
 backup.model.center[0]+=1;backup.scale.modelHash=hashBytes(&backup.model,sizeof(Model));backup.checksum=hashBytes(&backup,offsetof(ProfileBackup,checksum));assert(validBackup(backup));
 pe={};pe.boot=bootId;pe.revision=profileRevision;pe.backup=backup;failScales=true;executeProfile(pe);failScales=false;assert(profileResult==3&&store.count==2);
 failProfiles=true;executeProfile(pe);failProfiles=false;assert(profileResult==3&&store.count==2);assert(loadStore()&&store.count==2);
 char portable[BACKUP_TEXT+1];encodeBackup(backup,portable);
 server.args={{"token","bad"},{"op","import"},{"boot",std::to_string(bootId)},{"revision",std::to_string(profileRevision)},{"backup",portable}};serveProfileEdit();assert(server.status==403);
 server.args["token"]="test-token";server.args["backup"]="bad";serveProfileEdit();assert(server.status==400);server.args["backup"]=portable;pendingCommand=0;serveProfileEdit();assert(server.status==202&&pendingCommand=='m');serveProfileEdit();assert(server.status==409);pendingCommand=0;
 executeProfile(pendingProfile);assert(profileResult==1&&store.count==3&&!strcmp(profileNames[2].name,"Fan low speed"));assert(loadStore()&&store.count==3);loadProfileMetadata();assert(!strcmp(profileNames[2].name,"Fan low speed"));assert(!memcmp(&store.profiles[2],&backup.model,sizeof(Model)));
 pe.revision=profileRevision;executeProfile(pe);assert(profileResult==2&&store.count==3); // duplicate
 backup.model.center[0]+=1;backup.scale.modelHash=hashBytes(&backup.model,sizeof(Model));backup.checksum=hashBytes(&backup,offsetof(ProfileBackup,checksum));pe.backup=backup;pe.revision=profileRevision;
 failNames=true;executeProfile(pe);failNames=false;assert(profileResult==5&&store.count==4);pe.revision=profileRevision;executeProfile(pe);assert(profileResult==2&&store.count==4);
 serveProfiles();assert(server.status==200&&server.response.find("Fan low speed")!=std::string::npos);std::ofstream("profiles.json")<<server.response;
 // V23 lifecycle: exact identity, explicit confirmation, history reset and storage outcomes.
 {const bool wasPaused=paused;paused=true;alarmActive=false;collecting=false;fitPending=false;
  ProfileEdit life={};life.boot=bootId;life.revision=profileRevision;life.id=4;life.action=PROFILE_REPLACE;
  life.expectedHash=hashBytes(&store.profiles[3],sizeof(Model));life.backup=backup;
  life.backup.model.center[0]+=3;life.backup.scale.modelHash=hashBytes(&life.backup.model,sizeof(Model));life.backup.checksum=hashBytes(&life.backup,offsetof(ProfileBackup,checksum));assert(validBackup(life.backup));
  assert(eraseLongHistory());ConditionWindow cw={};cw.profile=0;cw.mean=1;cw.peak=2;recordLong(cw);assert(saveLongHistory());
  const uint32_t previous=life.expectedHash,rev=profileRevision;const auto first=hashBytes(&store.profiles[0],sizeof(Model));
  paused=false;executeProfile(life);assert(profileResult==2&&profileRevision==rev&&longStore.hour[0].minutes==1);paused=true;
  ++life.expectedHash;executeProfile(life);assert(profileResult==4&&longStore.hour[0].minutes==1);life.expectedHash=previous;
  life.action=PROFILE_DELETE;life.id=1;life.expectedHash=first;life.keepOtherHistory=true;executeProfile(life);assert(profileResult==2&&store.count==4);life.keepOtherHistory=false;life.id=4;life.expectedHash=previous;life.action=PROFILE_REPLACE;
  failLongRemove=true;executeProfile(life);failLongRemove=false;assert(profileResult==6&&store.count==4&&hashBytes(&store.profiles[3],sizeof(Model))==previous);
  failProfiles=true;executeProfile(life);failProfiles=false;assert(profileResult==7&&store.count==4&&profileRevision==rev&&hashBytes(&store.profiles[3],sizeof(Model))==previous&&!mockNvs.count("trend16a")&&!mockNvs.count("trend16b"));assert(saveStore());
  executeProfile(life);assert(profileResult==1&&store.count==4&&profileRevision==rev+1&&hashBytes(&store.profiles[0],sizeof(Model))==first&&conditionCount==0&&longStore.hourCount==0);
  assert(loadStore()&&!memcmp(&store.profiles[3],&life.backup.model,sizeof(Model)));
  executeProfile(life);assert(profileResult==4);
  life.revision=profileRevision;life.expectedHash=hashBytes(&store.profiles[3],sizeof(Model));executeProfile(life);assert(profileResult==2); // same model
  // V27 selective lifecycle with mixed, wrapped completed records and both flash slots.
  life.keepOtherHistory=true;life.backup.model.center[0]+=7;life.backup.scale.modelHash=hashBytes(&life.backup.model,sizeof(Model));life.backup.checksum=hashBytes(&life.backup,offsetof(ProfileBackup,checksum));
  assert(eraseLongHistory());resetCondition();
  for(int n=0;n<1441;++n){ConditionWindow w={};w.mean=1;w.peak=2;w.endMs=n;w.profile=0;recordLong(w);w.profile=3;recordLong(w);}
  assert(longStore.hourCount==48&&longStore.dayCount==2&&longStore.hour[0].minutes==1&&longStore.hour[3].minutes==1);assert(saveLongHistory());longDirty=true;assert(saveLongHistory());
  for(int n=0;n<60;++n){conditionHistory[n].profile=n%2?3:0;conditionHistory[n].index=n;}conditionHead=12;conditionCount=60;conditionSummary[0].windows=31;conditionSummary[3].windows=29;
  failLong=true;executeProfile(life);failLong=false;assert(profileResult==6&&longStore.hourCount==48&&conditionCount==60&&hashBytes(&store.profiles[3],sizeof(Model))==life.expectedHash);
  failLongRemove=true;executeProfile(life);failLongRemove=false;assert(profileResult==6&&longStore.hourCount==24&&longStore.dayCount==1&&conditionCount==60&&hashBytes(&store.profiles[3],sizeof(Model))==life.expectedHash);
  failProfiles=true;executeProfile(life);failProfiles=false;assert(profileResult==7&&conditionCount==30&&conditionSummary[0].windows==31&&!conditionSummary[3].windows&&longStore.hour[0].minutes==1&&!longStore.hour[3].minutes);assert(saveStore());
  executeProfile(life);assert(profileResult==1&&conditionCount==30&&longStore.hourCount==24&&longStore.dayCount==1&&!longStore.modelHash[3]);
  for(int n=0;n<conditionCount;++n){const auto &w=conditionHistory[(conditionHead+CONDITION_HISTORY-conditionCount+n)%CONDITION_HISTORY];assert(w.profile==0&&w.index==uint32_t((12+2*n)%60));}
  assert(loadStore());loadLongHistory();assert(!longError&&longStore.hourCount==24&&longStore.dayCount==1&&longStore.hour[0].minutes==1);for(unsigned n=0;n<longStore.hourCount;++n)assert(longStore.hours[(longStore.hourHead+LONG_HOURS-longStore.hourCount+n)%LONG_HOURS].profile==0);
  life.revision=profileRevision;life.expectedHash=hashBytes(&store.profiles[3],sizeof(Model));life.keepOtherHistory=false;
  std::cout<<"V27 selective history wrapped ring, partials, failed write/remove/model save, replacement and reboot passed\n";
  server.args={{"token","test-token"},{"op","delete"},{"boot",std::to_string(bootId)},{"revision",std::to_string(profileRevision)},{"id","4"},{"hash",std::to_string(life.expectedHash)}};pendingCommand=0;serveProfileEdit();assert(server.status==400&&pendingCommand==0);
  server.args["confirm"]="KEEP_OTHER_HISTORY";serveProfileEdit();assert(server.status==202&&pendingProfile.action==PROFILE_DELETE&&pendingProfile.keepOtherHistory);pendingCommand=0;
  {ConditionWindow w={};w.profile=3;w.mean=1;w.peak=2;for(int n=0;n<61;++n)recordLong(w);assert(longStore.hourCount==25&&longStore.hour[3].minutes==1);assert(saveLongHistory());}
  failNames=true;executeProfile(pendingProfile);failNames=false;assert(profileResult==8&&store.count==3&&loadStore()&&store.count==3);loadLongHistory();assert(!longError&&longStore.hourCount==24&&longStore.hour[0].minutes==1);assert(saveProfileMetadata());
  life.id=3;life.revision=profileRevision;life.expectedHash=hashBytes(&store.profiles[2],sizeof(Model));life.action=PROFILE_DELETE;executeProfile(life);assert(profileResult==1&&store.count==2&&loadStore()&&store.count==2);
  // Delete from the middle: later profiles renumber, history reset is mandatory, failed saves roll back.
  {const unsigned n0=store.count;assert(n0==2);
   Model savedModels[MAX_PROFILES];ScaleProfile savedScales[MAX_PROFILES];ProfileName savedNames[MAX_PROFILES];
   memcpy(savedModels,store.profiles,sizeof(savedModels));memcpy(savedScales,scaleStore.profiles,sizeof(savedScales));memcpy(savedNames,profileNames,sizeof(savedNames));
   Model m0=store.profiles[0],m1=store.profiles[1],m2=m1;m2.center[0]+=11;const uint32_t h0=hashBytes(&m0,sizeof(Model)),h2=hashBytes(&m2,sizeof(Model));
   store.profiles[2]=m2;store.count=3;scaleStore.profiles[2]=ScaleProfile{};scaleStore.profiles[2].modelHash=h2;
   profileNames[2]=ProfileName{};profileNames[2].hash=h2;strcpy(profileNames[2].name,"Third");
   liveModels[0]=m0;liveModels[1]=m1;liveModels[2]=m2;assert(saveStore());assert(saveProfileMetadata());refreshProfileCache(false);
   ProfileEdit del={};del.boot=bootId;del.revision=profileRevision;del.id=1;del.action=PROFILE_DELETE;del.expectedHash=h0;
   del.keepOtherHistory=true;executeProfile(del);assert(profileResult==2&&store.count==3&&profileRevision==del.revision); // slot history cannot survive renumbering
   del.keepOtherHistory=false;
   {ConditionWindow cw={};cw.profile=2;cw.mean=1;cw.peak=2;recordLong(cw);assert(longStore.hour[2].minutes==1);}
   failProfiles=true;executeProfile(del);failProfiles=false;
   assert(profileResult==7&&store.count==3&&!memcmp(&store.profiles[0],&m0,sizeof(Model))&&!memcmp(&store.profiles[1],&m1,sizeof(Model))&&!memcmp(&store.profiles[2],&m2,sizeof(Model)));
   assert(!strcmp(profileNames[2].name,"Third")&&scaleStore.profiles[2].modelHash==h2&&!memcmp(&liveModels[0],&m0,sizeof(Model))&&!memcmp(&liveModels[1],&m1,sizeof(Model))&&!memcmp(&liveModels[2],&m2,sizeof(Model)));
   assert(saveStore());
   activeProfile=2;del.revision=profileRevision;const uint32_t rev0=profileRevision;
   executeProfile(del);
   assert(profileResult==1&&store.count==2&&profileRevision==rev0+1&&activeProfile==-1);
   assert(!memcmp(&store.profiles[0],&m1,sizeof(Model))&&!memcmp(&store.profiles[1],&m2,sizeof(Model)));
   assert(!memcmp(&liveModels[0],&m1,sizeof(Model))&&!memcmp(&liveModels[1],&m2,sizeof(Model)));
   assert(scaleStore.profiles[1].modelHash==h2&&!strcmp(profileNames[1].name,"Third")&&profileNames[1].hash==h2);
   assert(longStore.hour[2].minutes==0&&longStore.hourCount==0&&conditionCount==0);
   assert(loadStore()&&store.count==2&&!memcmp(&store.profiles[1],&m2,sizeof(Model)));loadProfileMetadata();assert(!strcmp(profileNames[1].name,"Third"));
   {ProfileView v;v=profileView;assert(v.count==2&&v.hashes[1]==h2&&!strcmp(v.names[1],"Third"));}
   del.revision=profileRevision;del.id=1;del.expectedHash=hashBytes(&store.profiles[0],sizeof(Model));executeProfile(del);assert(profileResult==1&&store.count==1&&!memcmp(&store.profiles[0],&m2,sizeof(Model)));
   del.revision=profileRevision;del.expectedHash=hashBytes(&store.profiles[0],sizeof(Model));executeProfile(del);assert(profileResult==2&&store.count==1); // last remaining profile is protected
   memcpy(store.profiles,savedModels,sizeof(savedModels));store.count=n0;memcpy(scaleStore.profiles,savedScales,sizeof(savedScales));memcpy(profileNames,savedNames,sizeof(savedNames));
   for(unsigned i=0;i<store.count;++i)initAdaptiveProfile(i);memset(drift,0,sizeof(drift));activeProfile=-1;assert(saveStore());assert(saveProfileMetadata());refreshProfileCache(false);
   std::cout<<"Delete any profile: middle/first removal renumbers slots, forces history reset, rolls back on failed save and reloads\n";}
  paused=wasPaused;
  std::cout<<"V23 lifecycle paused/identity guards, history failure, model failure, full-library replacement, duplicate/stale rejection, explicit confirmation, partial metadata failure, tail deletion and reload passed\n";
 }
 // Restore original profile count for older history tests; appended slots had no history.
 store.count=2;assert(saveStore());refreshProfileCache();
 std::cout<<"V17 name persistence, stale edits, export, malformed/nonfinite input, token/queue, duplicate/full rejection, scale/model/name write failures, import and reload passed; backup "<<sizeof(ProfileBackup)<<" bytes / "<<BACKUP_TEXT<<" hex chars, cache "<<sizeof(profileCache)<<" bytes, name record "<<sizeof(ProfileNames)<<" bytes\n";
 // V18: bounded, labeled trials; all aggregate metrics count completed trials only.
 {Evaluation e;assert(!e.start(0,4.5,0)&&!e.start(1,NAN,0));assert(e.start(1,4,0));assert(!e.start(2,4,0));
  e.record(0,false);e.record(2,false);e.record(4,true);e.record(100,true);assert(e.finish());
  assert(e.totals[0].trials==1&&e.totals[0].frames==4&&e.totals[0].alarms==2&&e.totals[0].detected==1&&e.rows[0].first==2);
  assert(e.totals[0].bins[0]==1&&e.totals[0].bins[1]==1&&e.totals[0].bins[2]==1&&e.totals[0].bins[8]==1);
  assert(!e.start(2,5,0));assert(e.start(2,4,0));e.record(1,false);e.record(5,true);e.record(6,false);assert(e.finish());
  assert(e.totals[1].latencyHops==1&&e.totals[1].detected==1&&e.totals[1].frames==3);
  assert(e.start(2,4,0));e.record(0,false);e.record(NAN,true);assert(e.aborted==1&&!e.live.label&&e.count==2);
  assert(e.start(2,4,0));assert(!e.finish()&&e.aborted==2);
  assert(e.start(2,4,0));for(unsigned i=0;i<EVAL_HOPS;++i)e.record(0,false);assert(!e.live.label&&e.count==3&&e.rows[2].first==UINT32_MAX);
  for(unsigned i=3;i<EVAL_LIMIT;++i){assert(e.start(1,4,UINT32_MAX));e.record(1,false);assert(e.finish());}assert(!e.start(1,4,0));
  evaluation=e;serveEvaluationCSV();assert(server.status==200&&server.response.size()<4095);std::ofstream("evaluation.csv")<<server.response;
  publish(1,0,30,false,true);serveStatus();assert(server.status==200);std::ofstream("evaluation.json")<<server.response;
  e.invalidate();assert(e.invalidated&&!e.start(1,4,0));evaluation=Evaluation{};
 }
 {const bool oldPaused=paused;alarmActive=false;collecting=false;fitPending=false;paused=false;publish(1,0,30,false,true);
  executeCommand('u');assert(commandResult==2&&!evaluation.live.label);paused=true;mockMillis+=1001;executeCommand('u');assert(commandResult==2);
  publish(1,0,30,false,true);server.args={{"token","wrong"},{"cmd","u"}};serveControl();assert(server.status==403);server.args["token"]=controlToken;serveControl();assert(server.status==202&&pendingCommand=='u');pendingCommand=0;
  executeCommand('u');assert(commandResult==1&&evaluation.live.label==1);float t=store.threshold;executeCommand('+');assert(commandResult==2&&store.threshold==t);executeCommand('p');assert(commandResult==2&&paused);executeCommand('z');assert(commandResult==2);
  for(int i=0;i<N;++i){audio[i]=2048;}processFrame();assert(evaluation.live.frames==1);bool seen=alarmActive;executeCommand('y');assert(commandResult==1&&evaluation.count==1&&evaluation.rows[0].alarms==unsigned(seen));
  endEvidence();publish(1,0,30,false,true);executeCommand('v');assert(commandResult==1);endEvidence();assert(evaluation.aborted==1&&evaluation.count==1);
  executeCommand('+');assert(commandResult==1&&evaluation.invalidated);executeCommand('-');publish(1,0,30,false,true);executeCommand('v');assert(commandResult==2);executeCommand('z');assert(commandResult==1&&!evaluation.count&&!evaluation.invalidated);paused=oldPaused;
 }
  // Direct sensitivity setting: exact tenths, range check, evaluation lock, mailbox and HTTP token.
 {const bool oldPaused=paused;alarmActive=false;collecting=false;fitPending=false;evaluation=Evaluation{};const float oldT=store.threshold;
  executeThreshold(65);assert(commandResult==1&&store.threshold==6.5f);
  recordCondition(0,1,0,false);executeThreshold(65);assert(store.threshold==6.5f&&conditionAcc.count==1); // unchanged value keeps the condition window
  executeThreshold(66);assert(commandResult==1&&store.threshold==6.6f&&!conditionAcc.count); // changed value restarts it
  executeThreshold(19);assert(commandResult==2&&store.threshold==6.6f);executeThreshold(121);assert(commandResult==2&&store.threshold==6.6f);
  executeThreshold(20);assert(commandResult==1&&store.threshold==2.0f);executeThreshold(120);assert(commandResult==1&&store.threshold==12.0f);
  const uint32_t seq=commandSequence;executeThreshold(45);assert(commandSequence==seq+1&&store.threshold==4.5f);
  evaluation.live.label=1;executeThreshold(80);assert(commandResult==2&&store.threshold==4.5f);evaluation=Evaluation{};
  server.args={{"token","wrong"},{"tenths","60"}};pendingCommand=0;serveSensitivity();assert(server.status==403&&!pendingCommand);
  server.args={{"token",controlToken},{"tenths","19"}};serveSensitivity();assert(server.status==400&&!pendingCommand);
  server.args["tenths"]="121";serveSensitivity();assert(server.status==400);server.args["tenths"]="6.5";serveSensitivity();assert(server.status==400);server.args["tenths"]="";serveSensitivity();assert(server.status==400);server.args["tenths"]="-30";serveSensitivity();assert(server.status==400&&!pendingCommand);
  server.args["tenths"]="60";serveSensitivity();assert(server.status==202&&pendingCommand=='t');serveSensitivity();assert(server.status==409);
  assert(!queueCommand('t')); // reserved payload tag
  dispatchPendingCommand();assert(!pendingCommand&&store.threshold==6.0f&&commandResult==1);
  server.args={{"token",controlToken},{"cmd","t"}};serveControl();assert(server.status==400);
  store.threshold=oldT;paused=oldPaused;
  std::cout<<"Direct sensitivity command: exact tenths, bounds, change detection, evaluation lock, mailbox tag and HTTP validation passed\n";}
 std::cout<<"V18 trial aggregation, score bins, first alarm, absent detection, capacity, gap/nonfinite/empty rejection, HTTP token, stale/start gating, active command locks, real frame feed, configuration invalidation and CSV passed; evaluation state "<<sizeof(Evaluation)<<" bytes, snapshot view "<<sizeof(EvalView)<<" bytes\n";
 // V16: persistent completed-observation blocks, partial resume and alternating checkpoints.
 assert(eraseLongHistory());bootId=42;mockMillis=10000;
 ConditionWindow minute={1234,1,0,2,5,-3,0,0,0,4.5f};
 for(int i=0;i<59;++i)recordLong(minute);
 assert(longStore.hourCount==0&&longStore.hour[0].minutes==59&&longStore.day[0].minutes==59&&longDirty);
 longLastAttempt=UINT32_MAX-100;assert(!longCheckpointDue(uint32_t(longLastAttempt+LONG_CHECKPOINT_MS-1)));assert(longCheckpointDue(uint32_t(longLastAttempt+LONG_CHECKPOINT_MS)));
 assert(saveLongHistory()&&longSlot==0&&!longDirty&&longStore.generation==1&&!longCheckpointDue(mockMillis+LONG_CHECKPOINT_MS));
 bootId=43;loadLongHistory();assert(longSlot==0&&!longError&&longStore.hour[0].minutes==59);
 minute.mean=4;minute.peak=7;minute.levelDelta=3;recordLong(minute);
 assert(longStore.hourCount==1&&longStore.hours[0].boot==43&&longStore.hour[0].minutes==0&&longStore.day[0].minutes==60);
 assert(fabsf(longStore.hours[0].mean-(2+2.0f/60))<1e-5f&&longStore.hours[0].peak==7&&fabsf(longStore.hours[0].level+2.9f)<1e-5f);
 assert(saveLongHistory()&&longSlot==1&&longStore.generation==2);
 minute.profile=1;recordLong(minute);assert(longStore.hour[1].minutes==1&&longStore.hour[0].minutes==0);
 failLong=true;assert(!saveLongHistory()&&longDirty&&longError&&longSlot==1&&longStore.generation==2);failLong=false;
 loadLongHistory();assert(longSlot==1&&!longError&&longStore.hourCount==1&&longStore.hour[1].minutes==0);
 mockNvs["trend16b"][0]^=1;loadLongHistory();assert(longSlot==0&&longError&&longStore.hourCount==0&&longStore.hour[0].minutes==59);
 minute.profile=0;recordLong(minute);assert(saveLongHistory()&&longSlot==1&&!longError);
 // Enough completed observations for both rings to wrap. Exercise maximum HTTP response size.
 for(int i=0;i<1440*15;++i){minute.endMs=i;recordLong(minute);}
 assert(longStore.dayCount==LONG_DAYS&&longStore.hourCount==LONG_HOURS&&longStore.day[0].minutes==60);
 assert(longStore.days[longStore.dayHead].endMs==2819&&longStore.hours[longStore.hourHead].endMs==18779);
 assert(saveLongHistory()&&longStore.generation==3);loadLongHistory();assert(!longError&&longStore.dayCount==14&&longStore.hourCount==48);
 serveLongHistory(false);assert(server.status==200);std::ofstream("long.json")<<server.response;
 serveLongHistory(true);assert(server.status==200);std::ofstream("long.csv")<<server.response;
 // A different fitted model invalidates the historical identity in both slots.
 float oldCenter=store.profiles[0].center[0];store.profiles[0].center[0]+=1;loadLongHistory();assert(longError&&longSlot==-1&&longStore.hourCount==0);store.profiles[0].center[0]=oldCenter;
 assert(eraseLongHistory()&&!mockNvs.count("trend16a")&&!mockNvs.count("trend16b"));loadLongHistory();assert(!longError&&!longStore.hourCount);
 resetCondition();for(int i=0;i<CONDITION_FRAMES;++i)recordCondition(0,2,1,false);assert(longStore.hour[0].minutes==1&&longStore.day[0].minutes==1);assert(saveLongHistory());executeCommand('r');assert(commandResult==1&&!mockNvs.count("trend16a")&&!mockNvs.count("trend16b")&&!longStore.hour[0].minutes);
 // Import on first boot interrupts initial training; legacy histories stay empty.
 assert(store.count==0&&collecting);assert(decodeBackup(hex.c_str(),backup));pe={};pe.boot=bootId;pe.revision=profileRevision;pe.backup=backup;executeProfile(pe);assert(profileResult==1&&store.count==1&&!collecting&&loadStore());assert(!longStore.hourCount&&!longStore.dayCount);executeCommand('r');assert(commandResult==1&&store.count==0&&collecting);
 std::cout<<"V17 first-boot restore and profile erase passed\n";
 // Keep the remaining legacy capacity test in its original full-profile state.
 store.count=MAX_PROFILES;collecting=false;
 std::cout<<"V16 aggregation, integrated minute feed, restart partial recovery, per-profile separation, checkpoint interval/wrap, failed checkpoint, corruption fallback, ring wrap, JSON/CSV, model mismatch and erase command passed; blob "<<sizeof(LongStore)<<" bytes\n";
 free(trainingBlock);trainingBlock=nullptr;trainingCapacity=0;failExternal=true;
 assert(!allocateWorkspace(MAX_TRAIN,true));assert(allocateWorkspace(MIN_TRAIN,false));assert(setTrainingGoal(MIN_TRAIN));assert(!setTrainingGoal(DEFAULT_TRAIN));
 executeCommand('0');assert(commandResult==2&&TRAIN==MIN_TRAIN);free(trainingBlock);
 std::cout<<"Capacity limits and simulated SRAM fallback passed\n";
}
