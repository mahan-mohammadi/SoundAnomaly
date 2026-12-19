#pragma once
#include "Types.h"
#include <stddef.h>

namespace soundanomaly {
void normalize(const Model &model,const float x[],float z[],bool quiet);
void forward(const Model &model,const float z[],float h[],float y[]);
float errorFor(const Model &model,const float z[]);
void trainStep(Model &model,const float z[],float lr);
float anchorMean(const Model &m,const Model &base);
float weightMovement(const Model &m,const Model &base);
void initAdaptiveProfile(int i);
bool candidateSafe(const Model &m,const Model &base);
bool onlineUpdate(int i,const float z[]);
void rollbackAdaptive();
float guardedScore(int i,const float x[],bool quiet,float &ae,float &baseline,float &working);
int adaptationGate(bool userPaused,bool locked,bool driftAvailable,float driftScore,bool eligible,int &safeFrames);

} // namespace soundanomaly
