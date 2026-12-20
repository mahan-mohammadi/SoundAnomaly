# SoundAnomaly V29

Local, self-training acoustic anomaly detection for **ESP32-S3-WROOM-1-N16R8** with a MAX4466 analog microphone. Four primary detectors, three independently calibrated multiscale advisories, protected adaptation, a local Wi-Fi dashboard, and user-labeled recurring anomaly fingerprints. No external audio dataset, cloud service or raw-audio archive.

## New in V29 — C/C++ symbol isolation and hardware-free validation

- **No ESP32 or Arduino IDE is needed to explore this release.** Open [the standalone offline replay explorer](web/replay_viewer.html) in a browser. Its built-in example comes from an actual host run of the firmware with synthetic ADC samples. No network, live device, installation, or file upload to a service is needed. The device dashboard remains separate.
- Move firmware-owned declarations and definitions into `namespace soundanomaly`. Only Arduino `setup()` and `loop()` remain intentionally global project entry points. Rename the conflicting global `alarm` and snapshot member to `alarmActive` (the JSON field remains `alarm`); rename `F` to `FEATURE_DIM` to avoid Arduino's `F(...)` naming ambiguity. Use `std::isfinite` and the C++ `<cmath>` interface explicitly. Local variables and struct members need not be renamed merely because a library uses the same spelling.
- Reproduced the V28 POSIX `alarm()` redeclaration using `<unistd.h>`. V29 host builds include this header before each source, audit strong external definitions with `nm`, and compile all 37 headers independently and in both combined include orders. Namespaces do not isolate preprocessor macros; the representative `F(...)` macro test is not a comprehensive ESP32 SDK collision check.
- Guard invalid and repeated training-workspace allocations, reject null/overflowing/malformed unsigned decimal input without altering the output value, decode typed ADC samples using `memcpy` with a layout assertion, and add compile-time format checking to the bounded JSON formatter.
- Add `tools/replay_audio.py` and a mock ADC harness. Train with separate 16 kHz mono 16-bit PCM WAV files, monitor a second recording, or use `--demo`. A packet-level CSV records whether a frame actually ran, validity, clipping, alarms, scores, thresholds, pattern and harmonic readiness. No new firmware data fields, NVS keys or trained feature definitions. The host simulator uses mock clock/storage/driver, not real ADC timing or physical acoustics.
- Add GCC/Clang, sanitizer, namespace/coexistence, valid packet and malformed channel/unit checks, WAV replay, offline explorer tests, optional hosted CI configurations and an updated hardware-independent roadmap. The target compile remains unverified.

## Retained V28 — Independently compiled firmware and reliability boundaries

- Replace the single `Firmware.cpp` amalgamation with **29 independently compiled `.cpp` files** under `src/firmware/`. Arduino recursively compiles this directory; the sketch remains a thin wrapper. Header interfaces no longer require a particular include order.
- Separate configuration, shared record types, ADC packet acquisition, individual sequence models, calibration, history/storage, command mailbox and HTTP status/export/control/profile handlers. Keep the ADC driver handle and DMA buffer private; use a synchronized snapshot copy and one-slot mailbox API between the web and audio tasks.
- Freeze existing persisted layouts with compile-time size guards, harden bounded HTTP formatting and make event CSV overflow fail explicitly instead of returning a truncated successful export. No new trained features, detector equations, API fields, NVS keys or dynamic workspace allocations.
- Retain V27 classification, V26 harmonic analytics, selective history migration and all dashboard panels. V28 updated the AP name, dashboard version and embedded asset for its architecture-only release; V29 retains the controls and uses V29 branding.
- Test real separate-object linkage, each header in isolation, copied mailbox payloads, bounded formatting and record ABI. The optional V27 comparison independently builds both versions and checks a deterministic synthetic fit, 512 monitoring frames, stored model/scale/backup/archive bytes and HTTP payloads. These comparisons passed on the host. Target compilation and physical performance remain unverified.
- See [the prioritized improvement roadmap](docs/ROADMAP.md) for host-first replay evaluation, safer flash transactions, stable profile identities, resource tuning and further modularization.

