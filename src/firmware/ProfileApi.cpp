#include "State.h"
#include "HttpApi.h"
#include "../../ProfileBackup.h"

namespace soundanomaly {
void serveProfiles(){
  ProfileView v;portENTER_CRITICAL(&snapshotMux);v=profileView;portEXIT_CRITICAL(&snapshotMux);
  char buf[640];size_t used=0;buf[0]=0;
  appendJson(buf,sizeof(buf),used,"{\"boot\":%lu,\"revision\":%lu,\"sequence\":%lu,\"result\":%d,\"error\":%d,\"profiles\":[",(unsigned long)bootId,(unsigned long)v.revision,(unsigned long)v.sequence,v.result,v.error);
  for(unsigned i=0;i<v.count;++i)appendJson(buf,sizeof(buf),used,"%s{\"name\":\"%s\",\"hash\":%lu}",i?",":"",v.names[i],(unsigned long)v.hashes[i]);
  appendJson(buf,sizeof(buf),used,"]}");server.sendHeader("Cache-Control","no-store");server.send(200,"application/json",buf);
}
void serveBackup(){
  uint32_t id=0,rev=0,boot=0;if(!parseU32(server.arg("id").c_str(),id)||!parseU32(server.arg("revision").c_str(),rev)||!parseU32(server.arg("boot").c_str(),boot)||id<1||id>MAX_PROFILES){server.send(400,"text/plain","Invalid profile");return;}
  ProfileBackup b={};bool ok=false;
  portENTER_CRITICAL(&snapshotMux);if(!profileCacheUpdating&&boot==bootId&&rev==profileView.revision&&id<=profileView.count){b=profileCache[id-1];ok=true;}portEXIT_CRITICAL(&snapshotMux);
  if(!ok){server.send(409,"text/plain","Profile unavailable or library changed");return;}
  static char text[BACKUP_TEXT+1];encodeBackup(b,text);
  server.sendHeader("Cache-Control","no-store");server.sendHeader("Content-Disposition","attachment; filename=sound-profile.sa17");server.send(200,"text/plain",text);
}

} // namespace soundanomaly
