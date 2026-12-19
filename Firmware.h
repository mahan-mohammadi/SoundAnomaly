#pragma once

namespace soundanomaly {
// Public Arduino runtime boundary; implementation in src/firmware/Runtime.cpp.
void firmwareSetup();
void firmwareLoop();

} // namespace soundanomaly
