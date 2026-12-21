#include "State.h"
#include "CommandMailbox.h"
#include "Commands.h"
#include "ProfileCommands.h"

namespace soundanomaly {

// A command and its payload are committed under the same lock.
LabelEdit pendingLabel={};
char pendingCommand=0;
ProfileEdit pendingProfile={};
unsigned pendingTenths=0;
bool queueCommand(char command) {
  // Reserved payload tags cannot be submitted as plain commands.
  if(!command||command=='l'||command=='m'||command=='t')return false;
  bool queued=false;
  portENTER_CRITICAL(&snapshotMux);
  if(!pendingCommand){pendingCommand=command;queued=true;}
  portEXIT_CRITICAL(&snapshotMux);
  return queued;
}
bool queueLabel(const LabelEdit &edit) {
  bool queued=false;
  portENTER_CRITICAL(&snapshotMux);
  if(!pendingCommand){pendingLabel=edit;pendingCommand='l';queued=true;}
  portEXIT_CRITICAL(&snapshotMux);
  return queued;
}
bool queueProfile(const ProfileEdit &edit) {
  bool queued=false;
  portENTER_CRITICAL(&snapshotMux);
  if(!pendingCommand){pendingProfile=edit;pendingCommand='m';queued=true;}
  portEXIT_CRITICAL(&snapshotMux);
  return queued;
}
bool queueThreshold(unsigned tenths) {
  bool queued=false;
  portENTER_CRITICAL(&snapshotMux);
  if(!pendingCommand){pendingTenths=tenths;pendingCommand='t';queued=true;}
  portEXIT_CRITICAL(&snapshotMux);
  return queued;
}
void dispatchPendingCommand() {
  int cmd=0;LabelEdit edit={};static ProfileEdit profileEdit={};unsigned tenths=0;
  portENTER_CRITICAL(&snapshotMux);cmd=pendingCommand;if(cmd=='l')edit=pendingLabel;if(cmd=='m')profileEdit=pendingProfile;if(cmd=='t')tenths=pendingTenths;pendingCommand=0;portEXIT_CRITICAL(&snapshotMux);
  if(cmd=='l')executeLabel(edit);else if(cmd=='m')executeProfile(profileEdit);else if(cmd=='t')executeThreshold(tenths);else if(cmd) executeCommand(cmd);
 }

} // namespace soundanomaly
