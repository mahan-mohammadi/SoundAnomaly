#pragma once
#include "src/firmware/Types.h"
#include <stddef.h>
#include <Preferences.h>

namespace soundanomaly {
// Persistent observation history declarations; storage implementation is LongHistory.cpp.
// Observation time, not UTC/calendar time. All mutators run on the audio task.
constexpr int LONG_HOURS=48, LONG_DAYS=14;
constexpr uint32_t LONG_CHECKPOINT_MS=900000, LONG_MAGIC=0x4c481601;
struct LongRecord { uint32_t boot, endMs; int profile; float mean, peak, level; };
struct LongAccum { uint32_t minutes; float sum, peak, levelSum; };
struct LongStore {
  uint32_t magic,generation,modelHash[MAX_PROFILES];
  LongAccum hour[MAX_PROFILES],day[MAX_PROFILES];
  uint32_t hourHead,hourCount,dayHead,dayCount;
  LongRecord hours[LONG_HOURS],days[LONG_DAYS];
  uint32_t checksum;
};
extern LongStore longStore;
extern bool longDirty,longError;
extern int longSlot;
extern uint32_t longLastAttempt;
void clearLongRAM();
bool eraseLongHistory();
void addLongBlock(LongAccum &a,LongRecord *rows,uint32_t &head,uint32_t &count,int cap,int goal,const ConditionWindow &w);
void recordLong(const ConditionWindow &w);
bool validLongAccum(const LongAccum &a,uint32_t goal);
bool validLongRecord(const LongRecord &r,const LongStore &s);
bool validLong(const LongStore &s);
bool readLongSlot(Preferences &p,const char *key,LongStore &out);
void loadLongHistory();
bool longCheckpointDue(uint32_t now);
bool saveLongHistory();
bool migrateLongHistory(int profile);
// Stable in-place ring compaction, preserving chronological order across wraparound.
template<class Row,class Index>
inline void removeProfileRows(Row *rows,Index &head,Index &count,int cap,int profile){
  const int start=(int(head)+cap-int(count))%cap;int kept=0;
  for(int j=0;j<int(count);++j){const Row r=rows[(start+j)%cap];if(r.profile!=profile)rows[(start+kept++)%cap]=r;}
  for(int j=kept;j<int(count);++j)rows[(start+j)%cap]=Row{};
  head=(start+kept)%cap;count=kept;
}

static_assert(sizeof(LongStore)==1660 && offsetof(LongStore,checksum)==1656,"Long-history storage ABI changed");

} // namespace soundanomaly
