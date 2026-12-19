# Developer guide — SoundAnomaly V29

## 1. Build and project layout

`SoundAnomalyV29.ino` is a thin Arduino entry-point wrapper calling `soundanomaly::firmwareSetup()` and `soundanomaly::firmwareLoop()` from `Firmware.h`. The 29 core implementation files under `src/firmware/` are now compiled separately, with explicit declaration headers, `Config.h`, `Types.h` and remaining shared `State.h` extern declarations. Arduino recursively compiles `src/`; do not include any `.cpp` file in a sketch or production source. `Internal.h` is a test-only declaration umbrella, not a production dependency. `DashboardPage.cpp` remains generated from `web/dashboard.html` and compiled separately. Keep the entire folder intact. The ESP32 Arduino core 3.x is the target; host mocks must not be used in a real build. Target compilation is needed before deployment, not for software-only development. The optional CI compile workflow can be used without a board or local IDE.

`partitions.csv`: 16 MiB flash, two 4 MiB app slots, 64 KiB `sounddata` NVS, SPIFFS (unused), core dump and system NVS/OTA metadata. The two app slots do not imply OTA update support. Keep the partition layout and legacy structs stable unless intentionally migrating data.

## 2. Runtime architecture

```text
ADC1 CH3 -> continuous driver/DMA -> audio[N=512] -> features()
   -> processFrame() (normal Arduino loop / usually core 1)
      -> training collection or guarded profile selection + inference
      -> primary alarm state + fingerprint accumulation
      -> multiscale + drift + learning safeguards
      -> publish() -> snapshot (portMUX critical section)
                              -> dashboardTask() (core 0) -> HTTP
HTTP mutation -> validated pending command -> audio loop -> apply + publish
```

`setup()` allocates training workspace, initializes FFT/filter tables, loads models and archive, starts the local AP and continuous ADC. `loop()` handles Serial and queued web commands, checkpoints, training fitting and ADC acquisition. `startADC()` configures 16 kHz ADC1 channel 3, 12 dB attenuation, 32 KiB DMA pool and callback. `stopADC()` invalidates evidence and requests teardown via `releaseADC()`. A failed teardown retains the owned handle for retry. Overflows, timeouts, invalid channels, clipping and training gaps invalidate context. Do not pretend sample continuity across a stop.

One writer (audio loop) owns learned models, archive, metadata and command results. The web task copies `Snapshot` under `snapshotMux`, then formats JSON outside the critical section. Mutations from HTTP are copied into a single pending slot; no flash writes or model changes occur on the web task. Avoid holding a critical section during allocation, network or flash operations. Existing web task stack allocation is 20,480 bytes; verify high-water mark on target, especially with snapshot + 10,240-byte status JSON or 4,096-byte CSV buffers. `appendJson()` bounds output; status rejects a full buffer with HTTP 500. Validate worst-case lengths when adding fields.

## 3. DSP and models

| Source function / data | Responsibility |
| --- | --- |
| `initDSP`, `fft`, `features` | Hann, packed real FFT, sparse Mel and C1–C13; level/crest; diagnostics |
| `allocateWorkspace`, `setTrainingGoal` | One aligned allocation, bounded durations, capacity and chronological splits |
| `fitModel`, `trainStep`, `profileScore` | Robust scaling and 15-5-15 autoencoder |
| `fitTemporal`, `temporalScoreFor` | Two lag-based difference models |
| `fitPredictor`, `predictionScoreFor` | Per-feature AR(2) ridge regression |
| `fitRecurrent`, `recurrentScoreFor` | Six-hidden-unit Elman RNN, eight previous rows |
| `calibrateModel`, `retainProfile` | Final held-out calibration and profile hysteresis |
| `fitScales`, `updateScales`, `scalesNormal` | Independent block means and advisory ratios |
| `fitDrift`, `updateDrift` | Long-term accepted-frame EMA advisory |
| `guardedScore`, `candidateSafe`, `onlineUpdate` | Fixed baseline floor, guarded adaptive AE, rollback |
| `finishEvent`, `classifyFingerprint`, `refreshSeparation` | Recent events and persistent recurring groups |

Training rows are nonoverlapping at nominal 32 ms; inference runs every 16 ms. `trainingTick` preserves gaps and prevents crossing split boundaries. No new network was added in V13–V19. Refer to [MATHEMATICS.md](MATHEMATICS.md) for formulas. Primary alarms remain the maximum of four calibrated detectors with persistence and recovery hysteresis; multiscale scores only advise and gate adaptation.

Workspace = n * (60-byte row + 4-byte scratch + 4-byte order index + 4-byte tick + 1-byte quiet flag) = 73n on the tested ABI. Maximum 18,750 rows = 1,368,750 bytes (1.305 MiB). Try 18,750, 9,375, 3,750 in PSRAM, then 1,200 rows in internal SRAM; no allocation means explicit startup halt. Working model copies were 13,232 bytes in host tests. Scale store 1,656 bytes. V13 labeled archive 1,880 bytes on host. Actual target heap, stacks, DMA requirements and NVS free pages require measurement.

## 4. V13 archive and labels

`ClusterMeta` has `char label[25]` and `uint8_t frozen`. The 12 entries share 1-based archive cluster IDs. `validLabel()` permits empty or 1–24 ASCII characters (first alphanumeric; allowed remainder alphanumeric, space, hyphen, underscore, dot; no trailing space). This restricted alphabet is safe in existing JSON strings and CSV fields without quoting/formula prefixes. Do not broaden it without introducing robust JSON/CSV escaping and spreadsheet safety. Browser cells use `textContent` rather than interpolated HTML.

`classifyFingerprint()` chooses the closest center within `MATCH_RADIUS=1.5`; ties favor the later index, preserving prior behavior. A frozen center does not move but its count still increments (saturates at UINT32_MAX). Unmatched groups create entries up to 12; no recycling/merging except archive erase. `refreshSeparation()` caches nearest-other-centroid distances after cluster changes and load/erase, not every frame. Single-center value is -1. This is geometric separation, not confidence or observed confusion. Existing thresholds and normal profiles are untouched by metadata editing.

`executeLabel()` checks boot ID, archive revision, bounds, syntax and idle state. No-op edits return success without writing. Changed metadata stops ADC, publishes invalid telemetry, saves the combined record, increments revision on success, or restores prior metadata in RAM on failure. ADC then restarts. A save commits all completed events as well. Revision increments on successful edits and archive erase, not on normal count/center updates. It is session-local and paired with the boot ID. Serial archive erase clears metadata and invalidates queued edits. Stale edits are rejected, but the shared result counters are not unique per-client transaction IDs. Prefer one control client; verify resulting state after network failures.

## 5. Flash formats and migration

Namespace `sound-v8`, partition `sounddata`:

| Key | Record | Compatibility |
| --- | --- | --- |
| `profiles` | `Store` (legacy magic/checksum, fitted models, threshold) | unchanged V8–V16 |
| `scales12` | `ScaleStore` (per-model hash, calibration, checksum) | unchanged V12–V16 |
| `trend16a`, `trend16b` | `LongStore` (alternating checkpoint blobs) | V16 sidecar; no change to other formats |
| `events` | legacy `Archive` or V13 `LabeledArchive` | reads both; writes V13 only |

