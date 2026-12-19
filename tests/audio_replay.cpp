// Hardware-free harness: replay little-endian 12-bit ADC codes through firmwareLoop.
// This uses the mock driver, not a bypass around feature extraction or model fitting.
#include "../src/firmware/Internal.h"
#include <fstream>
#include <iostream>
#include <iomanip>
#include <stdexcept>
#include <vector>
using namespace soundanomaly;
struct Cleanup { ~Cleanup(){stopADC();std::free(trainingBlock);} };
static bool readPacket(std::ifstream &in,adc_digi_output_data_t (&packet)[HOP],size_t &n){
  n=0;
  for(;n<HOP;++n){
    unsigned char b[2];in.read(reinterpret_cast<char*>(b),2);
    if(in.gcount()==0){if(in.bad())throw std::runtime_error("Input read error");break;}
    if(in.gcount()!=2)throw std::runtime_error("Truncated ADC sample");
    unsigned value=unsigned(b[0])|(unsigned(b[1])<<8);
    if(value>4095)throw std::runtime_error("ADC sample outside 0..4095");
    packet[n]={};packet[n].type2.data=value;packet[n].type2.channel=ADC_CHANNEL_3;packet[n].type2.unit=ADC_UNIT_1;
  }
  return n!=0;
}
static void feed(adc_digi_output_data_t (&packet)[HOP],size_t n,uint64_t &samples){
  uint64_t before=samples*1000/FS;samples+=n;mockMillis+=uint32_t(samples*1000/FS-before);
  adcMockPacket(packet,n);firmwareLoop();
  if(!reliability.running)throw std::runtime_error("Unexpected acquisition failure in replay");
}
int main(int argc,char **argv){
  if(argc!=4){std::cerr<<"Usage: audio_replay TRAIN.adc MONITOR.adc OUTPUT.csv\n";return 2;}
  try{
    std::ifstream train(argv[1],std::ios::binary),monitor(argv[2],std::ios::binary);
    if(!train||!monitor)throw std::runtime_error("Cannot open input");
    firmwareSetup();Cleanup cleanup;executeCommand('1');
    adc_digi_output_data_t packet[HOP]{};size_t n=0;uint64_t trainedSamples=0;
    while(!fitPending&&readPacket(train,packet,n))feed(packet,n,trainedSamples);
    if(!fitPending)throw std::runtime_error("Training input too short or too many rejected frames; need 1200 accepted windows (~38.4 seconds)");
    firmwareLoop(); // performs fit, save, and ADC restart
    if(collecting||fitPending||store.count!=1||modelSaveError)throw std::runtime_error("Fit or save failed");
    executeCommand('p'); // freeze adaptation for repeatable comparison
    std::ofstream out(argv[3]);if(!out)throw std::runtime_error("Cannot open output");
    out<<"sample_end,time_ms,frame_processed,valid,clip,alarm,score,threshold,profile,pattern_ready,pattern_kind,harmonic_ready,fundamental_hz,rms\n";
    out<<std::setprecision(9);
    uint64_t samples=0,frames=0,validFrames=0,alarmFrames=0,clipped=0;
    while(readPacket(monitor,packet,n)){
      auto before=perf.count;feed(packet,n,samples);bool processed=perf.count!=before;
      Snapshot s{};copySnapshot(s);frames+=processed;validFrames+=processed&&s.valid;alarmFrames+=processed&&s.valid&&s.alarmActive;clipped+=processed&&s.clip;
      // A packet without a new frame never repeats a previously valid observation.
      out<<samples<<','<<samples*1000/FS<<','<<processed<<','<<(processed&&s.valid)<<','<<(processed&&s.clip)<<','<<(processed&&s.valid&&s.alarmActive)<<',';
      if(processed&&s.valid){out<<s.score;}out<<','<<s.threshold<<',';
      if(processed&&s.valid){out<<s.profile+1;}out<<','<<(processed&&s.valid&&s.pattern.ready)<<',';
      if(processed&&s.valid&&s.pattern.ready){out<<unsigned(s.pattern.kind);}out<<','<<(processed&&s.valid&&s.harmonic.ready)<<',';
      if(processed&&s.valid&&s.harmonic.ready){out<<s.harmonic.fundamentalHz;}out<<',';
      if(processed){out<<s.adcRms;}out<<'\n';
    }
    if(!frames||!out)throw std::runtime_error("No complete monitoring frame or output write failed");
    std::cout<<"Training samples consumed: "<<trainedSamples<<"; accepted windows: "<<learned<<"; quiet training windows: "<<quietTraining<<'\n';
    std::cout<<"Monitoring samples: "<<samples<<"; frames: "<<frames<<"; valid: "<<validFrames<<"; alarm frames: "<<alarmFrames<<"; clipped: "<<clipped<<'\n';
    std::cout<<"Replay uses mock timing/storage; no hardware latency or classification accuracy claim.\n";
    return 0;
  }catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
}