## Retained V27 — Acoustic classification, visualization and selective migration

- Six automatic descriptive patterns: tonal, harmonic, broadband, transient, modulated/repeating, and mixed. The classifier reuses V26 spectral, effects and harmonic descriptors; four matching frames establish sustained patterns, while transient candidates are immediate. Unusable audio clears readiness. No learned source names, fault diagnoses, confidence probabilities, added FFT or change to alarms/adaptation.
- New Patterns dashboard with rule evidence, categorical 30/60/120-second timeline, class distribution, unavailable count and browser CSV export. The signed-detuning analytics axis now labels negative and positive values correctly. Existing charts and controls remain. Sample proportions are browser poll counts, not continuous acoustic durations.
- Profile replacement and tail deletion default to **Keep other profiles’ history**. Remove the selected profile’s completed minute records, summary, persistent hour/day records and partial accumulations while retaining other matching identities. Discard any interrupted live minute. Full history reset remains an explicit option and the old API confirmation is accepted. Events remain historical slot references; evaluation is invalidated and browser telemetry clears on detected library changes.
- Migration writes and verifies a sanitized checkpoint, removes the older slot, and only then commits a model change. No new flash keys or binary schema changes. An interrupted or failed edit can remove selected history without changing the model; export backups/CSV first. Cross-key writes are not atomic and hardware power-loss tests remain outstanding.
- Existing V26 models, partition layout, SA17 backups and detectors are unchanged. No retraining intended solely for V27. Host tests and simulated Chromium regression results are in [TEST_RESULTS.txt](TEST_RESULTS.txt); no real ESP32 build or physical classifier validation is claimed.

## Retained V26 — Advanced harmonic analytics and resource efficiency

- Retain the six-band observed-peak algorithm, adding strongest harmonic order, overtone fraction of matched power, power-weighted harmonic order, signed per-partial detuning and frame-to-frame normalized fingerprint change (0–100%). These are descriptive, not new detectors or fault diagnoses.
- Dashboard adds a signed detuning column, shape history, and Analytics families for fingerprint shape, orders, individual band shares and signed detuning; all support local CSV export. Missing measurements are blank. Browser history retains chart/CSV inputs only, not repeated event archives or command tokens.
- Recover packed FFT conjugate pairs before reusing the real workspace for power. Combine band/heat totals, validation and peak search; share one summary among spectral consumers; defer harmonic interpolation to the winning candidate. Skip observational analysis while training or untrained. No additional FFT or heap allocation.
- Host regression against the dense reference retains the V25 feature error bounds. Host compiler reports 560 vs 1,408 bytes for `features()` stack usage; harmonic state grows from 92 to 136 bytes and snapshot from 2,328 to 2,376 bytes. The bounded status buffer increases from 8 to 10 KiB for full archives and long-running counters; verify web stack headroom. Host timing is workload-specific; the original V26 release recorded those measurements. The V28 release included a V27/V28 comparison. The V29 tool accepts V25–V28 baselines; run `python3 tools/benchmark_host.py /path/to/SoundAnomalyV28` for a new host comparison.
- Storage structures, partition layout, learned feature definitions and alarm rules remain unchanged. Back up profiles/history before flashing; no retraining is intended solely for V26. ESP32 target compilation, physical accuracy and resource/latency measurements remain outstanding.

## Retained V25 — Harmonic fingerprints

