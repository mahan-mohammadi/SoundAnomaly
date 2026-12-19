#pragma once
#include "Types.h"
#include <stddef.h>

namespace soundanomaly {
uint32_t checksumStore();
uint32_t hashBytes(const void *data,size_t len);
void resetScales();
bool saveScales();
void loadScales();
bool saveStore();
bool validModel(const Model &m);
bool loadStore();

} // namespace soundanomaly