`LabeledArchive` contains version magic 0x41521301, nested legacy `Archive` including its checksum, 12 metadata records and outer FNV-1a checksum over bytes before the outer checksum. `loadArchive()` selects by size, validates the outer record where present, and validates legacy magic/checksum, ranges, counts, finite centers and event references. Legacy metadata initializes empty. Data is written together in one NVS blob; this avoids separate-label/ID consistency problems, but is not a demonstrated power-loss guarantee. NVS may have page-level overhead and require spare pages for updates. `profiles` and `scales12` remain separate saves. Do not assume cross-key atomicity. FNV is corruption detection, not cryptographic authentication. A new V13 record cannot be loaded by V12 or older; preserve a pre-upgrade backup. Raw struct serialization depends on ABI/layout, padding and endianness; do not assume arbitrary cross-architecture portability. No import/export of binary models in dashboard.

## 6. HTTP API

Local HTTP only. AP members are trusted. Per-boot token blocks ordinary cross-origin forms but does not authenticate individual AP clients. No TLS or internet exposure is intended.

| Method / path | Description |
| --- | --- |
| GET `/` | Embedded dashboard |
| GET `/api/status` | Snapshot JSON: detectors/readiness, metrics, training, archive, model health, scales, command results, token |
| GET `/condition.csv` | Boot-local completed condition summaries, chronological ring order |
| GET `/api/long-history` | Persistent observation history snapshot, progress and save flags |
| GET `/long-history.csv` | All retained complete hour/day blocks |
| GET `/events.csv` | All retained completed events, chronological order, current_cluster_label appended |
| POST `/api/control` | `token`, `cmd` (n,c,p,+,-,s,b,1,2,5,0) form fields |
| POST `/api/cluster` | `token`, `boot`, `revision`, `id`, `label`, `frozen` form fields |

Cluster mutation uses application/x-www-form-urlencoded. Example request body (symbolic placeholders):

```text
token=TOKEN_FROM_STATUS&boot=123456&revision=0&id=1&label=Fan+rattle&frozen=1
```

`boot` and `revision` are unsigned decimal uint32; `id` is 1–12, existing group checked in loop; `frozen` is `0` or `1`. `label` may be empty but must be present. HTTP 202 means queued, not persisted; 400 malformed, 403 token invalid, 409 slot busy. Poll `/api/status` for changed `labelSequence` and `labelResult`: 1 applied/no-op, 2 unavailable, 3 flash failure (prior RAM metadata restored), 4 stale boot/revision. Existing generic `commandSequence/commandResult` remains separate. An invalid edit still gets a loop-side result if successfully queued. Results can be overwritten by later requests; verify metadata. `/api/status` adds `clusterMeta` parallel to unchanged `clusters` count array, with `label`, `frozen`, `separation`; `archiveRevision`, `labelSequence`, `labelResult`. CSV uses current labels and does not apply browser filter. No remote destructive erase is exposed by these controls.

The dashboard preserves draft values during polling, disables stale/busy controls, and requires explicit reload on revision conflict. Browser history is sampled (250 ms nominal, 1 s when hidden) and not a substitute for recorded audio or device-side continuous logs.

## 7. Test and extend

From the sketch directory, run:

```sh
bash tests/run_tests.sh
python tests/browser_test.py optional-preview.png
```

Requires g++ (C++17), Python 3, Node.js; optional browser test requires Playwright and Chromium. Tests run mocked APIs and synthetic features/signals; the browser intercepts fetch and supplies mock telemetry. `TEST_RESULTS.txt` records observed results. Regression changes should test missing/corrupt/legacy records, invalid HTTP fields, concurrent queue use, maximum groups and rows, archive clear, flash failure, draft preservation, stale/reboot, and mobile layout. Desktop success does not prove Arduino compilation or hardware timing.

Before hardware deployment: compile with exact ESP32 core and board; check generated partition table; inspect flash and PSRAM sizes, ADC sampling and gain, stack watermark, internal heap and NVS free entries; benchmark worst-case four-profile inference, guard checks and completed event classification against 16 ms hop; test controlled acoustic changes, long normal runs, data retention and actual power-loss recovery. Use the CSV for labeled evaluation but do not treat group names as ground truth without independent observation. For future ESP-DSP work, compare against the retained original FFT reference without changing feature definitions or stored model semantics.

## 8. V14 FFT and profiling internals

`initDSP()` generates a 256-entry bit-reversal table. `features()` packs windowed even and odd samples into `re` and `im` in reversed order, preserving the original sequential energy accumulation. `fft()` computes a 256-point complex transform, omitting unity-twiddle multiplication. `realBinPower(k)` reconstructs bins 1–255 without modifying conjugate partners. DC and Nyquist remain excluded. All downstream Mel weights, bins, normalization, model formats and thresholds are unchanged.

A radix-2 transform requires 2304 butterflies for 512 complex points, 1024 for 256 points. Of the latter, 255 are unity twiddles, leaving 769 general butterflies, plus 255 bin reconstructions. The two FFT buffers shrink by 2048 bytes, with a 256-byte reversal table added (net 1792 bytes saved in those arrays only). These are operation and storage counts, not measured ESP32 timings. `tests/dense_reference.h` keeps the original full FFT in separate arrays, independent of production FFT, for regression comparison.

`PerfStats` holds complete-frame counters, a uint64 sum, latest stage times and 17 buckets. `recordPerf()` is called after the output timing boundary; it is not included in its own measurement. The timing counters are copied into `Snapshot` during publication, so timing data belongs to the previous completed frame. `micros()` differences use unsigned arithmetic; counts stop accumulating at UINT32_MAX. The API reports `perf.count`, `featureUs`, `analysisUs`, `outputUs`, `meanUs`, `p95Bin` (1–16 means upper bucket edge in ms; 17 means >=16 ms; 0 means no frames), and `bins` (0..15 = [i,i+1) ms; index 16 = >=16 ms). `meanUs` uses integer division. Perf is boot-local, not persisted. No flash schema or command changes.

Host tests inject known timings to exercise bin/percentile math; the mocked clock is not suitable for performance measurement. Browser tests use mock telemetry for normal, over-budget, stale and offline states. On target, record actual latency distributions with one and four profiles, adaptation enabled, and multiple AP clients; verify acquisition gaps/overflows independently. This release uses portable C++ and the S3's floating-point execution, not ESP-DSP or hand-written SIMD.


## 9. V15 condition monitoring internals

`recordCondition(best,lastBaseline,x[0]-m.center[0],alarmActive)` executes only in the valid monitoring branch of `processFrame()`, after the existing alarm transition. It observes but never changes detection, profile selection, model adaptation or cluster state. `lastBaseline` is the fixed model's calibrated `profileScore` for the selected profile, not the combined anomaly score. The existing profile selection is still influenced by the working model. The level difference uses the median fitted center, not calibrated SPL.

`ConditionAccumulator` tracks one contiguous run; `ConditionSummary[MAX_PROFILES]` tracks the latest completed summary, EMAs and per-profile window/discard counters; `ConditionWindow[60]` is a shared circular history. `discardCondition()` increments a saturating counter only if the partial run contains frames. `endEvidence()` calls it for acquisition gaps, clip/invalid frames, training transitions and flash operations that stop ADC. A profile change discards the old partial run on the next record. A real threshold change also discards it, ensuring one threshold value per window (alarm hysteresis state can carry across the boundary). `resetStore()` calls `resetCondition()` so old profile identities cannot be reused with old trends. New profile fitting appends to the existing model list, retaining other profile summaries.

The audio loop owns accumulator and summary mutation. Once per completed window, it appends the history record under `snapshotMux`. The web task copies up to 60 chronological records under the same lock, then releases it before CSV formatting and I/O. Summary fields are copied into `Snapshot` during normal publication. The 60-row ring, 4 summaries and accumulator total 2,584 bytes on the host ABI, excluding counters, snapshot and temporary stack allocations. The CSV handler uses 2,400 bytes of host-measured row storage and an 8,192-byte character buffer; verify stack high-water mark with the existing 20,480-byte web task stack on target. `/api/status` retains its 8,192-byte buffer and now returns HTTP 500 if full rather than sending truncated JSON. The CSV handler likewise checks bounds. The V15 minute ring itself has no NVS key; V16 stores separate aggregate history as described in section 10. No partition changes.

