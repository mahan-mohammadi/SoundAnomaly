#include "State.h"
#include "ModelStorage.h"
#include "../../LongHistory.h"

namespace soundanomaly {
LongStore longStore={};
bool longDirty=false,longError=false;
int longSlot=-1;
uint32_t longLastAttempt=0;

void clearLongRAM(){
  portENTER_CRITICAL(&snapshotMux);longStore=LongStore{};longDirty=false;longError=false;longSlot=-1;portEXIT_CRITICAL(&snapshotMux);
  longLastAttempt=millis();
}
bool eraseLongHistory(){
  clearLongRAM();Preferences p;bool ok=p.begin("sound-v8",false,"sounddata");
  if(ok){bool a=!p.isKey("trend16a")||p.remove("trend16a");bool b=!p.isKey("trend16b")||p.remove("trend16b");ok=a&&b;p.end();}
  portENTER_CRITICAL(&snapshotMux);longError=!ok;portEXIT_CRITICAL(&snapshotMux);return ok;
}
void addLongBlock(LongAccum &a,LongRecord *rows,uint32_t &head,uint32_t &count,int cap,int goal,const ConditionWindow &w){
  a.sum+=w.mean;a.peak=fmaxf(a.peak,w.peak);a.levelSum+=w.levelDelta;
  if(++a.minutes!=uint32_t(goal))return;
  rows[head]={bootId,w.endMs,w.profile,a.sum/goal,a.peak,a.levelSum/goal};head=(head+1)%cap;if(count<uint32_t(cap))++count;a=LongAccum{};
}
void recordLong(const ConditionWindow &w){
  if(w.profile<0||w.profile>=int(store.count))return;
  const uint32_t hash=hashBytes(&store.profiles[w.profile],sizeof(Model));
  portENTER_CRITICAL(&snapshotMux);
  longStore.modelHash[w.profile]=hash;
  addLongBlock(longStore.hour[w.profile],longStore.hours,longStore.hourHead,longStore.hourCount,LONG_HOURS,60,w);
  addLongBlock(longStore.day[w.profile],longStore.days,longStore.dayHead,longStore.dayCount,LONG_DAYS,1440,w);
  longDirty=true;portEXIT_CRITICAL(&snapshotMux);
}
bool validLongAccum(const LongAccum &a,uint32_t goal){
  return a.minutes<goal&&std::isfinite(a.sum)&&a.sum>=0&&a.sum<=100.01f*a.minutes&&std::isfinite(a.peak)&&a.peak>=0&&a.peak<=100&&std::isfinite(a.levelSum)&&fabsf(a.levelSum)<=120.01f*a.minutes;
}
bool validLongRecord(const LongRecord &r,const LongStore &s){
  return r.profile>=0&&r.profile<int(store.count)&&s.modelHash[r.profile]==hashBytes(&store.profiles[r.profile],sizeof(Model))&&std::isfinite(r.mean)&&r.mean>=0&&r.mean<=100.01f&&std::isfinite(r.peak)&&r.peak>=0&&r.peak<=100&&std::isfinite(r.level)&&fabsf(r.level)<=120.01f;
}
bool validLong(const LongStore &s){
  if(s.magic!=LONG_MAGIC||s.checksum!=hashBytes(&s,offsetof(LongStore,checksum))||s.hourHead>=LONG_HOURS||s.hourCount>LONG_HOURS||s.dayHead>=LONG_DAYS||s.dayCount>LONG_DAYS)return false;
  for(int i=0;i<MAX_PROFILES;++i){
    if(!validLongAccum(s.hour[i],60)||!validLongAccum(s.day[i],1440))return false;
    if(s.modelHash[i]||s.hour[i].minutes||s.day[i].minutes){if(i>=int(store.count)||s.modelHash[i]!=hashBytes(&store.profiles[i],sizeof(Model)))return false;}
  }
  for(uint32_t i=0;i<s.hourCount;++i)if(!validLongRecord(s.hours[(s.hourHead+LONG_HOURS-s.hourCount+i)%LONG_HOURS],s))return false;
  for(uint32_t i=0;i<s.dayCount;++i)if(!validLongRecord(s.days[(s.dayHead+LONG_DAYS-s.dayCount+i)%LONG_DAYS],s))return false;
  return true;
}
bool readLongSlot(Preferences &p,const char *key,LongStore &out){return p.getBytesLength(key)==sizeof(out)&&p.getBytes(key,&out,sizeof(out))==sizeof(out)&&validLong(out);}
void loadLongHistory(){
  clearLongRAM();Preferences p;if(!p.begin("sound-v8",true,"sounddata")){longError=true;return;}
  LongStore a={},b={};bool existsA=p.isKey("trend16a"),existsB=p.isKey("trend16b");
  bool va=existsA&&readLongSlot(p,"trend16a",a),vb=existsB&&readLongSlot(p,"trend16b",b);p.end();
  if(va&&(!vb||int32_t(a.generation-b.generation)>0)){longStore=a;longSlot=0;}
  else if(vb){longStore=b;longSlot=1;}
  longError=(existsA&&!va)||(existsB&&!vb);
}
bool longCheckpointDue(uint32_t now){return longDirty&&uint32_t(now-longLastAttempt)>=LONG_CHECKPOINT_MS;}
bool saveLongHistory(){
  longLastAttempt=millis();if(!longDirty&&!longError)return true;
  // Don't persist observations of a fitted model whose save failed.
  if(modelSaveError){portENTER_CRITICAL(&snapshotMux);longError=true;portEXIT_CRITICAL(&snapshotMux);return false;}
  LongStore candidate=longStore;candidate.magic=LONG_MAGIC;++candidate.generation;candidate.checksum=hashBytes(&candidate,offsetof(LongStore,checksum));
  const int slot=longSlot==0?1:0;const char *key=slot?"trend16b":"trend16a";
  Preferences p;bool ok=p.begin("sound-v8",false,"sounddata");
  if(ok){ok=p.putBytes(key,&candidate,sizeof(candidate))==sizeof(candidate);LongStore verify={};if(ok)ok=readLongSlot(p,key,verify)&&memcmp(&verify,&candidate,sizeof(candidate))==0;p.end();}
  portENTER_CRITICAL(&snapshotMux);if(ok){longStore.generation=candidate.generation;longSlot=slot;longDirty=false;}longError=!ok;portEXIT_CRITICAL(&snapshotMux);return ok;
}

// Checkpoint the unaffected profiles before changing the fitted model.
// A power cut before the model write is safe; after it only the sanitized slot remains.
bool migrateLongHistory(int profile){
  if(profile<0||profile>=int(store.count)||modelSaveError)return false;
  LongStore candidate=longStore;
  removeProfileRows(candidate.hours,candidate.hourHead,candidate.hourCount,LONG_HOURS,profile);
  removeProfileRows(candidate.days,candidate.dayHead,candidate.dayCount,LONG_DAYS,profile);
  candidate.hour[profile]=LongAccum{};candidate.day[profile]=LongAccum{};candidate.modelHash[profile]=0;
  candidate.magic=LONG_MAGIC;++candidate.generation;candidate.checksum=hashBytes(&candidate,offsetof(LongStore,checksum));
  const int slot=longSlot==0?1:0;const char *key=slot?"trend16b":"trend16a",*other=slot?"trend16a":"trend16b";
  Preferences p;bool verified=false,clean=false;
  if(validLong(candidate)&&p.begin("sound-v8",false,"sounddata")){
    verified=p.putBytes(key,&candidate,sizeof(candidate))==sizeof(candidate);
    LongStore check={};if(verified)verified=readLongSlot(p,key,check)&&memcmp(&check,&candidate,sizeof(candidate))==0;
    if(verified)clean=!p.isKey(other)||p.remove(other);
    p.end();
  }
  longLastAttempt=millis();
  portENTER_CRITICAL(&snapshotMux);
  if(verified){longStore=candidate;longSlot=slot;longDirty=false;}
  longError=!verified||!clean;portEXIT_CRITICAL(&snapshotMux);
  return verified&&clean;
}

} // namespace soundanomaly
