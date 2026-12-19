#pragma once
#include "Types.h"
#include <stddef.h>

namespace soundanomaly {
float fingerprintDistance(const float a[],const float b[]);
void refreshSeparation();
bool validLabel(const char *label);
void accumulateFingerprint(const float x[]);
int classifyFingerprint();
uint32_t archiveChecksum();
bool saveArchive();
bool loadArchive();
void finishEvent(bool interrupted);
void endEvidence();

} // namespace soundanomaly