Status additions:

- `conditionProfile` (1-based; 0 means no current partial run/profile), `conditionFrames` (0–3749), `conditionHistoryCount` (0–60).
- `condition`: array ordered by fitted profile. Members: `windows`, `discarded`, `lastMs`, `mean`, `peak`, `levelDelta`, `alarmPct`, `fast`, `slow`, `threshold`. Zero windows means the other completed-window statistics are unavailable. `lastMs` is unsigned uptime; wrap is possible. Counts are boot-local and saturating. JSON is a snapshot, not an archive transaction.
- `GET /condition.csv`: `boot_id,end_uptime_ms,profile,profile_window,mean_baseline_capped,peak_baseline_capped,relative_level_delta_db,alarm_frame_pct,fast_ema,slow_ema,alarm_threshold`. Ring order is insertion order even across uptime wrap. No authorization beyond local AP membership; read-only endpoint.

The dashboard shows trend difference only from window 5 onward. The slow average is initialized from the first observed window and may remain unsettled well beyond that. No wall-time interpolation or trend alarms are used. Missing and interrupted windows can bias the completed observations. See the mathematical reference for exact recurrences.

Tests exercise aggregation boundary, capped inputs, independent profiles, invalid values, `endEvidence`, sensitivity reset, ring overwrite/order, CSV schema, reset, and full JSON capacity. Browser tests exercise completed and warming-up states, mobile overflow, stale/offline states and the CSV link. The actual firmware is not target-compiled; performance and reliability need physical validation.


## 10. V16 long-history internals

`LongHistory.h` declares the independent `LongHistory.cpp` module, using shared types and declarations since V28. Do not include implementation files into the sketch. `recordCondition()` invokes `recordLong(w)` only after a complete valid minute. Existing V15 `conditionSummary`, minute ring, and EMAs remain boot-local. `LongAccum` contains count, sum of minute means, max of minute peaks, and sum of minute level differences. Separate hour/day accumulators exist for each of the four profile positions. `addLongBlock()` appends a record at 60/1,440 minutes, resets only the corresponding accumulator, and advances a shared ring head/count. No extrapolation, threshold/alarm aggregation, or change to primary detectors or adaptation occurs. The two rings contain at most 48/14 records across all profiles, not per-profile reservations.

`LongStore` (1,660 bytes on the tested host ABI) contains version magic `0x4c481601`, uint32 generation, per-profile fitted-model FNV hashes, partial accumulators, ring indices, two fixed arrays and an FNV-1a checksum before the final field. There are two keys `trend16a` and `trend16b` in namespace `sound-v8`, partition `sounddata`. Total payload for both populated slots is 3,320 bytes plus NVS overhead. The audio task is the sole writer; it hashes the immutable `Model` only once per completed minute. Record updates and status flags are copied under `snapshotMux`. The HTTP handler copies the full blob and flags under the lock, formats outside it, and uses an 8,192-byte bounded response buffer. Temporary stack use includes a 1,660-byte copy plus the buffer. Save/readback or loading two slots also uses temporary structs on the audio task stack. Check actual stack high-water marks and free NVS pages on target.

`loadLongHistory()` runs after `loadStore()` succeeds and before dashboard startup. Each candidate must have the expected byte length, magic, checksum, ring bounds, finite bounded numeric values, and matching model hashes for recorded/partial profiles. A different profile identity rejects the whole slot. If both are valid, modular generation comparison selects the newer (assumes separation below 2^31 checkpoints); otherwise choose the valid slot. Missing both keys is a normal new installation; an existing invalid slot raises a warning even if the other loads. `saveLongHistory()` writes the alternate slot, reads it back and verifies the entire candidate; it advances generation, switches active slot and clears dirty only on success. A write failure retains RAM observations and the previously selected slot; there is no cross-key atomicity or demonstrated physical power-cut guarantee. The checksum detects accidental corruption, not malicious tampering. Struct layout and floating representation are ABI-dependent. No calendar RTC/NTP dependency.

`longCheckpointDue(now)` uses unsigned elapsed arithmetic and a 900,000 ms minimum interval between automatic attempts; manual saves are exceptions. The loop coalesces due archive and history writes, stops ADC and publishes invalid telemetry before writing, then restarts. Busy/alarm/training states can defer saves indefinitely; errors keep dirty and retry on the next eligible interval. A failed fitted-model save prevents long-history persistence. Explicit `s` saves the fitted models, event archive and history, reporting failure if any step fails; `r` removes history keys after normal-profile removal succeeds. `x` leaves history unchanged. On startup with no valid saved model, no long-history load is attempted. A failed deletion must be investigated; stale keys are rejected if their model hashes no longer match. Do not promise safe downgrade/upgrade continuity; older firmware ignores the new keys and cannot erase them with its profile reset.

`GET /api/long-history` returns `{boot,generation,saved,dirty,error,partial,hours,days}`. `partial` is four `[hourMinutes,dayMinutes]` pairs. Each `hours`/`days` entry is `[profile1based,endBoot,endUptimeMs,mean,peak,levelDelta]` (numbers). Arrays are in insertion order, oldest first; no timestamps across boots are inferred. `saved` means a slot was selected/verified, not that pending RAM data are committed. `GET /long-history.csv` exports complete blocks only, all profiles, hours first then days, chronological within each resolution: `observation_minutes,profile,end_boot_id,end_uptime_ms,mean_baseline_capped,peak_baseline_capped,relative_level_delta_db`. End identity belongs to the last minute, not necessarily every minute in the block. The browser fetches separately from live status, at most about once per 10 seconds during fresh telemetry, validates boot identity, and clears cached history on stale/offline states. Charts filter locally and use block order rather than elapsed wall time; table shows latest eight selected records. Read-only endpoints are accessible to AP members.

Host tests cover minute integration, aggregation, independent profiles, partial recovery, both ring wrap limits, checkpoint interval and millis wrap, simulated write failure, corruption fallback, model mismatch, explicit erase, and full CSV/JSON parsing. Chromium mocks cover filters, save/dirty/warning states, mobile layout and stale/offline behavior. Target compilation, NVS spare-page availability, actual power loss recovery, stack size, endurance and acquisition effects still need testing on the real device.


## 11. V17 profile library and backup internals

`ProfileBackup.h` is included after `validModel`, `validLabel`, feature floors and hashing functions are defined. `validModel` extracts the existing V16 loader validation without changing its acceptance criteria. `validBackup` additionally checks magic, dimensions, sample rate/window/hop, exact native layout sizes, checksum, finite model values bounded in magnitude, fitted feature/temporal scale floors, name syntax, and optional enabled-scale validity/model hash. The fixed format is little-endian 32-bit IEEE-754/native ESP32-compatible structure layout, not a generic interchange format. The host measured `sizeof(ProfileBackup)=3776` and `BACKUP_TEXT=7552` lowercase hex characters (decoder also accepts uppercase). Model and scale records are copied as native bytes; no normalization or retraining occurs during import. A future ABI or feature change requires a new magic/schema and migration implementation.

The `names17` NVS key stores a 136-byte host-measured `ProfileNames` record (magic, four `ProfileName` values and checksum). Names are bound by slot and hash of baseline model bytes; missing, incompatible or invalid names fall back to numeric labels. A name save failure restores prior RAM name for rename. Erasing normal profiles clears metadata and attempts to persist the empty name record. Existing keys and partition layout are unchanged.

