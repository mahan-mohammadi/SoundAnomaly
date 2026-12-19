// Build the Arduino wrapper, runtime and dashboard as separate translation units.
#include <Arduino.h>
#include "../DashboardPage.h"
#include "../src/firmware/Acquisition.h"
#include "../src/firmware/TrainingWorkspace.h"
#include <cassert>
#include <cstring>
#include <iostream>
void setup();
void loop();
using namespace soundanomaly; // Test-only convenience; production headers never import it.
int main() {
  assert(std::strstr(PAGE, "<!doctype html>"));
  assert(std::strstr(PAGE, "Sound Anomaly · V29"));
  setup();
  loop();
  soundanomaly::stopADC();
  std::free(soundanomaly::trainingBlock);
  std::cout << "V29 separately compiled firmware link and setup/loop smoke passed\n";
}
