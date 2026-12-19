#pragma once
#include <cstdlib>
#define MALLOC_CAP_SPIRAM 1
#define MALLOC_CAP_8BIT 2
#define MALLOC_CAP_INTERNAL 4
inline bool failExternal=false; inline void*heap_caps_malloc(size_t n,int caps){return failExternal&&(caps&MALLOC_CAP_SPIRAM)?nullptr:malloc(n);}inline size_t heap_caps_get_free_size(int){return 123456;}inline size_t heap_caps_get_largest_free_block(int){return 100000;}
