#pragma once
#include "Types.h"
#include <stddef.h>

namespace soundanomaly {
void recurrentForward(const Recurrent &r,const float seq[][FEATURE_DIM],float h[][RH],float y[]);
void recurrentTrainStep(Recurrent &r,const float seq[][FEATURE_DIM],const float target[],float lr);
float recurrentResidual(const Model &m,const float seq[][FEATURE_DIM],const float target[]);
bool recurrentTrainingSequence(const Model &m,int i,int start,float seq[][FEATURE_DIM],float target[]);
void fitRecurrent(Model &m);
float recurrentScoreFor(const Model &m,const float x[],bool quiet,int profile,bool &ready);

} // namespace soundanomaly
