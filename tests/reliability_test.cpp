#include "../src/firmware/Internal.h"
void setup();
void loop();
#include <cassert>
#include <iostream>
using namespace soundanomaly; // Test-only convenience; production headers never import it.
int main(){
 setup();assert(reliability.running&&reliability.starts==1&&adcMockRunning);
 // No acquisition read while retry is pending. Recover after 3 consecutive timeouts.
 loop();loop();assert(reliability.running&&reliability.timeoutStreak==2);loop();
 assert(!reliability.running&&reliability.retryPending&&reliability.lastStage==ADC_TIMEOUT&&!adcMockAllocated&&!snapshot.valid);
 auto reads=adcMockReadCalls;auto starts=reliability.starts;loop();assert(adcMockReadCalls==reads&&reliability.starts==starts);
 mockMillis=reliability.retryAt+ADC_RETRY_MS;loop();assert(reliability.running&&reliability.starts==starts+1&&reliability.timeoutStreak==0&&adcMockReadCalls==reads);
 // Failure at each initialization stage; cleanup then retry, no invalid read.
 for(int stage=1;stage<=4;++stage){stopADC();adcMockFault=stage;assert(!startADC());assert(!adcMockAllocated&&!reliability.running&&reliability.lastStage==stage);reads=adcMockReadCalls;mockMillis=reliability.retryAt+ADC_RETRY_MS;loop();assert(adcMockReadCalls==reads&&!adcMockAllocated);adcMockFault=0;mockMillis=reliability.retryAt+ADC_RETRY_MS;loop();assert(reliability.running&&adcMockAllocated);}
 // Failed stop retains ownership; failed deinit retains stopped handle; no double allocation.
 for(int stage=5;stage<=6;++stage){adcMockFault=stage;recoverADC(ADC_OVERFLOW,ESP_OK);assert(!reliability.running&&adcMockAllocated&&reliability.lastStage==stage);assert(adcMockRunning==(stage==5));reads=adcMockReadCalls;mockMillis=reliability.retryAt+ADC_RETRY_MS;loop();assert(adcMockAllocated&&adcMockReadCalls==reads&&!reliability.running);adcMockFault=0;mockMillis=reliability.retryAt+ADC_RETRY_MS;loop();assert(reliability.running&&adcMockRunning);}
 adcMockRead=98;loop();assert(reliability.lastStage==ADC_READ&&!reliability.running);mockMillis=reliability.retryAt+ADC_RETRY_MS;loop();
 adcMockRead=ESP_OK;adcMockBytes=3;loop();assert(reliability.lastStage==ADC_PACKET&&!reliability.running);mockMillis=reliability.retryAt+ADC_RETRY_MS;loop();
 ++adcOverflows;loop();assert(reliability.lastStage==ADC_OVERFLOW&&!reliability.running);mockMillis=reliability.retryAt+ADC_RETRY_MS;loop();
 // Valid packets, partial frame, and explicit bad channel/unit recovery.
 adc_digi_output_data_t packet[HOP]{};for(auto &x:packet){x.type2.data=2048;x.type2.channel=ADC_CHANNEL_3;x.type2.unit=ADC_UNIT_1;}
 adcMockPacket(packet,HOP);auto count=perf.count;loop();assert(filled==HOP&&perf.count==count);loop();assert(perf.count==count+1&&filled==HOP);
 packet[0].type2.channel=2;adcMockPacket(packet,HOP);loop();assert(!reliability.running&&reliability.lastStage==ADC_PACKET&&filled==0);
 mockMillis=reliability.retryAt+ADC_RETRY_MS;loop();packet[0].type2.channel=ADC_CHANNEL_3;packet[0].type2.unit=1;adcMockPacket(packet,HOP);loop();assert(!reliability.running&&reliability.lastStage==ADC_PACKET&&filled==0);
 Reliability r;r.schedule(UINT32_MAX-100);assert(!r.due(898)&&r.due(899));r.heap(100,50);r.heap(110,40);assert(r.minInternal==100&&r.minLargest==40);r.failures=UINT32_MAX;r.fault(ADC_READ,7,10);assert(r.failures==UINT32_MAX);
 publish(0,0,0,false,false);serveStatus();assert(server.status==200&&server.response.find("\"reliability\"")!=std::string::npos);assert(snapshot.reliability.loopStack==4096&&snapshot.resetReason==1);
 stopADC();free(trainingBlock);std::cout<<"V20 injected ADC initialization, teardown, repeated timeout, read, malformed packet, overflow, retry pacing/wrap, handle ownership, invalid telemetry, low-water marks and reset reason passed\n";
}
