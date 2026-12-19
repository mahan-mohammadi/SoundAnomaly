# SoundAnomaly improvement roadmap — after V29

The current development constraint is **no physical ESP32, microphone or Arduino IDE**. V29 establishes a reproducible host build and mock-ADC replay. The project can continue evolving in software; do not make real hardware a gate for every release. Do not confuse host verification with physical qualification. Preserve 16 kHz/512-sample framing, the 16 ms hop, the fitted model and flash layouts unless a versioned migration is deliberately designed. The project is experimental, not a certified alarm.

## Next software-only releases

| Priority / release | Candidate work | Why / evidence | Acceptance gate without hardware |
| --- | --- | --- | --- |
| P0 / V30 | Replay evaluation suite and virtual acquisition fault scenarios | V29 replays PCM and validates one synthetic example, not classifier accuracy. | Add seeded noise, gain, harmonics, frequency sweeps, modulation, packet loss, wrong channel/unit, clipping and discontinuity scenarios. Export labeled interval metrics, unavailable rate, false alarm frames/hour and detection-delay distributions; use held-out sessions, not overlapping training samples. |
| P0 / V30 | Persistence safety and failure-injection matrix | V27 migration checkpoints before model save, but multiple NVS keys are not atomic. | Model a generation/commit record, simulate a crash after every write/remove, validate cross-record identity, test old format import/export, reject incompatible history and prove recovery with mocks. Physical power-loss validation remains separate. |
| P1 / V31 | Telemetry and browser efficiency | Existing status includes full archive and health; 10 KiB status formatter and 20 KiB web stack. | Measure host serialization size/time and browser render cost. Add compatible compact status, slower history refresh or cache invalidation; verify legacy payload schema and no missing readiness/gaps. Do not claim ESP32 latency improvements without measurement. |
| P1 / V31 | Further state encapsulation and task isolation | V28 separates 29 sources, V29 namespaces symbols, but `State.h` exposes shared globals and the critical-section mock is not a real SMP lock. | Introduce bounded `DspWorkspace`, `ModelRepository`, `MonitoringState`, `TelemetryPublisher` and mailbox interfaces incrementally. Add host mutex/thread stress and deterministic trace comparisons. Avoid copying large model stores per frame or adding allocations. |
| P1 / V32 | Advanced replay and dashboard analytics | V29 explorer shows scores, validity and morphology but lacks labeled interval comparison and diagnostic provenance. | Add local annotation/import, profile-by-profile replay comparison, timestamped event overlays, CSV metadata, long-recording summaries and responsive charts; test malformed input, zoom, missing data and mobile interaction. |
| P2 / V32+ | Stable profile identities and library UX | Four slots and last-slot deletion preserve legacy numbering; archive slots do not uniquely identify models across replacement. | Introduce versioned stable IDs after transaction design; support safe arbitrary deletion, historical provenance and compatibility import. Test resets, corruption, stale controls and migration. |
| P2 / V33+ | Evidence-driven acoustic analytics | Harmonic descriptors and morphology are observational, not validated extra detectors. | Evaluate frequency/order tracking, robust modulation, tonal persistence and change-point features on held-out replay scenarios/recordings. Keep advisory-first; expand fitted features only when measured benefit justifies compute cost and a deliberate schema migration. |

## Validation that remains possible now

- GCC/Clang host compile with real C/POSIX includes, global-symbol audit, standalone headers, strict format checks, ASan/UBSan, deterministic fit/trace parity, storage failure injection, mock ADC data, WAV replay, browser and CSV tests.
- Use synthetic replay plus independently recorded WAVs where available and consented; do not assume normal/abnormal labels are correct without independent evidence. The included replay viewer can be opened in an ordinary browser without a compiler. Classification output describes acoustics, not confirmed machine/fault identity.
- The optional compile-only hosted workflow can build with the pinned Arduino core without any connected board or installed local IDE, if the project is later placed in a GitHub repository. The workflow is not yet executed and does not imply a verified target build.

## Deferred physical qualification (not a prerequisite for the software work above)

When equipment becomes available, perform actual ESP32-S3 target compile, image-size check, boot/restore with backups, microphone/ADC and real noise tests, end-to-end timing and task stack/heap measurements, multi-hour monitoring, physical power-loss and concurrency validation. Host mocks cannot establish driver behavior, actual flash durability, electrical calibration, target memory placement or the real 16 ms latency budget. No physical tests are requested of the current user.

## Engineering principles

Keep per-frame work on the audio task and publish bounded read views to the web task. Keep includes outside the `soundanomaly` namespace; test preprocessor macro coexistence separately. Never silently change persistent layout guards or public HTTP fields. Use narrow platform ports for clock, storage and ADC. Add deterministic trace and failure-injection coverage for every moved boundary. Document data loss windows, record versions, readiness, history semantics and retraining requirements. Measure improvements against identical host workloads; report sample counts, known limitations and failures rather than extrapolating them to a device.