- Read-only fundamental candidate estimate (125–2,000 Hz) from existing positive-frequency FFT powers, with up to six matched harmonic bands. The observed fundamental band must contain at least 6% of power; matched bands at least 1% and total coverage at least 65%. No missing-fundamental inference.
- Report explained power, per-band power shares, harmonic-band/residual power ratio, relative overtone frequency deviation and eight-frame frequency variation. The ratio is not a validated harmonic-to-noise ratio. Candidate pitch and source identity can be ambiguous.
- New Harmonics dashboard panel, frequency history and selectable harmonic percentage analytics with browser CSV export. Missing/quiet/clipped/interrupted data reset readiness. No additional FFT, raw audio storage, learned feature, alarm rule, or flash record.
- Existing trained models and .sa17 backups remain unchanged; no retraining needed solely for the upgrade. V25 host and mocked Chromium tests passed; actual ESP32 compilation and performance remain unverified.

## Retained V24 — Dashboard analytics

- Sticky dropdown navigation grouped into Monitor, Models, Records and Device, plus an Alarm sensitivity panel (slider, presets, apply/save, live score bar, console). Existing sections and controls are retained.
- Acoustic analytics explorer: detector evidence, frequency descriptors (Hz), spectral shape/repetition (0–1) and frequency-band power (%). Choose a 30, 60 or 120 second window and toggle individual series.
- Detector Pearson correlation matrix with paired-sample counts on each cell (hover). Requires at least eight valid paired observations in the current profile and threshold context and nonconstant series. The library fingerprint is checked at the existing profile polling cadence; a detected model library change clears the browser history.
- Download a browser-local CSV containing timestamps, boot/profile/threshold context, validity and the selected measurement family, including blank values for unavailable descriptors. Export before closing/reloading the tab. Browser samples are not raw audio, nor all 62.5 analysis frames per second.
- No new firmware algorithms, telemetry requests, NVS records, training requirements or external dependencies. Active sonar remains unimplemented; measured frequency shifts and repetition cues do not establish motion or reflections.

## Retained V23 — Profile lifecycle management

- Replace any existing normal profile with a validated, different `.sa17` model, including when all four slots are occupied. Delete any fitted profile, provided at least one will remain; deleting before the last slot renumbers later profiles and resets all condition history.
- Pause adaptation, finish any evaluation, and wait for idle monitoring. The controls require an explicit history-reset confirmation and the current boot ID, library revision and selected model hash. Back up the outgoing model and all history CSVs first.
- V23 originally cleared all condition history before the edit; V27 defaults to selective migration and still supports the full reset. The event archive and its labels remain; historical profile numbers are slot numbers, not stable identities. Evaluation results remain exportable but the session is invalidated.
- Flash edits are not atomic across NVS keys. A history-reset failure leaves the model unchanged but can lose history. A model-save failure restores the old model in RAM but the selected history policy has already been applied. A calibration/name failure after successful model save is reported as partial success. Investigate storage warnings before rebooting.
- No new primary detector, model structure, persistent format, or partition change. V22 passive frequency/level cues remain observational. Active sonar remains unimplemented.

## Retained V22 — Passive acoustic effects and visualization

- Interpolated narrowband frequency, signed frequency shift and slope over eight hops (128 ms), relative level change, crest factor, log-envelope variation and envelope repetition. The existing 15 fitted features and four primary detectors are unchanged.
- New acoustic effects panel and live frequency/centroid and repetition plots. Metrics are read-only and available in the `effects` object of `/api/status`. Quiet, clipped, invalid or interrupted observations reset the state; warm-up flags prevent missing values being presented as measurements.
- The MAX4466 is a passive microphone. This release does not transmit a sonar signal, determine range or direction, infer velocity or confirm that a frequency shift is due to the Doppler effect. Repeating level patterns are not proof of echoes or reverberation. No additional hardware or flash records are required.
- All five documents updated. Host and mocked Chromium tests passed; the actual ESP32 toolchain and hardware were unavailable. The new processing overhead is not measured on target.

## Historical V21 — First modular firmware architecture