The audio loop owns fitted models, scale data and metadata. `refreshProfileCache()` publishes a read-only cache after setup, fit, reset or profile edit. Four backup copies consume 15,104 host bytes in static RAM, plus pending/dispatch buffers, static hex response, view/metadata and temporary stack allocations. Export copies one cached backup under `snapshotMux`, checking boot/revision and update state, then encodes and sends outside the lock. The web task validates and stages a bounded decoded backup in the existing command queue; the audio loop copies it into an independent dispatch buffer before releasing that queue. No per-frame model hashing was added. Measure internal heap, largest block, ADC interruptions, stack high-water marks and HTTP request sizes on target.

`executeProfile` rechecks boot/revision and eligibility. A byte-identical fitted model is rejected; same hash alone is not considered equality. Append-only placement preserves existing profile identities and histories. Import saves scales first, then the legacy model store. If either fails, RAM is restored; a successful scale write followed by failed model write can leave an extra scale entry that the loader ignores. Names are saved after the model. Result 5 means fitted model saved, name persistence failed. This sequence is not an atomic multi-key transaction; actual NVS recovery under power loss remains untested. The current global sensitivity is retained. Newly imported models initialize working copies and drift state, and get no historical observations.

| Method | Endpoint | Parameters / result |
| --- | --- | --- |
| GET | `/api/profiles` | JSON `boot`, `revision`, `sequence`, `result`, `error`, `profiles` array of `name`, `hash` |
| GET | `/api/profile-backup` | `id` (1-based), `boot`, `revision`; exact hex text attachment or 400/409 |
| POST | `/api/profile` | URL-encoded `token`, `boot`, `revision`, `op=rename`, `id`, `name`; or `op=import`, `backup` (exact hex length) |

POST returns 202 for queued, not persisted; 400 malformed, 403 invalid token, 409 busy. A later `/api/profiles` response increments sequence: 1 success, 2 unavailable/duplicate/full, 3 write failure, 4 stale boot/revision, 5 model saved but name save failed. Profile revisions change on fit/reset/successful edit; the dashboard polls the library separately at about 1 s intervals. Controls are disabled while stale/offline or ineligible. Transport is trusted local AP HTTP, not an authenticated backup signature, TLS or a hardened upload service. The WebServer library parses request bodies before the application length check; actual memory/HTTP limits require target testing. Never expose the AP/API to the internet.


## 12. V18 evaluation subsystem

`Evaluation.h` is included after the math, integer and memory headers. It defines `EvalTrial`, `EvalTotals`, `Evaluation` and the compact `EvalView` used in `Snapshot`. `EVAL_LIMIT=32`, `EVAL_HOPS=3750`, `EVAL_BINS=9`. Completed rows are append-only until explicit reset or reboot. The state is volatile and independent of all fitted and archived structures. Host ABI sizes: 956 bytes for `Evaluation`, 136 bytes for `EvalView`; `Snapshot`/temporary copies and a 4 KiB CSV response buffer also consume RAM/stack. No per-frame allocations, flash writes, additional FFTs or inference are introduced.

`processFrame()` calls `evaluation.record(score,alarmActive)` immediately after primary alarm hysteresis/event handling on valid monitoring frames, before condition/adaptation logic. `record()` performs a bounded histogram update and counts alarm frames, the zero-based first alarm hop, and peak raw score. Live counts are separate from totals; `finish()` commits only nonempty completed trials to the session totals and trial array. At 3,750 hops `record()` auto-finishes. `endEvidence()` calls `abort()`, which increments the discarded count and clears live state, including upon clipping/nonfinite audio, ADC stops or continuity resets. Nonfinite or negative detector scores also abort directly. Profile selection may change naturally during evaluation; the fitted library and adaptation settings may not change while running. The maximum session size is 120,000 valid hops and each histogram count/latency sum is bounded by that limit. Aborted count saturates at UINT32_MAX.

The audio loop owns mutation. `snapshotMux` protects evaluation updates and copies for the HTTP task; `publish()` copies the compact view and snapshot together. `serveEvaluationCSV()` copies state once under the same lock, then serializes outside it. Real-time overhead, stack usage, and maximum status response capacity need actual target measurement. `serveStatus()` used an 8 KiB buffer in V18 (10 KiB since V26) and explicit overflow rejection; mock tests pass with a full event archive and V18 fields. Automatic archive/long-history writes defer while `evaluation.live.label` is nonzero to avoid deliberate acquisition interruption. Manual commands, cluster edits, and profile edits are rejected while a trial is active. The trial does not suppress alarm logic or historical event generation. Config-changing commands between trials invalidate continuation, conservatively including unsuccessful attempts, but preserve completed rows until explicit reset. Metadata-only renames and automatic saves between trials need not invalidate; there is no attempt to detect a changed physical microphone or test setup. Evaluation requires paused adaptation but does not force baseline rollback; use `b` before a fixed-baseline experiment.

### API additions

`GET /api/status` now also returns `evaluation: {label,frames,count,aborted,threshold,invalidated,totals:[normal,abnormal]}`. `label=0` idle, `1` normal, `2` abnormal. `frames` is live progress only, `count` is completed trials, `aborted` includes incomplete trials, and `threshold` is the session's raw score threshold. Each totals object includes `trials`, `frames`, `alarms`, `detected`, `latencyHops`, `bins` (nine counts). `detected` means any active alarm within a completed trial. `latencyHops` sums zero-based first alarm indices over detected trials in that class. Histograms use score/threshold with 0.5-wide bins up to 4, final open-ended bin >=4. No unknown-data imputation. Stale/disconnected UI hides numeric measurements rather than presenting zeros.

`POST /api/control` uses the existing token and single command queue: `u` start normal, `v` start abnormal, `y` finish and `z` reset. Start requires fresh valid monitoring, no alarm, no collection/fitting, paused adaptation, space, and an eligible session. `y` rejects an empty/no active trial (an empty trial is aborted); `z` rejects an active trial. Control result 1/2 is acknowledged via `commandSequence`/`commandResult`; HTTP 202 is only queue acceptance. Commands are handled on the acquisition loop boundary, not a measured physical onset. AP trust assumptions remain unchanged. Evaluation controls use the existing pending command mechanism; backend checks remain authoritative.

`GET /evaluation.csv` is read-only and returns completed rows in order, not active/aborted rows or histograms. Schema: `boot_id,trial,label,start_uptime_ms,frames,alarm_frames,first_alarm_hop,peak_score,threshold`. First alarm is blank if never active; otherwise zero-based. Threshold remains fixed for completed rows in one session, even after invalidation. `start_uptime_ms` is command acceptance uptime (wraps); it is not a UTC timestamp or precise ADC sample timestamp. Boot ID does not distinguish resets of the evaluation session within one boot. CSV contains no waveform. The separate standard-library Python analysis tool checks fields and computes the additional metrics from one session; use experiment notes for model/hardware and discarded-trial metadata.

### Tests and remaining validation

`tests/run_tests.sh` compiles against mocks, verifies known counts/bin boundaries, capacity, automatic completion, missed detections, abort/reset, invalidation, HTTP gating, integration with actual `processFrame()` using synthetic ADC input, CSV/JSON parsing, and the offline tool. `tests/browser_test.py` uses simulated telemetry and tests metrics, control state, completion, invalidation, mobile layout and offline display. Tests demonstrate arithmetic and behavior, not detection accuracy. No ESP32 compiler or hardware test was available. Real-world evaluation needs independently labeled acoustic observations, repetitions, stable setup, measurement of physical onset if required, recorded configuration and a held-out test protocol. Do not tune threshold on the final test and then claim independent evaluation.


## 13. V19 spectral telemetry

