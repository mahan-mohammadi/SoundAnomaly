#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <string>
#include <algorithm>
#define PROGMEM
#define IRAM_ATTR
using String=std::string;
inline uint32_t mockMillis=0;
inline uint32_t millis(){return mockMillis;}
inline uint32_t micros(){return mockMillis*1000;}
inline void delay(unsigned x){mockMillis+=x;}
struct SerialMock {void begin(int){} void println(const char*){} void printf(const char*,...) __attribute__((format(printf,2,3))) {} int available(){return 0;} int read(){return 0;}};
inline SerialMock Serial;
