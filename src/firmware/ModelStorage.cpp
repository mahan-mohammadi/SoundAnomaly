#include "State.h"
#include "ModelStorage.h"
#include "AdaptiveModel.h"

namespace soundanomaly {

Store store; // immutable fitted baseline; only this model is saved to NVS.
ScaleStore scaleStore={};

uint32_t checksumStore() {
  const uint8_t *p=reinterpret_cast<const uint8_t*>(&store);
  uint32_t h=2166136261u;
  for(size_t i=0;i<offsetof(Store,checksum);++i) { h^=p[i]; h*=16777619u; }
  return h;
}
uint32_t hashBytes(const void *data,size_t len) {
  const uint8_t *p=static_cast<const uint8_t*>(data);uint32_t h=2166136261u;
  for(size_t i=0;i<len;++i){h^=p[i];h*=16777619u;}return h;
}
void resetScales(){memset(scaleState,0,sizeof(scaleState));scaleSkip=0;}
bool saveScales(){
  scaleStore.magic=SCALE_MAGIC;scaleStore.checksum=hashBytes(&scaleStore,offsetof(ScaleStore,checksum));
  Preferences p;if(!p.begin("sound-v8",false,"sounddata")){scaleSaveError=true;return false;}
  bool ok=p.putBytes("scales12",&scaleStore,sizeof(scaleStore))==sizeof(scaleStore);p.end();scaleSaveError=!ok;return ok;
}
void loadScales(){
  memset(&scaleStore,0,sizeof(scaleStore));resetScales();scaleSaveError=false;
  Preferences p;if(!p.begin("sound-v8",true,"sounddata")){scaleSaveError=true;return;}
  if(!p.isKey("scales12")){p.end();return;} // older firmware: advisory unavailable until retraining
  bool ok=p.getBytesLength("scales12")==sizeof(scaleStore)&&p.getBytes("scales12",&scaleStore,sizeof(scaleStore))==sizeof(scaleStore);p.end();
  if(!ok||scaleStore.magic!=SCALE_MAGIC||scaleStore.checksum!=hashBytes(&scaleStore,offsetof(ScaleStore,checksum))){memset(&scaleStore,0,sizeof(scaleStore));scaleSaveError=true;return;}
  for(int i=0;i<MAX_PROFILES;++i){
    ScaleProfile &sp=scaleStore.profiles[i];
    if(i>=int(store.count)||sp.modelHash!=hashBytes(&store.profiles[i],sizeof(Model))){memset(&sp,0,sizeof(sp));continue;}
    for(ScaleModel &m:sp.scales){
      bool valid=m.enabled<=1;
      if(m.enabled){valid=valid&&m.fitBlocks>=SCALE_MIN_BLOCKS&&m.calBlocks>=SCALE_MIN_BLOCKS&&std::isfinite(m.limit)&&m.limit>=4.5f;
        for(int j=0;j<FEATURE_DIM;++j)valid=valid&&std::isfinite(m.center[j])&&std::isfinite(m.spread[j])&&m.spread[j]>=0.25f;}
      if(!valid){memset(&m,0,sizeof(m));scaleSaveError=true;}
    }
  }
}
bool saveStore() {
  store.checksum=checksumStore();
  Preferences prefs;
  if(!prefs.begin("sound-v8",false,"sounddata")) {modelSaveError=true;return false;}
  bool ok=prefs.putBytes("profiles",&store,sizeof(store))==sizeof(store);
  prefs.end(); modelSaveError=!ok; return ok&&saveScales();
}
bool validModel(const Model &m) {
    if(!std::isfinite(m.errorCenter)||!std::isfinite(m.errorScale)||m.errorScale<0.15f) return false;
    for(int j=0;j<FEATURE_DIM;++j) if(!std::isfinite(m.center[j])||!std::isfinite(m.scale[j])||m.scale[j]<=0) return false;
    for(int k=0;k<H;++k) {
      if(!std::isfinite(m.b1[k])) return false;
      for(int j=0;j<FEATURE_DIM;++j) if(!std::isfinite(m.w1[k][j])||!std::isfinite(m.w2[j][k])) return false;
    }
    for(int j=0;j<FEATURE_DIM;++j) if(!std::isfinite(m.b2[j])) return false;
    for(int a=0;a<ANCHORS;++a) for(int j=0;j<FEATURE_DIM;++j) if(!std::isfinite(m.anchor[a][j])) return false;
    const Predictor &p=m.pred;
    if(p.valid>1 || !std::isfinite(p.errorCenter)||!std::isfinite(p.errorScale)||p.errorScale<0.6f ||
       !std::isfinite(m.calibration)||m.calibration<1||m.calibration>30) return false;
    for(int j=0;j<FEATURE_DIM;++j) if(!std::isfinite(p.bias[j])||!std::isfinite(p.a[j])||!std::isfinite(p.b[j])||
       !std::isfinite(p.residualScale[j])||p.residualScale[j]<0.5f) return false;
    const Recurrent &r=m.rnn;
    if(r.valid>1 || !std::isfinite(r.errorCenter)||!std::isfinite(r.errorScale)||r.errorScale<0.25f) return false;
    for(int k=0;k<RH;++k) {
      if(!std::isfinite(r.bh[k])) return false;
      for(int j=0;j<FEATURE_DIM;++j) if(!std::isfinite(r.wx[k][j])||!std::isfinite(r.wy[j][k])) return false;
      for(int l=0;l<RH;++l) if(!std::isfinite(r.wh[k][l])) return false;
    }
    for(int j=0;j<FEATURE_DIM;++j) if(!std::isfinite(r.by[j])||!std::isfinite(m.driftBase[j])) return false;
    for(const Temporal &t:m.time) {
      if(t.valid>1 || !std::isfinite(t.errorCenter) || !std::isfinite(t.errorScale) || t.errorScale<TEMP_FLOOR) return false;
      for(int j=0;j<FEATURE_DIM;++j) if(!std::isfinite(t.center[j])||!std::isfinite(t.scale[j])||t.scale[j]<=0) return false;
    }
  return true;
}
bool loadStore() {
  Preferences prefs;
  if(!prefs.begin("sound-v8",true,"sounddata")) return false;
  modelSaveError=prefs.isKey("profiles"); // retained until successful validation or save
  bool ok=prefs.getBytesLength("profiles")==sizeof(store) &&
          prefs.getBytes("profiles",&store,sizeof(store))==sizeof(store);
  prefs.end();
  if(!ok || store.magic!=MAGIC || store.checksum!=checksumStore() ||
      store.count<1 || store.count>MAX_PROFILES || !std::isfinite(store.threshold) ||
      store.threshold<2 || store.threshold>12) return false;
  for(unsigned i=0;i<store.count;++i)if(!validModel(store.profiles[i]))return false;
  for(unsigned i=0;i<store.count;++i)initAdaptiveProfile(i);
  modelSaveError=false;loadScales();
  return true;
}

} // namespace soundanomaly
