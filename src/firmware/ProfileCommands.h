#pragma once
#include "Types.h"
#include <stddef.h>
#include "../../ProfileBackup.h"

namespace soundanomaly {
void executeLifecycle(const ProfileEdit &e);
void executeProfile(const ProfileEdit &e);

} // namespace soundanomaly
