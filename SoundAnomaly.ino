/* SoundAnomaly V29 - ESP32-S3 / MAX4466, Arduino ESP32 core 3.x.
   MAX4466 VCC -> 3V3, GND -> GND, OUT -> GPIO4 (ADC1 CH3).
   Serial 115200: n add normal profile, c cancel additional training,
   p pause/resume adaptation, +/- adjust sensitivity, s save, b restore baseline and pause,
   r erase normal profiles, x erase event archive (Serial only, while idle).
   Dashboard: connect to SoundAnomaly-V29 using the password printed at boot.
   No cloud, raw audio storage, third-party libraries or internet services.
   V8 adds a trainable recurrent predictor and long-term drift advisory.
   V9 retains the V8 flash namespace and binary model layout; relearn profiles for V9 calibration.
   V9 adds sparse DSP, PSRAM training storage, independent calibration and health telemetry.
   V10 adds selectable collection lengths, bounded representative fitting, quality telemetry and a new dashboard.
   V11 adds immutable fitted baselines, guarded RAM-only adaptation and recovery telemetry.
   V17 adds named profiles and portable fitted-model backups.
   V26 adds fingerprint shape analytics and reuses FFT workspace.
   V29 isolates firmware symbols from C/C++ and adds hardware-free validation.
   V28 separates the core into compiled modules and preserves existing models and API.
   V27 adds acoustic pattern classification and selective history migration.
   V25 adds observational harmonic fingerprints and dashboard charts.
   V19 adds read-only spectral descriptors without changing fitted models.
   V23 adds guarded profile replacement and last-slot deletion.
   V22 adds passive frequency-shift and amplitude-modulation telemetry.
   V21 separates source modules and the dashboard asset without changing detection.
   V20 adds recoverable ADC faults and runtime diagnostics.
   V18 adds operator-labeled, boot-local evaluation trials.
   V16 adds persistent observation-hour/day summaries and alternating NVS checkpoints.
   V15 adds boot-local condition windows and trend export; advisory only.
   V14 adds packed real FFT and frame latency profiling.
   V13 adds persistent anomaly labels, frozen centroids and event filtering.
   V12 adds calibrated multiscale acoustic advisories and separate persistent scale models.
   Use supplied partitions.csv (changes flash layout if different from your existing layout).
   Archives are checkpointed at most once per minute automatically when idle.
   Recent unsaved events may be lost if power is removed.
   Experimental acoustic monitor, not a certified alarm or sound classifier.
*/
#include "Firmware.h"

void setup() { soundanomaly::firmwareSetup(); }
void loop() { soundanomaly::firmwareLoop(); }
