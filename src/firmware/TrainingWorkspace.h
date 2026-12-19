#pragma once
#include "Types.h"
#include <stddef.h>

namespace soundanomaly {
size_t workspaceBytes(int n);
bool allocateWorkspace(int n, bool external);
bool setTrainingGoal(int goal);
int commandGoal(int c);
bool finiteFeatures(const float x[],float rms);
void beginCollection();
void resetStore();
extern void *trainingBlock;

} // namespace soundanomaly
