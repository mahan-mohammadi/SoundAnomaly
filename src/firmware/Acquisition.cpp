#include "State.h"
#include "FrameProcessing.h"
#include "Snapshot.h"
#include "EventArchive.h"
#include "Acquisition.h"

namespace soundanomaly {

Reliability reliability;

volatile uint32_t adcOverflows=0; static uint32_t handledOverflows=0;
static adc_continuous_handle_t adc=nullptr;
static bool adcStarted=false;
alignas(4) static uint8_t dmaData[1024];

// Driver failures leave the handle owned by this task until teardown succeeds.
static void adcFault(AdcFaultStage stage, esp_err_t err) {
  reliability.fault(stage,err,millis());
  Serial.printf("# ADC fault stage %u: %s (%d)\n",unsigned(stage),esp_err_to_name(err),int(err));
}
// ISR only counts pool-full notifications; no logging, allocation or blocking.
static bool IRAM_ATTR onADCOverflow(adc_continuous_handle_t, const adc_continuous_evt_data_t*, void*) {
  ++adcOverflows; return false;
}
static bool releaseADC() {
  reliability.running=false;
  if(!adc)return true;
  if(adcStarted){const esp_err_t err=adc_continuous_stop(adc);if(err!=ESP_OK){adcFault(ADC_STOP,err);return false;}adcStarted=false;}
  const esp_err_t err=adc_continuous_deinit(adc);
  if(err!=ESP_OK){adcFault(ADC_DEINIT,err);return false;}
  adc=nullptr;return true;
}
void stopADC() {
  filled=0;endEvidence();
  if(!releaseADC())reliability.schedule(millis());
}
bool startADC() {
  if(!releaseADC()){reliability.schedule(millis());return false;}
  adc_continuous_handle_cfg_t handleCfg={};handleCfg.max_store_buf_size=32768;handleCfg.conv_frame_size=512;
  esp_err_t err=adc_continuous_new_handle(&handleCfg,&adc);AdcFaultStage stage=ADC_ALLOC;
  if(err==ESP_OK){
    adc_digi_pattern_config_t pattern={};pattern.atten=ADC_ATTEN_DB_12;pattern.channel=ADC_CHANNEL_3;pattern.unit=ADC_UNIT_1;pattern.bit_width=SOC_ADC_DIGI_MAX_BITWIDTH;
    adc_continuous_config_t cfg={};cfg.sample_freq_hz=FS;cfg.conv_mode=ADC_CONV_SINGLE_UNIT_1;cfg.format=ADC_DIGI_OUTPUT_FORMAT_TYPE2;cfg.pattern_num=1;cfg.adc_pattern=&pattern;
    stage=ADC_CONFIG;err=adc_continuous_config(adc,&cfg);
    if(err==ESP_OK){adc_continuous_evt_cbs_t cb={};cb.on_pool_ovf=onADCOverflow;stage=ADC_CALLBACK;err=adc_continuous_register_event_callbacks(adc,&cb,nullptr);}
    if(err==ESP_OK){handledOverflows=adcOverflows;stage=ADC_START;err=adc_continuous_start(adc);}
  }
  if(err==ESP_OK){adcStarted=true;reliability.started();return true;}
  adcFault(stage,err);releaseADC();reliability.schedule(millis());return false;
}
void recoverADC(AdcFaultStage stage,esp_err_t err){
  adcFault(stage,err);Reliability::bump(reliability.recoveryRequests);stopADC();reliability.schedule(millis());publish(0,0,0,false,false);
}


// Poll one bounded driver packet and deliver complete overlapping frames.
void pollAudio() {
  if(adcOverflows!=handledOverflows) {
    ++dropped;recoverADC(ADC_OVERFLOW,ESP_OK);return;
  }
  uint32_t bytes=0;
  esp_err_t err=adc_continuous_read(adc,dmaData,sizeof(dmaData),&bytes,100);
  if(adcOverflows!=handledOverflows) {
    ++dropped;recoverADC(ADC_OVERFLOW,ESP_OK);return;
  }
  if(err==ESP_ERR_TIMEOUT || (err==ESP_OK && bytes==0)) {
    ++readTimeouts;Reliability::bump(reliability.timeoutStreak);
    if(reliability.timeoutStreak>=ADC_TIMEOUT_LIMIT){recoverADC(ADC_TIMEOUT,err);return;}
    filled=0;endEvidence();publish(0,0,0,false,false);return;
  }
  if(err!=ESP_OK) {++dropped;recoverADC(ADC_READ,err);return;}
  if(bytes>sizeof(dmaData)||bytes%SOC_ADC_DIGI_RESULT_BYTES){++dropped;recoverADC(ADC_PACKET,ESP_OK);return;}
  reliability.timeoutStreak=0;
  for(uint32_t i=0;i+SOC_ADC_DIGI_RESULT_BYTES<=bytes;i+=SOC_ADC_DIGI_RESULT_BYTES) {
    if(adcOverflows!=handledOverflows) {++dropped;recoverADC(ADC_OVERFLOW,ESP_OK);return;}
    static_assert(sizeof(adc_digi_output_data_t)==SOC_ADC_DIGI_RESULT_BYTES,"Unexpected ADC result layout");
    adc_digi_output_data_t sample{};
    memcpy(&sample,dmaData+i,sizeof(sample)); // avoid typed aliasing of a byte buffer
    if(sample.type2.channel!=ADC_CHANNEL_3 || sample.type2.unit!=ADC_UNIT_1) {
      ++dropped;recoverADC(ADC_PACKET,ESP_OK);return;
    }
    audio[filled++]=sample.type2.data*(4095.0f/((1u<<SOC_ADC_DIGI_MAX_BITWIDTH)-1));
    if(filled==N) {
      processFrame(); memmove(audio,audio+HOP,(N-HOP)*sizeof(float));filled=N-HOP;
      if(fitPending) break;
    }
  }
}

} // namespace soundanomaly
