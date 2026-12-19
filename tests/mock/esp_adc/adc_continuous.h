#pragma once
#include <cstdint>
using esp_err_t=int;
constexpr int ESP_OK=0,ESP_ERR_TIMEOUT=1,ADC_ATTEN_DB_12=12,ADC_CHANNEL_3=3,ADC_UNIT_1=0,ADC_CONV_SINGLE_UNIT_1=1,ADC_DIGI_OUTPUT_FORMAT_TYPE2=2;
using adc_continuous_handle_t=void*;
struct adc_continuous_evt_data_t{};
struct adc_continuous_handle_cfg_t{int max_store_buf_size,conv_frame_size;};
struct adc_digi_pattern_config_t{int atten,channel,unit,bit_width;};
struct adc_continuous_config_t{int sample_freq_hz,conv_mode,format,pattern_num;adc_digi_pattern_config_t*adc_pattern;};
struct adc_continuous_evt_cbs_t{bool(*on_pool_ovf)(adc_continuous_handle_t,const adc_continuous_evt_data_t*,void*);};
struct adc_digi_output_data_t{struct{unsigned data:12,channel:4,unit:1;}type2;};
inline const char*esp_err_to_name(int){return "mock";}
// Fault injection, with lifecycle checks in the mock driver.
#include <cassert>
#include <cstring>
#include <algorithm>
inline int adcMockFault=0,adcMockRead=ESP_ERR_TIMEOUT;
inline uint32_t adcMockBytes=0;
inline uint8_t adcMockData[1024]={};
inline void adcMockPacket(const adc_digi_output_data_t* samples,size_t n){
  assert(n<=sizeof(adcMockData)/sizeof(*samples));
  adcMockBytes=uint32_t(n*sizeof(*samples));
  memcpy(adcMockData,samples,adcMockBytes);adcMockRead=ESP_OK;
}
inline bool adcMockAllocated=false,adcMockRunning=false;
inline unsigned adcMockReadCalls=0;
inline int adc_continuous_new_handle(adc_continuous_handle_cfg_t*,adc_continuous_handle_t*h){assert(!adcMockAllocated);if(adcMockFault==1)return 91;*h=(void*)1;adcMockAllocated=true;return 0;}
inline int adc_continuous_config(adc_continuous_handle_t,adc_continuous_config_t*){assert(adcMockAllocated&&!adcMockRunning);return adcMockFault==2?92:0;}
inline int adc_continuous_register_event_callbacks(adc_continuous_handle_t,adc_continuous_evt_cbs_t*,void*){assert(adcMockAllocated&&!adcMockRunning);return adcMockFault==3?93:0;}
inline int adc_continuous_start(adc_continuous_handle_t){assert(adcMockAllocated&&!adcMockRunning);if(adcMockFault==4)return 94;adcMockRunning=true;return 0;}
inline int adc_continuous_stop(adc_continuous_handle_t){assert(adcMockAllocated&&adcMockRunning);if(adcMockFault==5)return 95;adcMockRunning=false;return 0;}
inline int adc_continuous_deinit(adc_continuous_handle_t){assert(adcMockAllocated&&!adcMockRunning);if(adcMockFault==6)return 96;adcMockAllocated=false;return 0;}
inline int adc_continuous_read(adc_continuous_handle_t,uint8_t* data,size_t cap,uint32_t*bytes,int){assert(adcMockAllocated&&adcMockRunning);++adcMockReadCalls;*bytes=adcMockBytes;if(adcMockRead==ESP_OK)memcpy(data,adcMockData,std::min(cap,std::min(size_t(adcMockBytes),sizeof(adcMockData))));return adcMockRead;}