- V21 moved the original monolithic sketch into ordered implementation fragments, retaining the shared translation unit. V28 supersedes that transitional design with independently compiled sources and explicit declaration headers.
- The editable `web/dashboard.html` and deterministic `tools/embed_dashboard.py` workflow introduced in V21 remain. The generated `DashboardPage.cpp` is included, so Arduino IDE users need neither Python nor filesystem uploads.

## Retained V20 — Acquisition recovery and runtime reliability

- ADC allocation, configuration, callback registration, start, stop and deinitialization failures no longer permanently block the main loop. Driver faults, malformed packets, overflows and three consecutive empty/timeout reads schedule a recovery attempt after at least one second. The audio task retains ownership of a handle whose teardown fails; no reads are issued while retrying. Persistent faults remain unavailable rather than repeatedly rebooting.
- A boot-local Reliability dashboard exposes recovery requests, retry attempts, successful ADC starts, last fault stage/code, reset reason, sampled internal heap minima and audio/web task stack high-water marks. Driver running does not imply valid acoustic samples. Existing gap handling aborts interrupted trials and resets temporal evidence.
- `tools/build_esp32.sh` pins Arduino ESP32 core 3.2.1, the N16R8 board options and a 4 MiB application-size check. Run `bash tools/build_esp32.sh --install` after installing Arduino CLI (downloads the pinned core), or omit `--install` if already installed. No upload or erase is performed. Target build was not executed: Arduino CLI is unavailable in the test environment.
- Existing trained model, SA17 backup and NVS formats are unchanged. Keep `Reliability.h` beside the sketch. Fault injection is host-only and cannot establish actual driver or watchdog behavior.

## Retained V19 frequency fingerprints

- Six descriptive spectral metrics: dominant bin, power-weighted centroid, RMS bandwidth, 85% roll-off, normalized Shannon entropy and consecutive-frame normalized L1 flux.
- Four relative power shares: below 500 Hz, 500–2,000 Hz, 2–4 kHz and 4–8 kHz. Reuses the existing packed real FFT, excludes DC and Nyquist, and performs no additional transforms.
- Dashboard Spectral detail panel and `spectral` object in `/api/status`. Flux requires consecutive usable frames; quiet/clipped audio, acquisition gaps, invalid data and training reset its state. No new flash records.
- The 15 fitted features, existing alarms and all previous storage and SA17 model formats remain unchanged. The descriptors are observational only; no accuracy improvement is claimed. Keep `SpectralAnalysis.h` beside the sketch. Additional CPU cost needs target measurement.

## Retained V18 evaluation lab

- Manually labeled normal/abnormal trials, measured from actual device alarm states and instantaneous scores, not from browser polling. Pause adaptation before testing; each trial starts with a clear alarm and fresh valid monitoring. Complete manually or automatically at 3,750 valid hops (nominal 60 seconds).
- Up to 32 completed trials per boot-local evaluation session. Interrupted, invalid or empty trials are discarded and counted separately. Model/sensitivity changes invalidate continuation until reset; completed results remain exportable. No new detector or alarm threshold is introduced.
- Frame false-alarm rate, abnormal-frame recall, trial hit rate, nominal first-alarm latency and class-separated score/threshold histograms. Undefined ratios display a dash. Labels are operator annotations; trials start on command receipt, not a sensor-confirmed sound onset.
- New dashboard Evaluation lab, `/evaluation.csv`, and `tools/evaluate_csv.py` for offline confusion counts, precision, F1, balanced accuracy and trial metrics. Export before reset/reboot. No real-world detection accuracy is claimed; benchmark on independent, representative acoustic observations.
- V17 `.sa17` backups and all previous persistent formats remain unchanged. `Evaluation.h` must remain beside the sketch. No raw audio or evaluation labels are used for training.

## Retained V17 model library

