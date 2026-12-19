#include "State.h"
#include "ModelStorage.h"
#include "NumericAndDspInit.h"
#include "EventArchive.h"
#include "../../ProfileBackup.h"

namespace soundanomaly {
ProfileName profileNames[MAX_PROFILES]={};
ProfileBackup profileCache[MAX_PROFILES]={};
ProfileView profileView={};
uint32_t profileRevision=0,profileSequence=0;int profileResult=0;bool profileNameError=false,profileCacheUpdating=false;

void clearProfileMetadata(){memset(profileNames,0,sizeof(profileNames));profileNameError=false;}
bool saveProfileMetadata(){ProfileNames n={};n.magic=NAME_MAGIC;memcpy(n.names,profileNames,sizeof(profileNames));n.checksum=hashBytes(&n,offsetof(ProfileNames,checksum));Preferences p;bool ok=p.begin("sound-v8",false,"sounddata");if(ok){ok=p.putBytes("names17",&n,sizeof(n))==sizeof(n);p.end();}profileNameError=!ok;return ok;}
void loadProfileMetadata(){clearProfileMetadata();Preferences p;if(!p.begin("sound-v8",true,"sounddata")){profileNameError=true;return;}if(!p.isKey("names17")){p.end();return;}ProfileNames n={};bool ok=p.getBytesLength("names17")==sizeof(n)&&p.getBytes("names17",&n,sizeof(n))==sizeof(n);p.end();if(!ok||n.magic!=NAME_MAGIC||n.checksum!=hashBytes(&n,offsetof(ProfileNames,checksum))){profileNameError=true;return;}for(unsigned i=0;i<store.count;++i)if(n.names[i].hash==hashBytes(&store.profiles[i],sizeof(Model))&&validLabel(n.names[i].name))profileNames[i]=n.names[i];}
bool validBackup(const ProfileBackup &b){
 if(b.magic!=BACKUP_MAGIC||b.modelSize!=sizeof(Model)||b.scaleSize!=sizeof(ScaleProfile)||b.fs!=FS||b.window!=N||b.hop!=HOP||b.checksum!=hashBytes(&b,offsetof(ProfileBackup,checksum))||!validLabel(b.name)||!validModel(b.model))return false;
 // All Model members are 32-bit floats or 0/1 flags; reject unreasonable finite payloads as well.
 static_assert(sizeof(Model)%4==0,"Model ABI");for(size_t i=0;i<sizeof(Model);i+=4){float v;memcpy(&v,reinterpret_cast<const uint8_t*>(&b.model)+i,4);if(!std::isfinite(v)||fabsf(v)>1e6f)return false;}
 for(int j=0;j<FEATURE_DIM;++j){if(b.model.scale[j]<featureFloor(j))return false;for(const auto &t:b.model.time)if(t.scale[j]<featureFloor(j))return false;}
 if(b.scale.modelHash!=0&&b.scale.modelHash!=hashBytes(&b.model,sizeof(Model)))return false;
 for(const auto &m:b.scale.scales){if(m.enabled>1)return false;if(m.enabled){if(!b.scale.modelHash||m.fitBlocks<SCALE_MIN_BLOCKS||m.calBlocks<SCALE_MIN_BLOCKS||!std::isfinite(m.limit)||m.limit<4.5f||m.limit>1e6f)return false;for(int j=0;j<FEATURE_DIM;++j)if(!std::isfinite(m.center[j])||fabsf(m.center[j])>1e6f||!std::isfinite(m.spread[j])||m.spread[j]<.25f||m.spread[j]>1e6f)return false;}}
 return true;
}
void encodeBackup(const ProfileBackup &b,char *out){const char hex[]="0123456789abcdef";const auto *p=reinterpret_cast<const uint8_t*>(&b);for(size_t i=0;i<sizeof(b);++i){out[2*i]=hex[p[i]>>4];out[2*i+1]=hex[p[i]&15];}out[BACKUP_TEXT]=0;}
int hexDigit(char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;}
bool decodeBackup(const char *text,ProfileBackup &b){if(strlen(text)!=BACKUP_TEXT)return false;auto *p=reinterpret_cast<uint8_t*>(&b);for(size_t i=0;i<sizeof(b);++i){int hi=hexDigit(text[2*i]),lo=hexDigit(text[2*i+1]);if(hi<0||lo<0)return false;p[i]=uint8_t(hi*16+lo);}return true;}
void refreshProfileCache(bool changed){
 portENTER_CRITICAL(&snapshotMux);profileCacheUpdating=true;portEXIT_CRITICAL(&snapshotMux);
 if(changed)++profileRevision;
 ProfileView v={};v.count=store.count;v.revision=profileRevision;v.sequence=profileSequence;v.result=profileResult;v.error=profileNameError;
 for(unsigned i=0;i<store.count;++i){ProfileBackup b={};b.magic=BACKUP_MAGIC;b.modelSize=sizeof(Model);b.scaleSize=sizeof(ScaleProfile);b.fs=FS;b.window=N;b.hop=HOP;b.model=store.profiles[i];b.scale=scaleStore.profiles[i];v.hashes[i]=hashBytes(&b.model,sizeof(Model));if(profileNames[i].hash==v.hashes[i])strcpy(b.name,profileNames[i].name);strcpy(v.names[i],b.name);b.checksum=hashBytes(&b,offsetof(ProfileBackup,checksum));portENTER_CRITICAL(&snapshotMux);profileCache[i]=b;portEXIT_CRITICAL(&snapshotMux);}
 portENTER_CRITICAL(&snapshotMux);profileView=v;profileCacheUpdating=false;portEXIT_CRITICAL(&snapshotMux);
}

} // namespace soundanomaly
