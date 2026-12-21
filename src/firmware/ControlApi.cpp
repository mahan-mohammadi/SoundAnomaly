#include "State.h"
#include "CommandMailbox.h"
#include "HttpApi.h"
#include "EventArchive.h"
#include "../../ProfileBackup.h"

namespace soundanomaly {
void serveControl() {
  // Per-boot token blocks ordinary cross-origin form submissions. AP members are trusted.
  if(!server.hasArg("token") || server.arg("token")!=controlToken) {server.send(403,"text/plain","Invalid token");return;}
  auto cmd=server.arg("cmd");
  if(cmd.length()!=1 || !strchr("ncp+-sb1250uvyz",cmd[0])) {server.send(400,"text/plain","Unknown command");return;}
  const bool accepted=queueCommand(cmd[0]);
  server.send(accepted?202:409,"text/plain",accepted?"Queued":"Device busy");
}
void serveSensitivity() {
  // Threshold in tenths (20..120 = 2.0..12.0), parsed as an exact integer: no float parsing on the device.
  if(!server.hasArg("token") || server.arg("token")!=controlToken) {server.send(403,"text/plain","Invalid token");return;}
  uint32_t tenths=0;
  if(!parseU32(server.arg("tenths").c_str(),tenths) || tenths<20 || tenths>120) {server.send(400,"text/plain","Invalid sensitivity");return;}
  const bool accepted=queueThreshold(unsigned(tenths));
  server.send(accepted?202:409,"text/plain",accepted?"Queued":"Device busy");
}
// Exact unsigned decimal parser (Arduino String and host std::string both use c_str()).
bool parseU32(const char *p,uint32_t &out){
  if(!p||!*p)return false;
  uint32_t value=0;
  for(;*p;++p){if(*p<'0'||*p>'9')return false;unsigned d=*p-'0';if(value>(UINT32_MAX-d)/10)return false;value=value*10+d;}
  out=value;return true;
}
void serveLabel(){
  if(!server.hasArg("token")||server.arg("token")!=controlToken){server.send(403,"text/plain","Invalid token");return;}
  LabelEdit edit={};uint32_t id=0;auto label=server.arg("label"),freeze=server.arg("frozen");
  if(!server.hasArg("label")||label.length()>LABEL_MAX||strlen(label.c_str())!=label.length()||!validLabel(label.c_str())||
     !parseU32(server.arg("boot").c_str(),edit.boot)||!parseU32(server.arg("revision").c_str(),edit.revision)||
     !parseU32(server.arg("id").c_str(),id)||id<1||id>MAX_CLUSTERS||(freeze!="0"&&freeze!="1")){
    server.send(400,"text/plain","Invalid cluster edit");return;
  }
  edit.id=id;strcpy(edit.meta.label,label.c_str());edit.meta.frozen=freeze=="1";
  const bool queued=queueLabel(edit);
  server.send(queued?202:409,"text/plain",queued?"Queued":"Device busy");
}
void serveProfileEdit(){
  if(!server.hasArg("token")||server.arg("token")!=controlToken){server.send(403,"text/plain","Invalid token");return;}
  ProfileEdit e={};auto op=server.arg("op");
  if(!parseU32(server.arg("boot").c_str(),e.boot)||!parseU32(server.arg("revision").c_str(),e.revision)){server.send(400,"text/plain","Invalid revision");return;}
  if(op=="rename"){
    auto name=server.arg("name");uint32_t id=0;if(!server.hasArg("name")||name.length()>LABEL_MAX||strlen(name.c_str())!=name.length()||!validLabel(name.c_str())||!parseU32(server.arg("id").c_str(),id)||id<1||id>MAX_PROFILES){server.send(400,"text/plain","Invalid name or profile");return;}
    e.id=id;strcpy(e.backup.name,name.c_str());
  }else if(op=="delete"||op=="replace"){
    if((server.arg("confirm")!="RESET_HISTORY"&&server.arg("confirm")!="KEEP_OTHER_HISTORY")||!parseU32(server.arg("id").c_str(),e.id)||e.id<1||e.id>MAX_PROFILES||!parseU32(server.arg("hash").c_str(),e.expectedHash)){server.send(400,"text/plain","Invalid profile or missing history confirmation");return;}
    e.keepOtherHistory=server.arg("confirm")=="KEEP_OTHER_HISTORY";
    e.action=op=="delete"?PROFILE_DELETE:PROFILE_REPLACE;
    if(e.action==PROFILE_REPLACE){auto data=server.arg("backup");if(data.length()!=BACKUP_TEXT||!decodeBackup(data.c_str(),e.backup)||!validBackup(e.backup)){server.send(400,"text/plain","Invalid or incompatible backup");return;}}
  }else if(op=="import"){
    auto data=server.arg("backup");if(data.length()!=BACKUP_TEXT||!decodeBackup(data.c_str(),e.backup)||!validBackup(e.backup)){server.send(400,"text/plain","Invalid or incompatible backup");return;}
  }else{server.send(400,"text/plain","Unknown operation");return;}
  const bool queued=queueProfile(e);
  server.send(queued?202:409,"text/plain",queued?"Queued":"Device busy");
}

} // namespace soundanomaly