- Normal profile names (up to 24 ASCII characters) saved separately, bound to fitted model identity. Names do not affect inference, clustering or alarm thresholds.
- Download a single fitted model and its optional multiscale calibration as a `.sa17` text backup. Import appends a profile into a free slot, including on first boot during initial collection. Duplicate model bytes and incompatible or corrupt files are rejected. V23 also supports validated replacement and last-slot deletion; maximum four normal profiles.
- Dashboard **Profiles** panel, slot counts, identity hash, export links, rename and restore controls. Per-boot revision and acknowledgement checks prevent stale edits. A successful model import with a failed name save is explicitly reported as partial success.
- Backups are intended for compatible V17 builds on the same hardware configuration. A checksum detects accidental corruption, not authenticity. Use only backups you trust, and retrain for a different microphone or environment. Backups exclude global threshold, adaptive RAM weights, audio, events and condition history.
- No changes to the existing model, scale, event or history binary formats or partitions. New `ProfileBackup.h` must remain beside the sketch. Additional static RAM and HTTP import behavior need target validation.

## Retained V16 history

- Persistent long-term acoustic summaries: 48 observation-hour and 14 observation-day records, each ring shared across all profiles. Per-profile partial hour/day accumulators also survive successful checkpoints.
- An observation hour/day means 60/1,440 completed valid minute windows for the same fitted profile. Gaps and other profiles do not advance its count; there is no UTC/calendar clock. End boot ID and uptime identify the last minute of each block.
- Two alternating checksum-protected NVS slots with model-hash binding and readback verification. Automatic checkpoints attempted at least 15 minutes apart when dirty and idle, and on explicit Save now. Flash writes interrupt acquisition; recent uncheckpointed observations can be lost, potentially more than 15 minutes when busy or writes fail.
- Long-history dashboard with profile/resolution filters, mean/peak chart, progress, storage status and `/long-history.csv`. This is descriptive data, not a failure predictor. V15 minute history and EMAs still reset on reboot.
- No changes to the alarm, normal profile format or flash partitions. New `LongHistory.h` must remain beside the sketch. See guides and test log; hardware power-loss recovery is not verified.

## Retained V15 condition monitoring

- Experimental condition monitoring: nominal 60-second uninterrupted same-profile windows, fixed-baseline score mean/peak, relative level difference, alarm-frame share and fast/slow exponential averages.
- Per-profile summaries and 60 completed windows shared across profiles, retained in RAM; download `/condition.csv` before reboot or profile erase. The minute ring is still boot-local; V16 adds a separate long-history format.
- Profile changes, acquisition gaps, invalid data and sensitivity changes discard partial windows. The trends use completed observations, not continuous wall time. No failure prediction, health percentage, new threshold or change to alarms/adaptation.
- New dashboard Condition panel and host/browser tests. See [user guide](docs/USER_GUIDE.md), [math reference](docs/MATHEMATICS.md) and `TEST_RESULTS.txt`.

## Retained V14 improvements

- Packed real FFT: 256 complex points plus positive-frequency reconstruction, replacing the full 512-point complex FFT. Same 512 real samples and frequency grid; no added library.
- Frame timing by feature extraction, model/control logic, and output, plus boot-local mean, 95th-percentile latency bucket, histogram and over-budget count. Dashboard has a dedicated Performance section.
- 1,250 synthetic comparisons against the original full FFT; no claimed on-device speedup. See `TEST_RESULTS.txt`.

## Start here without hardware

