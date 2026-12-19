# Development history — SoundAnomaly

## V29 — current release

- Reproduce POSIX `alarm()` conflict and eliminate global project symbol exposure via `soundanomaly` namespace; rename `alarm` to `alarmActive`, `F` to `FEATURE_DIM`, and explicitly use C++ finite checks. The HTTP `alarm` key and fixed record formats remain stable.
- Reject duplicate/invalid workspace allocations and malformed decimal parsing without partial mutation; copy ADC packet bytes into a typed record and verify layout; add printf-format checks. Preserve all valid model and detector mathematics.
- Add mock ADC audio replay, separate WAV input conversion, CSV output and a self-contained offline viewer with an actual synthetic host example. No hardware or IDE needed to view results. Host builds and tests with GCC and Clang, sanitizer checks, symbol audit, header order checks, replay and browser regressions. Optional CI definitions supplied; no hosted workflow or actual target compile claimed.
- Retain V28 architecture and byte-identical deterministic V28/V29 model, trace, storage and API results. Update the roadmap to prioritize software-only verification and improvements; keep physical qualification separate.

## V28 — previous release

- Replace the ordered single-translation-unit core with 29 separately compiled `.cpp` files. Separate constants and records from extern declarations, move state definitions to owning modules, hide the ADC handle and DMA buffer, split sequence detectors, HTTP handlers, history, profile storage and command execution. Add a dedicated mailbox and synchronized snapshot read.
- Guard frozen model, scale, archive, history, backup and name record sizes at compile time. Harden bounded formatter arithmetic and reject truncated event CSV exports. Retain all V27 features, API fields, formulas, persistence keys and partition layout. Update the AP, embedded dashboard, tools, all guides and tests.
- Pass inherited regressions with separate linking, standalone header checks, new mailbox/snapshot/formatter tests, and a deterministic V27 comparison (byte-identical fitted records and tested outputs). Actual ESP32 compilation, concurrency stress, real recordings, power-loss and physical performance remain unverified.

## V27

- Add automatic six-class read-only morphology classification with explicit readiness, priority and four-frame sustained-pattern stabilization. Reuse spectral/effects/harmonic descriptors; no changes to detectors, calibration, adaptation or learned features.
- Add pattern timeline, distribution, rule explanation, browser CSV and signed-axis correction. Update dashboard source and embedded asset, firmware name, target build recipe and all documentation.
- Add default selective history preparation for profile replacement/tail deletion: preserve unrelated completed rows, summaries and long partials; write and verify sanitized alternate checkpoint, remove old slot, then commit model edit. Keep full reset as an option and legacy API path. No persistent schema or partition changes.
- Validate rules, synthetic FFT signals, invalid/stale gating, wraparound migration, write/removal/model failure, reload and browser controls. Actual ESP32 compilation, field classifier accuracy, power-loss behavior and resource validation remain outstanding.

## V26

- Extend observed harmonic fingerprints with overtone fraction, dominant and centroid orders, signed detuning and continuous shape change. Keep the existing candidate search and alarm/training definitions.
- Reuse the packed FFT real workspace for positive powers; combine band/heat accumulation and share validation/peak summary. Interpolate overtones only after candidate selection and skip descriptive analysis during training/untrained frames.
- Extend offline dashboard charts, per-partial/shape analytics and CSV, and retain only history fields needed for plots/export. All release documentation, test fixtures and embedded dashboard updated.
- Keep V25 binary persistence, partition layout and backup schema; no new NVS records. Host regression and browser checks, plus reproducible host microbenchmark. Real ESP32 compilation and hardware resource/latency validation remain outstanding.

## V25

- Introduce read-only `HarmonicAnalysis.h`: observed fundamental candidate, six harmonic-band shares, explained power, band/residual ratio, overtone deviation and eight-frame frequency variation. No missing fundamental, true HNR or source identification claims.
- Add Harmonics dashboard panel, frequency history and harmonic percentage analytics/CSV. Preserve existing learned features, alarms, fitted models, backup and persistent data schemas. All five documents updated.
- Exact-spectrum and FFT integration tests, inherited host regressions and mocked Chromium tests pass. ESP32 target compilation, physical measurements and improved detection accuracy are not established.

## V24

- Add grouped sticky navigation and a configurable acoustic analytics chart with four measurement families, three time windows and series visibility controls.
- Add a browser-local detector Pearson correlation matrix with readiness checks, context filtering and pair counts, plus local sampled CSV export. Clear browser history when a library identity change is detected.
- Retain all V23 detection algorithms, storage schemas and endpoints. Update five documents and extend Chromium tests. Target compilation and physical performance remain unverified.

## V23

- Add validated model replacement and last-slot deletion, including full-library replacement. Keep at least one fitted profile and do not renumber earlier slots.
- Require paused adaptation, idle state, explicit history-reset confirmation and model identity checks. Clear all condition/history checkpoints before a destructive edit; retain historical anomaly events. Invalidate evaluation, distinguish history/model write failures from partial metadata success, and keep the SA17 and flash layouts unchanged.
- Add responsive dashboard lifecycle controls, regression tests and update all five documents. Host and mocked Chromium tests pass; hardware validation remains outstanding.