`SpectralAnalysis.h` defines `SpectralAnalysis` and `SpectralView` after the sketch's DSP constants. `features()` passes the existing positive FFT-bin power array into `spectral.update()` after its construction. This is read-only on the power array and the 15-element feature vector is unchanged. The state owns one previous normalized 256-float array plus the current view and readiness flag. Host sizes: 1,072 bytes state, 44 bytes view. The extra view is copied into each `Snapshot` and also temporarily used in HTTP serialization. No allocation or persistent record is introduced. The entropy loop can perform up to 255 logarithms per usable frame; profile actual feature-extraction latency and ADC overflow on target before deployment. No real-time speed guarantee is made.

The audio loop owns mutation. `endEvidence()` resets the descriptor state; quiet, clipped, invalid spectrum, nonfinite features and collection/no-profile paths also reset it. `publish()` copies the view only for valid monitoring frames, inside the existing snapshot publication flow. `serveStatus()` clears the exported view when the snapshot is invalid or stale. `ready` and `fluxReady` are distinct; consumers must not interpret zero placeholders as measurements. The browser displays dashes when unavailable and handles disconnects without retaining the last value.

`GET /api/status` adds an object of this shape (illustrative values):

```json
{"spectral":{"ready":1,"fluxReady":1,"centroidHz":1250,"bandwidthHz":430,"rolloffHz":1800,"dominantHz":1000,"entropy":0.37,"flux":0.11,"shares":[0.12,0.73,0.11,0.04]}}
```

Frequencies are in Hz, entropy and half-L1 flux are dimensionless in [0,1], and shares are fractions, in order of increasing frequency. Independent rounding may affect the sum in JSON. No changes to `Model`, SA17, threshold calibration, `ScaleStore`, event or history storage, or any CSV schema. Test exact synthetic distributions and actual FFT tones with `tests/run_tests.sh`; the browser tests verify live, warm-up, unavailable, stale and disconnected UI using simulated telemetry. Actual ESP32 compilation and timing are outstanding.


## 14. V20 reliability and target build

### Ownership and recovery

`Reliability.h` contains saturating boot-local counters and unsigned elapsed-time retry logic. `reliability`, `adc` and `adcStarted` are owned by the Arduino audio task. `releaseADC()` stops only a handle marked started; after a successful stop it deinitializes the handle. Failure preserves the appropriate ownership state; a new handle is not allocated until cleanup succeeds. `startADC()` checks every driver stage and schedules a retry on failure. `recoverADC()` records the logical failure, ends evidence, requests teardown and schedules a retry. The loop returns without reading while unavailable; it publishes invalid telemetry and delays 50 ms between checks. Successful driver initialization clears the timeout streak and increments starts. Normal save/fitting commands may stop and start acquisition directly; scheduled retries use the one-second backoff. Stop/deinit faults during a routine operation do not make that operation a transactional flash update; inspect the operation acknowledgement and ADC status separately.

The read path checks driver errors, consecutive empty/timeout reads (3), byte count alignment/bounds, channel/unit and overflow counters. Overflow and packet faults use ESP_OK (0) as their synthetic code, distinguished by stage. The first timeout also invalidates evidence. Recovery is not a hardware reset and cannot guarantee that a permanently failed driver becomes usable. No new watchdog policy is installed. The existing allocation-failure boot halt is unchanged.

### Telemetry contract