Open [the standalone replay explorer](web/replay_viewer.html) in a browser to view the bundled synthetic result. See the [offline user guide](docs/USER_GUIDE.md#offline-replay-without-hardware) for optional host replay. No board or IDE is required for these steps.

## Optional physical deployment (future reference)

1. Extract the archive and open `SoundAnomalyV29.ino` in Arduino IDE. Keep the entire extracted sketch directory (including `src/`, the root C++/header files and `partitions.csv`) intact.
2. Install Espressif Arduino ESP32 core 3.x. Select your exact development board or ESP32S3 Dev Module, 240 MHz CPU, 16 MB flash, QIO at 80 MHz, OPI PSRAM, native USB CDC if needed.
3. Connect MAX4466 VCC to 3.3 V, GND to GND, OUT to GPIO4 (ADC1 CH3) on a suitable development board. Start with low microphone gain; avoid clipped signals.
4. Back up existing flash before uploading. Keep the included partition layout. Avoid full flash erase if keeping old data.
5. Open Serial Monitor at 115200 baud. Join `SoundAnomaly-V29` using the per-boot password printed there, then visit `http://192.168.4.1` (or the address printed by the firmware).
6. On first boot it learns the normal environment automatically. Default collection is 2 minutes with sufficient workspace, otherwise 38.4 seconds. Use 5–10 minutes for more representative sound and long-scale calibration.
7. Under Events / Recurring fingerprints, select a completed group, assign a label and optionally freeze its centroid. Save while idle. Labels do not change anomaly thresholds or indicate confirmed sound identities.
8. Open Condition after at least one uninterrupted nominal minute. Use Long history after 60 completed minutes for one profile; select the profile and resolution. Export both CSVs regularly. Use Save now while idle before shutdown.

9. Open **Profiles** to name models and download one backup per profile. To restore, select a trusted `.sa17` file and import as a new profile while idle (or during initial collection with zero saved profiles). Check the acknowledgement.

10. Open **Evaluation**, pause adaptation, and collect labeled trials separate from the training observations. Export trial CSV before resetting or rebooting. See the user guide for a repeatable, safe protocol.

## Documentation

| File | Audience / contents |
| --- | --- |
| [User guide](docs/USER_GUIDE.md) | Wiring, training, dashboard, labels, troubleshooting, limitations |
| [Developer guide](docs/DEVELOPER_GUIDE.md) | Firmware architecture, data formats, API, tests, extension points |
| [Development history](docs/DEVELOPMENT_HISTORY.md) | V8–V29 changes and migration notes, future work |
| [Mathematical reference](docs/MATHEMATICS.md) | DSP, learning, calibration, alarms, drift, multiscale analysis, clustering equations |
| [Improvement roadmap](docs/ROADMAP.md) | Prioritized engineering work, risks and acceptance criteria |
| [Test results](TEST_RESULTS.txt) | Recorded V29 host and mocked-browser regression results |

## Project contents

```text
SoundAnomalyV29/
  SoundAnomalyV29.ino   # Arduino setup/loop wrapper
  Firmware.h          # Runtime entry-point declarations
  src/firmware/       # 29 compiled sources and declaration headers
  DashboardPage.h     # Embedded page declaration
  DashboardPage.cpp   # Generated dashboard asset
  web/dashboard.html  # Editable dashboard source
  tools/embed_dashboard.py # Deterministic asset generator
  tools/check_refactor.py  # Module layout and standalone header checks
  tools/compare_v27.py # Deterministic V27/V28 vs current comparison
  tools/check_symbols.py # Strong-symbol audit
  tools/replay_audio.py # Hardware-free audio replay
  tools/evaluate_replay.py # Replay interval confusion and delay metrics
  web/replay_viewer.html # Standalone CSV explorer with synthetic example
  examples/synthetic_replay.csv # Actual synthetic host run
  .github/workflows/ # Optional hosted tests/compile-only automation
  tools/v21_refactor_manifest.json # Historical V21 manifest (not used by V29 checks)
  Reliability.h       # ADC recovery and runtime counters
  AcousticEffects.h   # Passive tonal shifts and envelope cues
  SpectrumSummary.h   # Shared positive-bin validation and peak summary
  PatternClassification.h # Read-only acoustic pattern rules
  HarmonicAnalysis.h  # Harmonic shape and detuning telemetry
  SpectralAnalysis.h  # Descriptive spectral telemetry
  Evaluation.h        # Bounded boot-local benchmark statistics
  ProfileBackup.h     # Profile metadata and backup codec
  LongHistory.h       # Persistent observation summaries and checkpoints
  partitions.csv      # 16 MiB flash layout
  README.md
  docs/               # Five detailed references including roadmap
  tools/build_esp32.sh # Pinned target compile and image-size check
  tools/benchmark_host.py # V25–V28 vs V29 host comparison
  tools/evaluate_csv.py # Offline evaluation report (Python 3 standard library)
  tests/              # Host mocks, C++ and browser regression tests
  TEST_RESULTS.txt
```

## Developer quick start

- Edit `web/dashboard.html`, then run `python3 tools/embed_dashboard.py` from the project directory. Verify with `python3 tools/embed_dashboard.py --check`.
- Run `bash tests/run_tests.sh` (host GCC, Python 3, Node.js and GNU nm required). Use `CXX=clang++ bash tests/run_tests.sh` and `SANITIZE=1 bash tests/run_tests.sh` for alternate compiler and memory/undefined-behavior checks. Use `python3 tests/browser_test.py` and `python3 tests/replay_viewer_test.py` with Playwright and Chromium for browser checks.
- `python3 tools/check_refactor.py --headers` checks the 29-source layout and compiles each header independently. `python3 tools/compare_v27.py /path/to/SoundAnomalyV28` compares deterministic host behavior and serialized output against an extracted V28 sketch (V27 also supported).
- For a real ESP32 build, the included compile-only script and optional manually triggered GitHub Actions workflow install the pinned core and check image size without a connected device. The workflows are supplied but have not been executed in a hosted runner. Local Arduino CLI was unavailable. Neither a local target build nor hardware is a prerequisite for the host-only work in the revised roadmap.
- See [offline replay instructions](docs/USER_GUIDE.md#offline-replay-without-hardware) to explore the included example or test a separate pair of WAV recordings.

## Compatibility and status

V17 retains V16 storage compatibility and can load V13–V15 labeled archives and V8–V12 fitted profile and legacy event records with the same partition layout. Older profiles require retraining for multiscale advisories. For pre-V13 archives, the first successful archive save replaces the legacy `events` blob with a versioned, checksum-protected labeled archive. **This is a one-way archive upgrade**: V8–V12 cannot read the V13 archive. Export CSV and back up flash before upgrading/downgrading. V16 retains the V13 archive, profile, `scales12` and partition formats. V16 adds `trend16a` / `trend16b` keys; earlier versions ignore them. Do not rely on history continuity after a downgrade, which will not collect or erase V16 history. Export and back up first. V17 adds the `names17` metadata key; older builds ignore it. Model-only `.sa17` imports require compatible V17–V29 builds. V18 adds only volatile evaluation data and no NVS keys. V19 adds volatile spectral telemetry; V20 adds volatile reliability telemetry. V21 only changes code organization and branding. V28 changes source organization and adds ABI guards without changing flash formats or partition layout. V29 changes C++ symbol names/ownership and validation only; the same stored layouts, HTTP schema and feature dimensions are retained. Back up flash and CSVs separately. Actual migration and NVS capacity on hardware have not been tested.

The included C++ tests compile against mocked Arduino/ESP32 APIs, not real SDK headers. The browser tests use the actual embedded HTML/JS with mock telemetry. No ESP32 board or target toolchain was available. Real-time processing, memory, flash behavior and acoustic accuracy are not verified. This is experimental monitoring software, not a certified alarm, fault classifier or safety-critical system.

Hardware reference: [Espressif ESP32-S3-WROOM-1 / WROOM-1U datasheet](https://documentation.espressif.com/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf).

V22 adds volatile observational telemetry only; no retraining is required solely for the upgrade.

V23 adds profile lifecycle operations without altering stored record layouts. Upgrading alone does not reset history or require retraining; only an explicitly confirmed lifecycle edit resets condition history. Physical flash failure and actual ESP32 compilation remain unverified.
