// Real system declarations are deliberately visible before the firmware.
#include <unistd.h>
#include <signal.h>
#include <time.h>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <cassert>
#include <iostream>
// Arduino F is function-like. V29 uses FEATURE_DIM instead of the short F identifier.
#define F(s) (s)
#include "../src/firmware/Internal.h"
#include "../Firmware.h"
static_assert(soundanomaly::FEATURE_DIM==15,"Feature dimensions changed");
static_assert(sizeof(soundanomaly::Snapshot)==2376,"Snapshot size changed");
int main(){
  auto posixAlarm=&::alarm; auto posixRead=&::read; auto cRandom=&::rand;
  assert(posixAlarm&&posixRead&&cRandom);
  soundanomaly::alarmActive=true; assert(soundanomaly::alarmActive);
  soundanomaly::Snapshot s{};s.alarmActive=true;assert(s.alarmActive);
  uint32_t n=42;assert(!soundanomaly::parseU32(nullptr,n)&&n==42);
  assert(!soundanomaly::parseU32("4294967296",n)&&n==42);
  assert(!soundanomaly::parseU32("1x",n)&&n==42);
  assert(soundanomaly::parseU32("4294967295",n)&&n==UINT32_MAX);
  assert(!soundanomaly::allocateWorkspace(-1,false));
  assert(!soundanomaly::allocateWorkspace(soundanomaly::MAX_TRAIN+1,false));
  assert(soundanomaly::workspaceBytes(-1)==0);
  assert(soundanomaly::allocateWorkspace(soundanomaly::MIN_TRAIN,false));
  auto block=soundanomaly::trainingBlock;
  assert(!soundanomaly::allocateWorkspace(soundanomaly::MIN_TRAIN,false)&&block==soundanomaly::trainingBlock);
  free(block);
  std::cout<<"V29 POSIX/C/Arduino coexistence, bounded decimal parsing and single workspace ownership passed\n";
}