`Snapshot::reliability` is copied under the existing snapshot mutex with all other audio-owned state. The web task calls `uxTaskGetStackHighWaterMark(nullptr)` in `serveStatus()` on itself; the audio task samples its own mark during the roughly one-second heap-health update. On ESP-IDF these values are bytes, not upstream FreeRTOS words; see [Espressif RAM guidance](https://docs.espressif.com/projects/esp-idf/en/v5.4.2/esp32s3/api-guides/performance/ram-usage.html). A watermark is a historical minimum, not current usage; the web sample does not include work occurring after measurement. Heap minima are sampled, not allocator-wide instantaneous minima. `esp_reset_reason()` is captured at startup; see [system APIs](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/misc_system_api.html).

`/api/status.reliability`: `running`, `retryPending`, `failures`, `recoveries`, `attempts`, `starts`, `timeoutStreak`, `lastStage`, `lastError`, `lastFaultMs`, `minInternal`, `minLargest`, `loopStack`, `webStack`, `resetReason`. Booleans serialized as 0/1; time in boot-local ms; bytes for heap and stack. Stage enum: 0 none, 1 allocate, 2 configure, 3 callback, 4 start, 5 stop, 6 deinit, 7 read, 8 timeout, 9 overflow, 10 packet. `failures` counts individual faults; `recoveries` counts explicit acquisition recovery requests; `attempts` counts scheduled retries; `starts` includes routine successful starts. Counters saturate, and reset at reboot. Stale/disconnected UI hides values. No NVS changes or per-frame hashing.

### Reproducible target build recipe

Install Arduino CLI, then run `bash tools/build_esp32.sh --install` once, and `bash tools/build_esp32.sh` for subsequent builds. The script pins Arduino ESP32 3.2.1 (chosen for reproducibility, not a claim that it is latest) and selects ESP32S3 Dev Module, QIO 80 MHz, 16 MiB flash, OPI PSRAM, 240 MHz CPU, custom partition scheme, loop core 1 and hardware CDC. Board menu identifiers are from [the pinned core boards.txt](https://raw.githubusercontent.com/espressif/arduino-esp32/3.2.1/boards.txt). `BUILD_DIR` can select an output directory outside the sketch; default is a fresh temporary directory. The script checks app binary size against 4 MiB. It never uploads or erases. Arduino CLI and the actual toolchain were unavailable here, so neither the target build nor binary-size check has run. The script syntax and missing-tool diagnostic were checked.

`tests/reliability_test.cpp` runs independent mock driver fault injection with ownership assertions. Run `bash tests/run_tests.sh` and optionally `python tests/browser_test.py` (Playwright/Chromium). Mock tests cannot substitute for real SDK headers, actual ADC DMA interrupts, watchdog stress, flash concurrency, real memory or timing measurements. See user guide for hardware validation checklist. All earlier model structures, ADC sampling constants, partitions, storage and SA17 formats are retained.


## 15. V28 source architecture and development workflow

V28 replaces the former single translation unit assembled from 18 ordered private headers. Each `.cpp` below has a single set of definitions and explicitly includes its required declaration headers. Shared mutable state remains visible to cooperating modules, so this is not yet a completely dependency-injected library. Do not copy model stores or large buffers merely to make a new module; first establish ownership and task boundaries.

| Source(s) in `src/firmware/` | Responsibility |
| --- | --- |
| `Config.h`, `Types.h`, `State.h/.cpp` | Constants, record ABI guards, declarations and remaining orchestration state |
| `Acquisition.cpp`, `Runtime.cpp` | Private ADC handle/DMA/recovery/packet polling; startup and loop scheduling |
| `NumericAndDspInit.cpp`, `FeatureExtraction.cpp` | Tables, packed FFT, Mel features and descriptive observers |
| `AdaptiveModel.cpp`, `ModelFitting.cpp`, `TrainingWorkspace.cpp` | Autoencoder, adaptive guards, fit orchestration, PSRAM training rows |
| `TemporalModel.cpp`, `PredictorModel.cpp`, `RecurrentModel.cpp` | Separate temporal difference, AR(2) and recurrent predictors |
| `DriftCalibration.cpp`, `MultiscaleModel.cpp` | Drift, held-out calibration and multiscale advisory models |
| `ModelStorage.cpp`, `ProfileBackup.cpp`, `ProfileCommands.cpp` | Persisted models, backup codec, metadata, model lifecycle |
| `EventArchive.cpp`, `Condition.cpp`, `LongHistory.cpp` | Events, minute condition rows and persistent observation history |
| `FrameProcessing.cpp`, `Snapshot.cpp` | Per-frame scoring, state transition and synchronized telemetry publication |
| `Commands.cpp`, `CommandMailbox.cpp` | Audio-task command execution and synchronized one-slot cross-task queue |
| `HttpApi.cpp`, `StatusApi.cpp`, `ExportApi.cpp`, `ControlApi.cpp`, `ProfileApi.cpp` | Server/formatter, status JSON, CSV/history, request parsing and profile reads |
| `Network.cpp` | Access point and web-task routing |

### Ownership and dependency rules

- `Acquisition.cpp` alone owns the ADC driver handle, started flag, overflow-handled counter and aligned DMA packet buffer. `pollAudio()` consumes one bounded packet and calls `processFrame()`; `Runtime.cpp` handles scheduling and recovery gating. `adcOverflows` remains a shared ISR counter for diagnostics and host tests.
- `FeatureExtraction.cpp`, training, storage and observer modules own their respective arrays and records; definitions live once in `.cpp` files. `State.h` still exposes shared externs because the audio loop uses cooperating models. `Config.h` and `Types.h` are independent of Arduino-specific platform includes. Header-only observer classes use explicit includes. Further encapsulation can replace shared state with narrow data views, but preserve task ownership and memory constraints.
- `copySnapshot(Snapshot&)` copies the existing publication under `snapshotMux` (no network/flash calls in the critical section). HTTP status and event CSV use this boundary; other exports continue taking their own synchronized data copies. The web task calls `queueCommand`, `queueLabel` or `queueProfile`; the audio task calls `dispatchPendingCommand`. Payload and tag are committed under the same lock, then consumed before mutation outside the lock. HTTP 202 is queued, not applied. The slot is not a general concurrent command queue.
- `LongHistory.h` and `ProfileBackup.h` now provide declarations, storage types and the reusable ring-compaction template; their state and non-template implementations compile once in the matching `.cpp` files. Fixed persisted size guards deliberately fail compilation on an incompatible ABI. Do not silently relax these checks; create and test a versioned migration.
- The bounded formatter uses integer capacity accounting; HTTP status, event CSV, condition CSV, long history and evaluation exports reject capacity exhaustion with HTTP 500. The successful payload schema is unchanged. The event CSV overflow check is new in V28.

### Dashboard source workflow

1. Edit `web/dashboard.html`, then run `python3 tools/embed_dashboard.py`. Check in both files; `--check` verifies exact generated bytes. The browser test reads the editable source and verifies V29 branding and the inherited functionality. The device serves the generated page from `PROGMEM` without filesystem upload or external assets.
2. Run `bash tests/run_tests.sh`. The script compiles each source into its own object once, links separate smoke, regression, reliability and modularity executables against the same objects, checks API/CSV output; separately run `python3 tools/check_refactor.py --headers` to compile every header independently. `Internal.h` permits white-box tests to access shared state without including implementation files.
3. Run `python3 tests/browser_test.py` for mocked desktop/mobile tests. Run `python3 tools/compare_v27.py /path/to/SoundAnomalyV28` for a separately compiled deterministic fit and 512-frame trace with byte comparison of fitted store, scale sidecar, backup, archive, status/profile JSON and event CSV. It compares specific host scenarios, not every possible real signal or flash interruption.
4. Run `python3 tools/benchmark_host.py /path/to/SoundAnomalyV28` for five-batch host timing; V25–V27 are also supported. The legacy amalgamation include is used only conditionally by cross-version test tools. The V21 manifest is historical and not used by V29 checks.
5. Run `bash tools/build_esp32.sh` with the pinned Arduino core and verify on the intended board. No target compile or physical hardware run is claimed in this release. See [ROADMAP.md](ROADMAP.md) for acceptance gates.

## 16. V22 acoustic effects implementation

`AcousticEffects.h` is a header-only observational module. `FeatureExtraction.cpp` owns one `AcousticEffects effects` instance (declared in `State.h`) and includes `EffectsView` in the synchronized `Snapshot`. `features()` passes the existing FFT powers and RMS/crest to `effects.update()`. It neither modifies the powers nor writes any model or trained feature. `endEvidence()` and invalid/training frame handling reset both spectral and effects state. The snapshot is copied only when valid; `serveStatus()` also clears unavailable values for stale telemetry. No new flash keys or commands. V29 checks the independent-module layout instead of the historical ordered-fragment manifest.

The 204-byte host-measured state includes a 32-float log-RMS ring, tonal anchor/last value, counters and a 40-byte view. The snapshot adds an `EffectsView` (40 bytes before enclosing alignment). Update performs a linear positive-bin scan, up to three peak logarithms, envelope level calculations, and after warm-up at most 13 lag correlations (sum of overlap lengths = 286 products per product series). No additional FFT, raw audio storage, dynamic allocation or model inference. Actual cycles and stack/heap headroom must be measured on target. The original 8 KiB status formatter remains bounded; the inherited full-archive JSON test passed with the additional fields, but extreme target values need testing.

`/api/status.effects` fields: `ready`, `toneReady`, `shiftReady`, `repeatReady`, `levelReady`, `modulationReady` (0/1), `toneHz`, `concentration`, `shiftHz`, `shiftRate`, `levelChangeDb`, `crest`, `modulation`, `repetition`. Consume readiness flags before numeric values; zeros for unavailable measurements are not observations. Peak neighborhood power is zero for edge peaks; tone estimate requires both adjacent bins positive and at least 65% of total power in the three bins. Reject tone continuity when the new estimate differs by more than two FFT bin widths. Continuity is heuristic, not source identification. The held shift spans eight hop intervals (nine frames for initial estimate). Envelope correlation uses globally centered log-RMS values with overlap-specific normalization and returns the maximum nonnegative similarity; stationary envelopes suppress correlation when variance is <= 1e-4. Browser history uses existing `samples` and a shared time-window selector; missing data break plotted lines, but gaps between polls may be invisible.

Tests in `tests/test.cpp` cover steady tones, exact synthetic log-parabolic rising/falling peaks, broadband rejection, level gain, repeated/constant envelopes, nonfinite and unavailable inputs, and integration with the Hann/FFT path. The Python JSON checks cover fresh/stale status and the browser suite covers availability, signed shifts and warm-up. Neither these synthetic tests nor the dashboard validate motion, echoes, sonar, or improved anomaly detection in real environments. No range, velocity, localization or active probing is implemented.


## 17. V23 profile lifecycle implementation

`ProfileBackup.h` extends the volatile `ProfileEdit` queue with `ProfileAction` and `expectedHash`. `ProfileBackup`, `Model`, `Store`, `ScaleStore`, `ProfileNames`, `LongStore` and the archive binary schemas are unchanged. The static rollback buffer in `executeLifecycle()` holds one `Model` (approximately 3.3 KiB on the host ABI). The HTTP queue, copied command and response stack must still be measured on target. No additional frame processing or heap allocation is introduced.

POST `/api/profile`: retain `op=rename` and `op=import`; add `op=replace` and `op=delete`. Both require `token`, `boot`, `revision`, `id` (one-based), `hash` (unsigned decimal), and `confirm=RESET_HISTORY`. Replacement additionally requires the same exact-length hexadecimal `backup` as import. HTTP 202 is a queued request, not completion. The audio task rechecks identity, pause, alarm, collection/fitting, active evaluation, and model-storage error status. It rejects a duplicate replacement including the selected model itself, non-tail deletion and deletion of the sole remaining profile. Legacy import/rename behavior remains intact.

`executeLifecycle()` in `src/firmware/ProfileCommands.cpp` stops acquisition and erases both long-history checkpoints before mutating the model library. If this fails, return 6 with unchanged fitted model; `eraseLongHistory()` may already have cleared RAM and one flash slot. On success reset minute history and invalidate evaluation. Copy the old model to a static rollback buffer, mutate only the selected slot (decrement count for tail deletion), and write the checksum-protected fitted store. If this write fails, restore the model/count/checksum in RAM and set `modelSaveError` (result 7). History is not restored. On success, update sidecar scale and name metadata, reset replaced working model and drift state, increment revision, and restart ADC. Old metadata is bound to the fitted model hash and should be ignored on reload when incompatible. A failed scale or name save returns 8, not success. NVS writes are separate transactions; physical power-cut behavior is unverified. The event archive is not modified; exported event profile numbers denote historical slot positions and cannot uniquely identify models after reuse. This describes the retained V23 full-reset path; V27 adds the selective path below.

`/api/profiles` retains the existing JSON schema, with additional `result` values 6, 7 and 8. `profile17Send` and `profile17Controls` in `web/dashboard.html` implement the confirmation, matching identity and disabled states. The server and audio-task checks are authoritative; browser controls are a usability measure. Generate `DashboardPage.cpp` after HTML edits. Host tests exercise lifecycle guards, failure outcomes, persistence and existing numerical behavior. Chromium tests use simulated telemetry; actual target compilation and NVS behavior have not been tested.


## V24 — Browser-local analytics

The new implementation lives in `web/dashboard.html` and is embedded using `tools/embed_dashboard.py`. `renderCharts()` calls `renderAnalytics()` after the existing plots. `analyticsFamilies` maps each descriptor to its nested `/api/status` field, readiness predicate, and optional scaling factor (100 for power shares). `analyticsValue()` rejects invalid, stale, unavailable and nonfinite fields. No API additions or ESP32-side accumulation.

`analyticsRows()` filters the existing 120-second / 600-entry bounded `samples` array. Charts use browser timestamps, break at invalid data, >1.3 s gaps, boot, profile or threshold boundaries. The matrix uses pairwise complete observations from the current boot/profile/threshold; minimum count 8 and centered sum of squares >1e-12. Its context requires a fresh valid status and matching profile library boot ID. `renderProfiles17()` clears browser history when the polled library's ordered model hash list or boot changes. This is asynchronous: it cannot establish exact hardware model identity at every status sample. A profile name change alone does not clear history. `analyticsCsv()` emits numeric fields with missing values blank; the browser Blob download adds no server traffic. The main status loop and legacy endpoints remain unchanged.

Tests in `tests/browser_test.py` exercise exact positive/negative correlations, constant and short-series rejection, readiness, series selection, time bounds, local CSV, navigation and stale/disconnected behavior. The inherited host suite checks the unchanged firmware. Browser overhead and target image size must still be measured on target.


## V25 — HarmonicAnalysis.h (historical implementation)

The new `HarmonicAnalysis` instance and its `HarmonicView` live in `State.h`. `features()` calls `update(power,usable)` after V22 effects using the same read-only 256-element power buffer (bins 1–255 included). `endEvidence()` and invalid/training frame handling reset the instance. `publish()` copies the view through the existing snapshot mutex; `/api/status` serializes it only when the snapshot is valid (otherwise zero fields with readiness false). No model, profile backup, archive, NVS record or partition structure changes.

The algorithm scans local maxima in bins 4–64 (61 possible candidates) with a 6% fundamental-band gate. Log-parabolic interpolation is used when neighboring bins are positive and curvature is negative; otherwise bin center. The interpolated candidate must be in [4,64] bins. Six disjoint three-bin windows are evaluated, stopping before a window would cross the spectrum boundary. Require a local peak and at least 1% of total power in each matched window, and at least 65% combined coverage; the fundamental itself must meet 6%. A higher candidate replaces the current best only if coverage improves by more than 0.02. No search for absent fundamentals. Eight consecutive candidate estimates produce population coefficient of variation, restarting after invalid input or a jump exceeding two FFT bins. All loops bounded; no heap allocation and no additional FFT. Host `sizeof`: instance 92 bytes, view 52 bytes; additional snapshot copies, response text and temporary stack overhead not included. Logarithms and scans cost CPU time, so inspect performance and stack watermarks on target.

API `harmonic`: `ready`, `deviationReady`, `stabilityReady`, `count`, `fundamentalHz`, `coverage`, `bandRatioDb`, `deviationPct`, `stabilityPct`, `shares` (six values). Coverage/shares are fractions; deviations are already percentages. Readiness is necessary to interpret fields; zero is not an unavailable marker. Deviation excludes H1 and requires an accepted overtone. The dashboard renders live values, a candidate-frequency history, and a harmonic percentage analytics family. `tools/embed_dashboard.py` regenerates the embedded page. Tests exercise exact spectra, stronger overtones, detuning, amplitude scaling, uniform spectra, nonfinite/quiet input, reset and the actual host FFT pipeline, fresh/stale JSON and mocked browser state/CSV. Actual ESP32 target compilation remains outstanding.

## V26 — Harmonic shape and shared DSP workspace

`SpectrumSummary.h` defines a validated positive-bin total and peak index. `features()` recovers the conjugate FFT pair `(k, FFT_HALF-k)` into two temporaries before overwriting either `re` entry; the midpoint is processed once. Bin zero is set to zero. The next frame overwrites every packed input slot before `fft()`. Do not read complex FFT values from `re` after recovery. Band/heat accumulation and total retain ascending bin order, with the original MFCC denominator and logarithms. A separate 256-float stack power array is no longer needed. Heat accumulation uses 32 floats. Shared validation/peak tracking runs during the existing aggregation pass, not three separate full scans. Public bool-based standalone descriptor updates still validate input via `SpectrumSummary::scan`; the summary overload is only for a matching validated frame. Spectral normalization uses one reciprocal, with division fallback for nonfinite reciprocal.

`processFrame()` passes `!collecting && store.count>0` to `features()`. Training/untrained frames reset descriptive state instead of performing spectral, effects and harmonic calculations that would be discarded; DSP features, plot bands and heat remain computed. Existing gap handling clears all three observers. No model or storage layout changes. Winning candidate selection is unchanged; overtone interpolations, band ratio and new metrics are computed only after selection. The new shape change uses the previous view, not another history buffer. Candidate jumps >2 bins invalidate both shape comparison and frequency stability. No per-frame heap allocation or extra FFT.

### Additive API fields

| `harmonic` field | Unit / readiness |
|---|---|
| `dominantOrder` | 1–6, lowest on ties; `ready` |
| `overtonePct` | 0–100 percent of matched power; `ready` |
| `centroidOrder` | 1–6 weighted index; `ready` |
| `changeReady` | Boolean 0/1; current and previous supported candidates within two bins |
| `changePct` | 0–100 percent total variation of normalized matched-power shapes; `changeReady` |
| `detunePct` | Six signed percent values; `ready` and corresponding `shares[i]>0`; H1 is 0 by definition. Unmatched entries are serialized as zero but unavailable. |

All original keys remain; stale/invalid snapshots serialize a zeroed view. The status buffer grows from 8 to 10 KiB to accommodate the added fields and long-uptime counters; full-archive and large-counter regression tests check parsing and size. This adds 2 KiB to the status-handler local buffer, not the allocated 20 KiB web task stack; verify its remaining watermark on hardware. `historySample()` retains only plotted/exported values from the latest API object; full response remains available as `latest`. Signed detuning uses a symmetric chart axis and blank CSV cells for unmatched bands. The browser caps history at 600 rows and 120 seconds as before. Regenerate `DashboardPage.cpp` with `python3 tools/embed_dashboard.py` after edits.

Host ABI sizes: harmonic state 136 B (was 92), view 96 B (was 52), enclosing snapshot 2,376 B (was 2,328). GCC `-O2 -fstack-usage` reports 560 B vs 1,408 B for `features()` itself, excluding deeper call frames and target differences. This is not a reduction in allocated task stack or total static RAM. The V26 release benchmark used V25 as baseline. In V28, run `python3 tools/benchmark_host.py /path/to/SoundAnomalyV28` (V25 and V26 also supported) to build both projects in temporary directories, using identical 32-frame synthetic audio and median of five 12,000-iteration batches. Monitoring includes observers; training mode in V26 excludes them. Do not extrapolate host timings to Xtensa. Confirm hardware build, 16 ms worst-case latency, stack high-water marks and free heap on the intended board before deployment.

## V27 — Pattern observer and selective history preparation

`PatternClassification.h` defines a four-byte `PatternView` (host ABI: `bool ready`, `uint8_t kind`, `candidate`, `streak`), with codes 0 unavailable, 1 tonal, 2 harmonic, 3 broadband, 4 transient, 5 modulated/repeating, 6 mixed. `features()` calls `pattern.update(spectral.view,effects.view,harmonic.view)` after the three existing observers; `endEvidence()` and invalid/training paths reset it. Invalid/nonfinite rule inputs clear state. The rules require no new FFT, audio buffers, heap allocation, learned data or persistence. `Snapshot::pattern` is copied only for valid frames; `/api/status` exposes `pattern:{ready,kind,candidate,streak}`, zeroed if stale/invalid. The 10 KiB status capacity is retained. The class code is not an ordinal measurement or probability; see MATHEMATICS for ordered rules.

The editable dashboard is `web/dashboard.html`. `historySample()` adds only the small pattern object to the existing capped (600 rows / 120 s) projection. `renderPatterns()` draws categorical points and computes six proportions from valid classified samples only. It also exposes unavailable count, evidence text and readiness; `patternCSV()` exports class names/codes without extra requests. The existing library hash-list invalidation clears local samples conservatively for all model changes, independent of persistent migration. The existing detuning chart now uses min-to-max tick labels.

For POST `/api/profile` replace/delete, `confirm=KEEP_OTHER_HISTORY` sets `ProfileEdit::keepOtherHistory`; the older `RESET_HISTORY` selects the original all-history erase. Missing/invalid confirmation is rejected. All existing token, revision, boot, expected-hash, pause, alarm, fitting, duplicate, evaluation and tail-slot guards remain. `executeLifecycle()` stops ADC before migration and commits the fitted edit only after history preparation succeeds.

`migrateLongHistory(i)` copies the current audio-owned `LongStore`, compacts each ring in chronological order with `removeProfileRows`, clears vacated logical records and the selected slot’s hash/partial accumulators, increments generation, recomputes checksum, validates and writes the alternate existing NVS key. Readback must exactly match and pass `validLong`. Only then is the older key removed; the verified copy is published under `snapshotMux` even if removal failed, and the model edit is refused unless both operations succeeded. On write/verification failure RAM remains unchanged and result 6 reports the failure. No lock is held during flash operations. After successful preparation `migrateCondition(i)` preserves unaffected completed rows and summaries but discards a live interrupted minute. Model write failure (7) restores fitted RAM, not removed history; partial scale/name failure (8) retains the committed fitted edit. After success the one sanitized checkpoint has no reference to the outgoing hash; the next ordinary checkpoint recreates redundancy. A power cut before the model write may leave the old model with its history already removed; after commit the sanitized history is compatible with the new model. This is a designed ordering, not a hardware-tested transaction. Erase-all/legacy paths remain unchanged. There are no new persistent keys and unused ring data is not a secure flash erase.

Validation includes wrapped mixed-profile rings, preserved unrelated partials and summaries, old-slot removal failure, checkpoint/model writes failing, successful replacement/deletion, reload, stale identity checks, and inherited regressions. Use `bash tests/run_tests.sh`, `python3 tests/browser_test.py` and `python3 tools/benchmark_host.py /path/to/SoundAnomalyV26`. Inspect the actual target’s audio/web stack high-water marks and flash behavior before production use. Selective checkpoint preparation temporarily uses two `LongStore` stack objects, similar to the existing save path; it runs while acquisition is stopped, not per frame.


## V29 — Symbol isolation, safer primitives and hardware-free replay

Every project-owned production type, constant, global and function is scoped to `soundanomaly`, including header-only observers and generated `PAGE`. Keep standard/system includes **outside** the namespace. Never add a `using namespace soundanomaly` directive to a production header or source; test-only code may use one. The Arduino sketch intentionally retains global `setup()`/`loop()` and calls qualified runtime entry points. The V28 global `bool alarm` collided with the POSIX `unsigned alarm(unsigned)` declaration; V29 calls the state and snapshot field `alarmActive` while preserving the JSON key `alarm`. `FEATURE_DIM=15` replaces `F`, eliminating an ambiguous name shared with Arduino's function-like `F(...)` macro; `FS` and other project dimensions are namespaced. Namespace isolation prevents declaration/link conflicts but not macro expansion. Members like `Model::time` and `ConditionWindow::index` are not global C identifiers and are harmless. Math finite checks use `std::isfinite` explicitly.

`tests/run_tests.sh` force-includes real Linux `<unistd.h>` and enables format diagnostics. `tools/check_symbols.py` inspects strong global definitions in the 29 core objects, dashboard object and Arduino wrapper, permitting only the namespace and two entry points. Compiler-generated weak symbols and SDK-only macros are outside this audit. `tools/check_refactor.py --headers` also checks individual headers and combined header order with representative Arduino macro and C/POSIX declarations. Run with both `CXX=g++` and `CXX=clang++`; `SANITIZE=1` enables ASan/UBSan and non-recovering undefined behavior checks. Host critical-section and NVS mocks remain simplified, not a proof of SMP or actual flash safety.

`allocateWorkspace()` now rejects a second successful allocation and invalid capacities before calling the allocator. The allocation remains boot-owned with the same region sizes. `parseU32()` rejects null/empty, nondecimal and overflow input without committing a partial output. `pollAudio()` copies each SDK result into a typed record before accessing fields, avoiding a typed dereference of an unconstructed object in the byte buffer. The compile-time result-size guard must be checked by the eventual target build. `appendJson()` carries a GCC/Clang printf-format annotation. None of these changes alter valid frame arithmetic, ABI or serialized field names.

The host replay harness builds the same production sources, injects valid ADC packets into `tests/mock/esp_adc/adc_continuous.h`, calls `firmwareLoop()`, trains the shortest profile, pauses adaptation, then feeds the independent monitoring stream. It simulates time by consumed sample count; fit delays, checkpoints and driver recovery remain governed by the mock. The replay CSV includes one row per packet and blank values when no fresh valid frame/readiness exists. The offline explorer is **not** embedded in the ESP32 dashboard, so it adds no embedded asset or task memory. See the user guide and `tools/replay_audio.py --help`. The bundled synthetic CSV is a recorded host run, not a performance or accuracy benchmark.

Optional `.github/workflows/host-validation.yml` covers compiler matrix, sanitizers, headers and both Chromium suites. The separately triggered target-compile workflow uses the pinned existing Arduino core script, checks the 4 MiB image bound and publishes compile output without flashing anything. These workflow definitions have not been executed in a hosted runner. Physical qualification is deferred; the roadmap prioritizes further simulation, persistence fault injection and dashboard/data work.
