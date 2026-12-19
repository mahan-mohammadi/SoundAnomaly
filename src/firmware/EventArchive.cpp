#include "State.h"
#include "ModelStorage.h"
#include "Condition.h"
#include "EventArchive.h"

namespace soundanomaly {

Archive archive={};
ClusterMeta clusterMeta[MAX_CLUSTERS]={};
float clusterSeparation[MAX_CLUSTERS]={}; // -1 when no other centroid exists
bool archiveDirty=false, storageError=false;
float fingerprint[FEATURE_DIM]={}; uint32_t fingerprintFrames=0;
Event history[HISTORY]={};
int eventCount=0, eventHead=0;

// A fingerprint averages feature vectors only while the signal is anomalous.
// Fixed feature scales keep clusters comparable across normal profiles and reboots.
float fingerprintDistance(const float a[],const float b[]) {
  float d=0;
  for(int j=0;j<FEATURE_DIM;++j) {
    float scale=j==0?4.0f:(j==1?1.0f:1.5f);
    float v=(a[j]-b[j])/scale; d+=v*v;
  }
  return sqrtf(d/FEATURE_DIM);
}
void refreshSeparation() {
  for(int i=0;i<MAX_CLUSTERS;++i) clusterSeparation[i]=-1;
  for(unsigned i=0;i<archive.clusterCount;++i) for(unsigned j=i+1;j<archive.clusterCount;++j) {
    float d=fingerprintDistance(archive.clusters[i].center,archive.clusters[j].center);
    if(clusterSeparation[i]<0||d<clusterSeparation[i])clusterSeparation[i]=d;
    if(clusterSeparation[j]<0||d<clusterSeparation[j])clusterSeparation[j]=d;
  }
}
bool validLabel(const char *label) {
  size_t n=strnlen(label,LABEL_MAX+1); if(n>LABEL_MAX)return false;
  if(!n)return true;
  auto alnum=[](char c){return (c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9');};
  if(!alnum(label[0])||label[n-1]==' ')return false;
  for(size_t i=0;i<n;++i)if(!alnum(label[i])&&label[i]!=' '&&label[i]!='-'&&label[i]!='_'&&label[i]!='.')return false;
  return true;
}
void accumulateFingerprint(const float x[]) {
  if(fingerprintFrames<1000000) ++fingerprintFrames;
  for(int j=0;j<FEATURE_DIM;++j) fingerprint[j]+=(x[j]-fingerprint[j])/fingerprintFrames;
}
int classifyFingerprint() {
  if(!fingerprintFrames) return 0;
  for(float v:fingerprint)if(!std::isfinite(v))return 0;
  int best=-1; float distance=MATCH_RADIUS;
  for(unsigned i=0;i<archive.clusterCount;++i) {
    float d=fingerprintDistance(fingerprint,archive.clusters[i].center);
    if(d<=distance) {distance=d;best=i;}
  }
  if(best<0) {
    if(archive.clusterCount>=MAX_CLUSTERS) return 0;
    best=archive.clusterCount++; clusterMeta[best]={};
    memcpy(archive.clusters[best].center,fingerprint,sizeof(fingerprint));
    archive.clusters[best].count=1;
  } else {
    Cluster &c=archive.clusters[best];
    if(c.count<UINT32_MAX) ++c.count;
    float lr=1.0f/fminf(c.count,30.0f);
    if(!clusterMeta[best].frozen)for(int j=0;j<FEATURE_DIM;++j) c.center[j]+=lr*(fingerprint[j]-c.center[j]);
  }
  refreshSeparation();
  return best+1;
}
uint32_t archiveChecksum() {
  const uint8_t *p=reinterpret_cast<const uint8_t*>(&archive);
  uint32_t h=2166136261u;
  for(size_t i=0;i<offsetof(Archive,checksum);++i) {h^=p[i];h*=16777619u;}
  return h;
}
bool saveArchive() {
  if(alarmActive) return false; // never persist an unfinished event
  archive.magic=ARCHIVE_MAGIC; archive.total=events; archive.head=eventHead; archive.count=eventCount;
  memcpy(archive.recent,history,sizeof(history)); archive.checksum=archiveChecksum();
  Preferences prefs; bool ok=prefs.begin("sound-v8",false,"sounddata");
  if(ok) {
    LabeledArchive record={};record.magic=LABEL_ARCHIVE_MAGIC;record.data=archive;
    memcpy(record.meta,clusterMeta,sizeof(clusterMeta));
    record.checksum=hashBytes(&record,offsetof(LabeledArchive,checksum));
    ok=prefs.putBytes("events",&record,sizeof(record))==sizeof(record);prefs.end();
  }
  lastCheckpoint=millis(); archiveSaveError=!ok; if(ok) archiveDirty=false; return ok;
}
bool loadArchive() {
  Preferences prefs; if(!prefs.begin("sound-v8",true,"sounddata")) return false;
  if(!prefs.isKey("events")) {prefs.end();return false;}
  memset(clusterMeta,0,sizeof(clusterMeta));
  bool ok=false; size_t len=prefs.getBytesLength("events");
  if(len==sizeof(archive)) ok=prefs.getBytes("events",&archive,sizeof(archive))==sizeof(archive);
  else if(len==sizeof(LabeledArchive)) {
    LabeledArchive record={};
    ok=prefs.getBytes("events",&record,sizeof(record))==sizeof(record)&&record.magic==LABEL_ARCHIVE_MAGIC&&record.checksum==hashBytes(&record,offsetof(LabeledArchive,checksum));
    if(ok){archive=record.data;memcpy(clusterMeta,record.meta,sizeof(clusterMeta));
      for(const auto &m:clusterMeta)if(!validLabel(m.label)||m.frozen>1)ok=false;
    }
  }
  prefs.end();
  if(!ok || archive.magic!=ARCHIVE_MAGIC || archive.checksum!=archiveChecksum() ||
     archive.head>=HISTORY || archive.count>HISTORY || archive.clusterCount>MAX_CLUSTERS || archive.total<archive.count) {
    memset(&archive,0,sizeof(archive)); memset(clusterMeta,0,sizeof(clusterMeta));refreshSeparation();storageError=true; return false;
  }
  for(unsigned i=0;i<archive.clusterCount;++i) {
    if(!archive.clusters[i].count) {memset(&archive,0,sizeof(archive));memset(clusterMeta,0,sizeof(clusterMeta));refreshSeparation();storageError=true;return false;}
    for(float v:archive.clusters[i].center) if(!std::isfinite(v)) {memset(&archive,0,sizeof(archive));memset(clusterMeta,0,sizeof(clusterMeta));refreshSeparation();storageError=true;return false;}
  }
  for(unsigned i=0;i<archive.count;++i) {
    const Event &e=archive.recent[(archive.head+HISTORY-1-i)%HISTORY];
    if(!e.id || e.id>archive.total || !std::isfinite(e.peak) || e.cluster<0 || unsigned(e.cluster)>archive.clusterCount || e.profile<0 || e.profile>=MAX_PROFILES) {
      memset(&archive,0,sizeof(archive));memset(clusterMeta,0,sizeof(clusterMeta));refreshSeparation();storageError=true;return false;
    }
  }
  events=archive.total;eventHead=archive.head;eventCount=archive.count;
  memcpy(history,archive.recent,sizeof(history));refreshSeparation();storageError=false;return true;
}
void finishEvent(bool interrupted) {
  if(!eventCount) return;
  Event &e=history[(eventHead+HISTORY-1)%HISTORY];
  e.durationMs=millis()-e.startMs; e.interrupted=interrupted;
  // Incomplete events are retained but don't alter cluster learning.
  e.cluster=interrupted?0:classifyFingerprint();
  fingerprintFrames=0; archiveDirty=true;
}
void endEvidence() {
  spectral.reset(); effects.reset(); harmonic.reset(); pattern.reset();
  portENTER_CRITICAL(&snapshotMux);evaluation.abort();portEXIT_CRITICAL(&snapshotMux);
  discardCondition();resetScales();
  if(alarmActive) finishEvent(true);
  adaptSafeFrames=0;adaptState=0;lastBaseline=lastWorking=0;
  alarmActive=false; above=below=stableFrames=accepted=0; smoothScore=0; activeProfile=-1;
  ringHead=ringCount=0; temporalReady=predictionReady=recurrentReady=driftReady=false; lastStatic=lastTemporal=lastPrediction=lastRecurrent=lastDrift=0; calibrationFactor=1;
  if(collecting&&!fitPending) ++trainingGaps;
  // Make discontinuities visible to the calibration-pair filter.
  frameTick+=RING;
}

} // namespace soundanomaly
