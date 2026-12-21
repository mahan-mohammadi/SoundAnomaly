#pragma once
#include "Types.h"
#include "../../ProfileBackup.h"

namespace soundanomaly {
// Single pending slot. Called by the web task; dispatched by the audio task.
bool queueCommand(char command);
bool queueLabel(const LabelEdit &edit);
bool queueProfile(const ProfileEdit &edit);
bool queueThreshold(unsigned tenths);
void dispatchPendingCommand();

} // namespace soundanomaly