## V22

- Add `AcousticEffects.h` for passive narrowband interpolation, signed frequency change and slope, amplitude variation and repeated envelope cues. Reuse existing FFT and RMS data; keep trained features, detector decisions and saved data formats unchanged.
- Add Acoustic effects dashboard panel with frequency/centroid and repetition histories, readiness flags and stale/disconnect handling. No active sonar, confirmed echo detection or motion estimation.
- Update all five documents, inherited compile script and regression tests. Host C++/JSON and mocked Chromium tests passed; target compilation and physical tests remain unperformed.

## V21

- Move the monolithic implementation to 18 ordered private headers under `src/firmware/`, assembled by `Firmware.cpp`; the Arduino sketch is a thin setup/loop wrapper. Retain the single shared core translation unit and all existing state and lock boundaries as a deliberate intermediate step.
- Split the dashboard into an editable HTML source and deterministic generated C++ asset in a separate translation unit; retain the UI and endpoints, updating release branding and Wi-Fi name only.
- Add source comparison/layout checks and a separate-translation-unit host link smoke test. Existing 1,250-frame FFT comparisons, full host suite and mocked Chromium tests pass. No changes to the five prior feature-specific headers or partition file. No change to model, calibration, archive, history, SA17 backup or anomaly decision semantics.
- Update all five documentation files and developer workflow. Real ESP32 compilation and hardware validation remain outstanding.

## V20

- Add `Reliability.h`, explicit ADC handle ownership, recoverable driver errors, one-second scheduled retry pacing, three-timeout trigger and invalid packet checks. Clear acoustic evidence on gaps and keep telemetry available while retrying.
- Add boot-local fault, start, retry, reset-reason, sampled heap and task-stack diagnostics, and responsive Reliability dashboard. No new detector, watchdog policy, model or persistent format.
- Add pinned Arduino CLI compile script and app-size gate; actual target compile remains unexecuted (toolchain unavailable). Add independent injected-driver tests and browser retry/stale coverage. The full inherited host suite and mocked-browser tests pass. Physical validation remains outstanding.

## V19

- Add a read-only spectral descriptor component (`SpectralAnalysis.h`), using the existing 255 positive FFT bins: dominant frequency, centroid, RMS bandwidth, 85% roll-off, normalized Shannon entropy, normalized half-L1 spectral flux and four relative power shares.
- Add a Spectral detail dashboard panel, `spectral` status object and readiness handling. No retraining, new alarm evidence, flash storage or change to SA17 model backups. All five documents updated.
- Host tests cover known spectra, gain invariance, entropy, flux, invalid/quiet/clipped input, gap reset and status serialization. All inherited FFT and regression tests pass. Chromium tests use simulated telemetry; actual target compilation and timing remain unverified.

## V18

- Introduce operator-labeled normal/abnormal evaluation trials, bounded to 32 completed records and 3,750 valid hops per trial. Collect frame alarm confusion evidence, trial hit counts, first-alarm hop latency, peak scores and nine normalized score bins per class. Invalid/empty/interrupted trials are excluded and counted separately.
- Require fresh valid monitoring, alarm clear, paused adaptation and a stable configuration. Lock configuration edits during trials; defer automatic flash checkpoints during trials. Preserve existing alarm, event clustering, calibration, neural networks and profile formats. Between-trial configuration changes conservatively invalidate continuation; reset is explicit and evaluation is RAM-only.
- Add responsive Evaluation lab to embedded dashboard, `/evaluation.csv`, `Evaluation.h`, offline `tools/evaluate_csv.py`, host and mock Chromium tests; update all five documentation files. No raw recordings or real equipment test dataset included, no actual accuracy/latency validation on target.

## V17

- Add separately persisted normal-profile names with model hash binding, a profile library dashboard and per-profile portable fitted-model backups with optional scale calibration.
- Append-only validated import, duplicate and capacity checks, first-boot restoration, stale edit handling, and explicit partial success when model storage succeeds but name storage fails.
- Preserve legacy baseline, calibration, event and history formats and partition layout. Introduce `ProfileBackup.h` and `names17`. No alarm, feature or neural-network changes. Host and mocked Chromium tests extended; real target build, upload limits, memory and power-loss behavior remain unverified.
- All five references updated.

## V16

- Add independent per-profile partial hour/day accumulators fed exclusively from completed V15 minute windows. Retain 48 observation-hour and 14 observation-day records across profiles. End boot ID/uptime, mean baseline deviation, peak and relative level; no calendar clock or inferred failure probability.
- New `LongHistory.h`, alternating NVS sidecar slots with model hashes, generation, checksum, validation and readback. Resume partials from a valid checkpoint; fall back on corrupted latest slot. Automatic attempts at least 15 minutes apart while dirty and idle; explicit Save now also checkpoints. Profile erase clears history; event erase does not.
- Separate history JSON/CSV endpoints, profile/resolution chart filters, progress, storage warnings and stale/offline handling. Retain previous models, partitions, archive, DSP, detectors and learning safeguards; V15 minute ring and EMA remain volatile.
- All five references updated; mocked C++ and Chromium regressions pass. Real ESP32 compilation, NVS behavior under power loss, endurance and timing remain unverified.

## V15

- Add independent boot-local condition monitoring using the existing immutable baseline score. Each 3,750-hop window reports capped mean/peak score, signed relative level difference, alarm-frame percentage and threshold. Separate per-profile 5/30-span EMAs report a descriptive trend; not a failure prediction.
- Discard partial windows on profile switches, invalid audio, acquisition interruption or threshold changes; profile reset clears condition records. No alarm or adaptive learning change.
- Retain 60 completed windows across profiles in RAM, read-only chronological CSV endpoint, dashboard condition table/progress/warm-up and stale handling. No persistent format change.
- Host regression and mock Chromium tests extend V14 validation. Update all five documents. Actual target compilation, physical measurements and predictive validity remain unverified.

## V14

- Replace full complex FFT with packed real FFT, precomputed bit-reversed input and unity-twiddle fast path; preserve feature dimensions and frequency grid.
- Add boot-local stage timing, cumulative mean, coarse P95, latency distribution and budget utilization to HTTP telemetry and dashboard. Clarify that prior DSP timing included model logic.
- Extend tests to 1,250 synthetic frame comparisons, including silence, impulses and near-Nyquist tones, plus timing math and browser status checks. All host/mock tests passed; target compilation and timing still unverified.
- All V13 storage formats, hardware configuration, primary detectors and learning safeguards retained. No ESP-DSP dependency or new neural network.

## V13

- User-defined names for recurring anomaly clusters, optional frozen centroids, nearest-neighbor separation, event filtering and current labels in CSV. No change to primary detectors or alarms.
- Combined versioned labeled event archive (legacy archive readable; downgrade requires backup). Token-protected queued edits, boot/revision checks, separate acknowledgement, failure rollback.
- Separate README, user, developer, history and mathematical references. Host C++ and Chromium mock regression tests passed; target compilation and physical testing not performed.

## Previous release history (from V12 changelog)

### V12
- Three independently calibrated block-mean advisories (256 ms / 1.024 s / 4.096 s).
- Chronological fitting and final calibration, minimum support, continuity resets.
- Separate checksum-protected sidecar bound to baseline model hashes; legacy model format retained.
- Elevated multiscale evidence freezes adaptation without directly changing alarms or archive.
- Responsive time-scale dashboard, calibration support and progress, browser history and status.
- Existing and new desktop/mock Chromium tests pass. No physical ESP32 or target build tested.

### V11
- Immutable saved baselines, separate RAM working copies, 80% static-score floor.
- Drift/sequence-readiness gate, consecutive eligible frames, anchor and RMS weight guards.
- Automatic profile rollback/lock and manual restore-all-and-pause command (b).
- Model health dashboard, per-profile counters, stale/disconnect handling, regression tests.
- V16 sidecar keys are ignored by older firmware; export and back up before downgrade. No cross-version long-history continuity guarantee.
- Flash layout and profile/archive binary format unchanged. Adaptive weights no longer saved.
- Host C++ and Chromium mock tests passed; actual ESP32 build and timing not verified.

### V10
- Selectable training lengths, progressive PSRAM allocation / internal fallback.
- Bounded representative AE and recurrent fitting; chronological calibration retained.
- Clipped/nonfinite training rejection, quiet and continuity quality indicators.
- Fitting stages, responsive dashboard, 30/60/120-second score charts, detector bars,
  improved control feedback, total frame timing, stale/reboot/disconnect handling.
- V8/V9 flash layout and model format retained; FFT unchanged.
- Desktop and mocked Chromium regression tests added/extended.

### V9
- Sparse DSP, PSRAM training storage, independent calibration, profile hysteresis,
  extended health telemetry and independent flash error flags.

### V8
- Recurrent predictor, acoustic drift advisory, local acoustic anomaly detection.

## Migration summary

- V8–V10 imported models may contain previously adapted weights; V11+ treats saved weights as baseline. Retrain for clean models.
- V12+ scale sidecar must match the fitted model hash; older models need retraining for scales.
- V13 reads old event records; first archive save upgrades to a different format under the same key. Downgrading without a pre-upgrade backup loses access to the upgraded archive.
- V16 sidecar keys are ignored by older firmware; export and back up before downgrade. No cross-version long-history continuity guarantee.
- Flash layout and profile format unchanged through V29. V18–V23 retain SA17 backup schema and add no persistent storage keys. Compatibility is based on host tests and source layout, not on-device migration.

## Proposed roadmap (not implemented)

See [ROADMAP.md](ROADMAP.md) for a prioritized plan with concrete acceptance criteria. Target build and real hardware qualification come first, followed by repeatable real-recording evaluation, latency/memory tuning, power-fail-safe persistence, stable profile identities, more efficient dashboard transport and further state encapsulation. New detection complexity should follow measured evidence of failure modes.
