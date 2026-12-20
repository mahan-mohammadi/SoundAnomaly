# User guide — SoundAnomaly V29

If you do not have the ESP32 or Arduino IDE, start with [Offline replay without hardware](#offline-replay-without-hardware). Sections about physical deployment are for future reference.

## 1. What the device does

The microphone measures environmental sound. The ESP32 learns a description of normal acoustics during initial training, then compares incoming sound to that description. A high score means the observed sound differs from learned patterns; it is not a probability that equipment is faulty. Multiple normal operating modes can be learned separately. No internet connection or labeled training corpus is needed. The device stores model parameters, recent event summaries and fingerprint groups, not raw recordings.

Use the monitor for experiments with fans, motors, pumps and other ordinary acoustic environments. It cannot identify causes automatically or guarantee that a fault will be detected. Do not rely on it for safety-critical monitoring. Install the microphone without obstructing equipment, and do not touch live or moving machinery.

## 2. Hardware and installation (optional deployment)

- ESP32-S3-WROOM-1-N16R8 development board: 16 MB flash, 8 MB Octal SPI PSRAM. A bare module needs its own regulated supply, decoupling and boot circuitry; this guide assumes a development board.
- MAX4466 analog microphone amplifier, short wiring and USB data cable.
- Wiring with board powered off:

| MAX4466 | Development board |
| --- | --- |
| VCC | 3.3 V |
| GND | GND |
| OUT | GPIO4 / ADC1_CH3 |

Use the board's GPIO numbering, not module pad numbers. Keep the analog signal within the board's ADC input range. GPIO35–37 are associated with Octal PSRAM on this module variant; consult the board pinout and official datasheet before adding peripherals.

Extract the entire `SoundAnomalyV29` folder, preserving `src/firmware` (all `.cpp` and `.h` files), `Firmware.h`, `DashboardPage.cpp`, `DashboardPage.h`, all existing component headers and `partitions.csv`. Open `SoundAnomalyV29.ino` in Arduino IDE and install the ESP32 Arduino core 3.x from Espressif. Set 16 MB flash, QIO 80 MHz, OPI PSRAM, 240 MHz CPU and the correct board/USB settings. Keep `partitions.csv` in the sketch directory. Verify the build recognizes the custom partition table. Back up data before flashing; do not erase flash if preserving existing profiles. If upload or boot fails, consult the development board documentation. Open Serial Monitor at 115200 baud.

## 3. First training

With no saved profile, collection begins automatically. Put the microphone in its intended position and operate equipment normally. Do not deliberately introduce abnormal sounds during normal-profile collection. Include representative speeds, loads and normal background sounds; separate profiles are useful for distinct operating modes. Training pauses monitoring, including when adding a profile.

| Accepted audio | Rows | Fit / residual / final |
| --- | ---: | --- |
| 38.4 s | 1,200 | 800 / 200 / 200 |
| 2 min (default if available) | 3,750 | 2,500 / 625 / 625 |
| 5 min | 9,375 | 6,250 / 1,563 / 1,562 |
| 10 min | 18,750 | 12,500 / 3,125 / 3,125 |

Durations count accepted nonoverlapping 32 ms audio windows; rejected data and fitting extend wall-clock time. Select a duration on the dashboard and choose Learn profile or Restart collection. Restart discards incomplete data. Cancel works only when at least one profile already exists. Four profiles maximum. The chosen duration is not persisted as a user preference. The fitted models are saved automatically; check the flash indicator. If training is mostly quiet, some prediction models may be unavailable. Clipping and invalid features are rejected; adjust gain and check diagnostics. Use 5–10 minutes when possible, especially for the 4.096 s scale.

## 4. Connect to the dashboard

Join `SoundAnomaly-V29` with the password printed in Serial Monitor; open the local IP address (normally `http://192.168.4.1`). A phone may report no internet access; this is expected. Remain connected to the local network. The dashboard has no external assets, accounts or TLS. Any trusted AP member can read telemetry and send controls; do not share the password publicly.

| Area | Interpretation |
| --- | --- |
| Overview and score | Instant and smoothed score, threshold, active profile, total events. Default threshold 4.5. |
| Detectors | Static/AE, temporal, AR(2) and RNN evidence. Missing readiness means the detector lacks suitable recent context. |
| Spectrum and heatmap | Relative FFT power in bands, not calibrated dB SPL; browser history may miss short peaks. |
| Training | Collection progress, accepted/rejected/quiet data, fit stages, selectable durations. |
| Device health | ADC clipping, timeouts, overflows, heap, PSRAM, frame timings. 16 ms is the nominal hop budget. |
| Events | Last 24 recent entries with boot ID and uptime, peak score, duration, profile and group. |
| Changes across time | 256 ms, 1.024 s, 4.096 s ratios; ratio >=1 is advisory only. Insufficient calibration disables a scale. |
| Model health | Baseline and working scores, update/rejection/rollback counts, model locks. |

The live plot has 30/60/120 s browser-history selections; it is not a continuous device log. Stale or disconnected states indicate missing data, not a normal condition. A relative level is not a sound-level-meter reading. During flash saves, fitting and ADC recovery, monitoring is temporarily interrupted.

## 5. Name recurring sounds (introduced in V13)

When a primary anomaly ends, the device compares its averaged feature fingerprint with previous groups. It either matches a group, creates one, or remains unassigned. Interrupted events do not train groups. Up to 12 groups are retained; after capacity is reached unfamiliar events remain unassigned. Group counts can exceed the 24 recent-event limit.

1. Wait until a completed anomaly appears, then inspect Recurring fingerprints.
2. Select a group (A1, A2, etc.). Enter a descriptive name only when you have independently observed a plausible source. E.g. `Fan rattle` or `Motor hum`.
3. Use up to 24 ASCII letters, digits, spaces, dots, underscores or hyphens; start with a letter or digit. Blank clears a label. Labels do not certify a sound identity. Duplicate names are allowed; the A-number is the stable group identifier until the archive is erased.
4. Optionally select Freeze centroid. The group still accepts matching events and increases its count but its acoustic center does not move. Unfreeze to allow future updates. This is separate from autoencoder adaptation.
5. Press Save label & centroid while not training, fitting or in alarm. A save briefly stops ADC and restarts it. Wait for `Saved to flash.` Do not assume a queued request has saved.
6. Filter Events by group or unassigned/interrupted. Export CSV to analyze all retained completed events, regardless of filter. The export contains each event's current group label, not a historical snapshot of the name.

Nearest gap is the distance to the closest other group center; smaller values indicate similar centers. A gap <=3 means matching-radius regions may touch or overlap, not that any specific event was ambiguous. It is not a probability or classification accuracy. No merge/delete individual group feature is implemented. Editing labels or freezing centroids does not stop or suppress alarms.

If another client edited the archive, use Reload draft before saving. A failed write retains the prior metadata in RAM; verify the storage indicator. If connection is lost while saving, reconnect and verify before retrying. Editing is disabled while stale, disconnected, fitting, collecting or in alarm.

## 6. Sensitivity, learning and maintenance

Use + to raise the threshold (less sensitive), - to lower it (more sensitive). Test with normal operation and controlled, safe acoustic examples. Save changes explicitly with Save now. Threshold changes alone cannot make an unrepresentative training dataset adequate. Adaptation is gated against drift, elevated evidence and changes to baseline weights. Pause adaptation to compare a stable fitted model. Restore all fitted baselines pauses adaptation and clears working-model locks; it does not erase the normal profiles or event archive. The working models and locks reset on reboot, by design.

| Serial command | Action |
| --- | --- |
| 1 / 2 / 5 / 0 | Start/restart 38.4 s / 2 / 5 / 10 min collection |
| n | Learn additional profile with current duration |
| c | Cancel additional collection |
| p | Pause/resume adaptive learning |
| b | Restore all baseline models and pause adaptation, while idle |
| + / - | Less / more sensitive |
| s | Save profiles and archive while idle |
| r | Erase ALL normal profiles, restart learning; event archive retained |
| x | Erase ALL event history, groups, labels and freeze flags, while idle |
| ? | Help |

Back up before `r` or `x`. The archive checkpoints at most once per minute when stable and idle; recent unsaved events may be lost on power failure. Label saves also checkpoint completed events. Export CSV regularly if event retention matters. CSV is a summary, not a recoverable model backup. V13 archive upgrades are one-way for older firmware; keep a pre-upgrade backup.

## 7. Troubleshooting

| Symptom | Check |
| --- | --- |
| No Wi-Fi | Serial log for AP startup and password; confirm the correct network and IP. |
| PSRAM unavailable | Enable OPI PSRAM, confirm actual module variant; reduced durations are expected with fallback. |
| ADC rail clipping | Lower microphone gain, check 3.3 V supply and ground, inspect ADC DC/RMS and clipping counters. |
| Many false alarms | Ensure representative training, avoid changes in microphone location/gain, use distinct normal profiles, test sensitivity. |
| Slow frames / dropped samples | Check peak/total timing and overflow counters; stop relying on live measurements if acquisition is unreliable. |
| Long scale unavailable | Retrain longer, check quiet/rejected counts and sequence continuity; old profiles lack V12 calibration. |
| No fingerprint group | Wait for a completed uninterrupted anomaly; archive may be at 12-group capacity. |
| Label save unavailable | Wait for idle and fresh telemetry, reload draft if revision changed. |
| Flash errors | Export data, check NVS capacity and partition layout; do not repeatedly erase or retry blindly. |
| Model locked | Inspect diagnostics; manual baseline restore then explicitly resume if appropriate. |

## 8. Validation and privacy

Host regression and mocked browser tests passed. Actual ESP32 compilation, ADC behavior, power-loss recovery, timing and acoustic accuracy have not been verified. Store the device in a suitable environment and use it as an experimental monitor. Sound features and labels may reveal information about nearby activity; use consent and appropriate placement. No raw audio is persistently recorded, but the live microphone is continuously sampled.

## V14 performance panel

Open **Performance** from the navigation. Feature extraction measures the audio statistics, window, FFT, Mel filters and spectrum. Model/control logic covers the rest of the pre-output `processFrame()` work, including adaptation and event handling. Output includes snapshot publication and occasional Serial output. The three stage times describe the same most recently completed frame and are published one frame later.

The budget bar compares their sum to 16 ms. The histogram covers all completed frames since boot (including learning collection); each bucket spans 1 ms, and the final bucket includes all values at or above 16 ms. The mean is cumulative, and P95 is a bucket, not an exact measurement. Timing is hidden when telemetry is stale or disconnected. Reboot to start a new measurement session; no timing history is stored in flash.

For a meaningful test, let the device run normally with Wi-Fi clients connected, check peak time, P95, over-budget count, and ADC overflow counters together. Repeat after loading several profiles. Training/fitting, ADC reads, overlap copying and flash interruptions are excluded; a low frame time is not proof of continuous acquisition. The packed FFT does not change frequency resolution or acoustic feature definitions, so V13 models may be retained, subject to physical verification.


## V15 acoustic condition monitoring

Open **Condition** in the dashboard. It tracks how far current sound differs from the original fitted normal profile, without letting adaptive weights hide the difference. It uses the same fixed-baseline score already calculated by the detector; it does not calculate a new probability of failure.

Each completed window contains 3,750 valid overlapping 16 ms hops, or 60 nominal seconds. Collection includes quiet valid frames and alarm frames. The panel reports:

| Field | Meaning |
| --- | --- |
| Windows | Completed windows for this profile since boot or profile erase |
| Discarded | Partial windows discarded on a profile change, invalid frame, interruption or sensitivity change |
| Mean / peak | Mean and maximum fixed-baseline score in the latest completed window (capped to 100 for these summaries only) |
| Level Δ | Mean difference from the profile's fitted relative ADC level, in relative dB (capped to ±120) |
| Alarm frames / threshold | Percentage of valid frames with the existing alarm active and the threshold used for that window |
| Fast / slow EMA | Exponential averages of completed window means, spans 5 and 30 observations |
| Trend Δ | Fast minus slow; positive means recent error is above its slower average, negative the reverse. Displayed after five windows; the slow estimate is still settling. |
| Last end | Device uptime when that profile's last window finished (32-bit millisecond clock wraps after ~49.7 days) |

Use the same microphone location and gain, comparable ambient conditions, and the same operating mode when comparing observations. A rise may be caused by background noise, placement, load or environmental changes, not necessarily deterioration. A small or falling trend is not evidence that equipment is safe. Validate any interpretation against independent observations; do not intentionally create unsafe faults or approach live/moving equipment.

**Export condition CSV** saves the latest 60 complete windows across all profiles, oldest first. These are numeric summaries, not recordings or profile backups. Save them before reboot or profile erase, which clear RAM history. Earlier rows are overwritten when the ring fills. New training pauses collection but preserves existing profile summaries; an erased/retrained profile set starts fresh. CSV includes boot ID, profile number, per-profile window number, uptime and the threshold. Compare alarm share only across similar settings.

The EMA advances only when a complete window arrives; it does not decay during gaps or other profile activity. Short operating modes and frequent clipping, ADC errors or flash checkpoints can prevent complete windows. The discarded counter helps expose this selection bias. The dashboard preserves completed values when acquisition is paused and telemetry is fresh, and clears them from view when disconnected or stale. There is no new fault alarm or automatic maintenance decision.


## V16 persistent long-term history

Open **Long history**. This section is separate from the boot-local Condition panel. Select one fitted profile and **Observation hours** or **Observation days**. The chart plots the mean and peak fixed-baseline scores in oldest-to-newest block order; the latest eight selected records also appear in a table with relative level change and end boot ID/uptime. The horizontal axis counts blocks, not elapsed calendar time. The numeric level is not calibrated sound pressure level.

| Item | Meaning |
| --- | --- |
| Hour records | Latest 48 completed observation hours shared across all profiles |
| Day records | Latest 14 completed observation days shared across all profiles |
| Next hour/day | Selected profile's completed minutes toward 60 / 1,440; includes uncheckpointed data |
| Checkpoint saved | A valid checkpoint exists, with no pending completed minute updates or reported storage error |
| Changes awaiting checkpoint | New completed observations exist in RAM; not all are saved |
| Flash warning | Save/load/verification error or an incompatible/corrupted slot; inspect and export available data |

An observation hour takes at least 60 individually uninterrupted nominal minute windows in total, but the minutes need not be adjacent. A day takes 1,440 windows. Individual minute windows interrupted by a profile change, invalid frame, sensitivity change, or acquisition gap are discarded. No data are collected while off; no missing minutes are fabricated. Partial hour/day accumulators advance independently per profile, and resume from a valid checkpoint after restart. A 14-record day ring is not necessarily 14 calendar days, and other profiles share and can overwrite the available history.

The device attempts automatic checkpoints at least 15 minutes apart, only when monitoring is stable and idle (no active alarm or fitting). The **Save now** control also saves pending history while idle and can be used to retry a flash warning. A save stops and restarts audio acquisition; the current incomplete minute is discarded. Power loss may lose completed minutes since the last successful save, potentially more than 15 minutes if checkpoints were deferred or failed. The alternate checkpoint provides a fallback on detected corruption, but physical power-loss behavior has not been validated. Avoid treating the storage indicator as proof of hardware durability.

Use **Export long history CSV** for all retained complete hour/day blocks (not only the displayed profile); partials are not included. `condition.csv` still exports only the current boot's last 60 completed minute windows. Export both regularly. Save before powering down if possible. CSV uses the ending boot ID and uptime, not UTC timestamps; uptime can wrap after about 49.7 days and restart IDs are random. Oldest-to-newest order is maintained separately per resolution.

Erasing normal profiles (Serial `r`) also clears the long-history RAM and both flash keys; export first. Archive erase (`x`) only clears anomaly events. If profile deletion or a flash erase fails, check the reported error. A history checkpoint bound to a different fitted model is rejected; adding a profile leaves old matching history available. Do not downgrade and expect history continuity. Earlier firmware does not update or erase these new keys. Always back up before changing firmware.

For meaningful comparisons, keep the microphone position, gain and equipment operating mode comparable. Long-history mean/peak values refer to the original fitted model for each profile; do not compare numerical scores across profiles as a universal health scale. The mean level is descriptive; a rising score is not a failure probability. V16 intentionally excludes alarm percentages from the aggregated history because sensitivity settings may change between minute windows.


## V17 — Normal profile library and portable backups

Normal profiles describe operating conditions that should be treated as normal. These are distinct from the abnormal-event clusters in Events. Naming a normal profile does not retrain it or change its score. Profiles remain automatically selected by the existing firmware.

1. Open Profiles in the dashboard. The table shows each trained profile, its name (or a default number), an eight-digit model identity and a Download link.
2. Select a profile, enter a name such as `Fan low speed`, and press Save name while idle. Use up to 24 ASCII letters, digits, spaces, hyphens, underscores and periods; begin with a letter/digit and avoid trailing spaces. Empty name restores the numeric default. Wait for the acknowledgement.
3. Click Download for each profile you want to keep. Preserve the `.sa17` text file unchanged. These files contain fitted model parameters and optional multiscale calibration, not raw audio, event labels/history, condition trends, device settings, or temporary adapted weights.
4. On a compatible V17–V29 device, choose the backup file and press Import as new profile. Confirm the action. At least one of the four slots must be free. Import is allowed during first-boot collection if no fitted profiles exist, or while idle after training, but not during fitting, active alarms or additional-profile collection. Successful initial restore stops initial learning and resumes monitoring. Acquisition briefly pauses during storage.
5. Wait for Saved. If the device says Model imported; name save failed, the model was saved but the name needs another rename attempt. If status is uncertain, inspect the library before retrying. Duplicate fitted models are rejected. A changed library revision clears the name draft; re-enter it for the intended profile.

Never import a model from an unknown source. Checksums and range checks do not prove that the model is appropriate or safe. A different microphone gain, placement, board or acoustic environment can produce misleading scores. Retrain locally if needed. V23 supports replacement and last-slot deletion (see the V23 section below). Merge and restore of all settings are not implemented; the existing serial erase command removes all normal profiles and their history. Export each model and the separate CSVs before using it. Backup transport is local HTTP on the password-protected AP, not encrypted application-layer storage. Do not share sensitive acoustic fingerprints without permission.

Troubleshooting: a 400 response indicates malformed data/name or incompatible backup, 403 means the control token is invalid, and 409 means the queue is busy or an export link is stale. Refresh and retry only after confirming the prior outcome. A storage failure can leave an unused scale entry in flash; it is ignored on restart if the corresponding fitted model is absent. Real flash failure and power-loss semantics are not yet verified.


## V18 — Evaluate detection quality

The Evaluation lab measures the existing primary alarm on operator-labeled observations. It does not identify a fault, change sensitivity automatically, or train from the evaluation labels. There is no supplied external acoustic dataset; you supply independent observations through your microphone.

### Repeatable evaluation procedure

1. Train on representative normal sound, then test on separate observations that were not used for fitting or calibration. Keep placement, gain, hardware, normal profile library and alarm threshold fixed; record them in your experiment notes. Use safe everyday sound samples or comfortable-volume playback, not actual unsafe equipment faults. Never interfere with moving, energized or safety-critical machinery.
2. If comparing fixed fitted models rather than adapted working copies, use Restore baselines first (this also pauses adaptation). Otherwise pause adaptation using the dashboard. Wait until monitoring is valid and the alarm clears. Reset the Evaluation lab after exporting any previous results.
3. Choose **Start normal trial** for a known normal condition or **Start abnormal trial** immediately before introducing a known unusual but safe test sound. The label applies to every included frame, so minimize delay between the start command and the condition itself. Wait for the dashboard acknowledgement. The first valid processed frame has index zero; command transport and audio buffering mean it is not an exact sound-onset timestamp.
4. Observe the test condition without changing it. Finish the trial manually before switching the condition; the device automatically finishes at 3,750 accepted hops (60 nominal observation seconds). Use similar durations and multiple repetitions in each class. If the alarm is already active, wait for it to clear before starting another trial. This requirement creates selection bias and does not measure continuous alarm prevalence.
5. Clipping, invalid frames, ADC recovery or another acquisition discontinuity aborts the partial trial; its observations are not included in the aggregates. Note the discarded-trial count and investigate repeated gaps. The automatic archive/history checkpoints are deferred during active trials. Monitoring and ordinary alarm/event recording continue. Do not start a new trial if you cannot establish a credible label.
6. Export `/evaluation.csv` when finished, before resetting or rebooting. Up to 32 completed trials are retained, and new trials are blocked at capacity. The data are RAM-only. Configuration edits (including sensitivity, adaptation toggles, baseline restores, training/reset commands or import attempts) invalidate continuation conservatively, even if an attempted change fails. Export, make the desired changes, then reset before comparing a new session. Profile renaming alone does not invalidate completed results. All configuration-changing commands are blocked during a trial; finish it or allow it to complete first.

### Interpreting the panel

| Metric | Interpretation |
| --- | --- |
| Normal alarm-frame rate | Alarm-active frames divided by labeled-normal frames; not false alarm events per hour |
| Abnormal alarm-frame recall | Alarm-active frames divided by labeled-abnormal frames |
| Abnormal trial detection | Abnormal trials with any alarm divided by completed abnormal trials |
| Mean first alarm | Mean first-alarm hop × 16 ms, over detected abnormal trials only; misses excluded |
| Score/threshold distributions | Nine bins per label, normalized by that label's completed frame count; uses instantaneous scores rather than alarm hysteresis |
| Discarded trials | Interrupted, nonfinite or empty trials; excluded from all completed-trial metrics |

A dash is an undefined measurement, not zero. A 100% detection rate from a few hand-labeled trials does not establish a general accuracy guarantee. Overlapping frames are correlated; trial counts and representative test conditions are more informative than treating thousands of hops as independent examples. Browser polling and start timing add uncertainty, and real equipment fault predictions require a separately validated protocol.

### Offline analysis

From the extracted project, run `python3 tools/evaluate_csv.py /path/to/evaluation.csv`. This standard-library Python program reports frame confusion counts, precision/recall/F1, balanced frame accuracy, trial rates and mean/median command-relative first-alarm delay. Rates are fractions (0.25 = 25%); JSON `null` means undefined. It checks the CSV schema, counts and a single boot/threshold; it cannot detect manually concatenated sessions with the same boot and threshold, mislabeled sounds or microphone changes. Keep each exported session separate. Save the discarded count and protocol notes separately because incomplete trials and their metadata are not in the CSV. Use independent held-out trials to compare firmware versions, without using the final evaluation results to tune thresholds.

Serial equivalents: `u` normal trial, `v` abnormal trial, `y` finish, `z` reset. A reset is refused during an active trial. Pause adaptation first (`p` toggles); monitor status and ensure the alarm is clear. No persistent model or archive data are erased by `z`.


## V19 — Frequency fingerprints

Open **Spectral detail** in the dashboard navigation. The six metrics describe the latest usable analysis frame, not an entire event or a learned model:

| Metric | Interpretation |
| --- | --- |
| Dominant frequency | Bin with the highest FFT power; can differ from fundamental pitch. |
| Centroid | Power-weighted mean frequency; increases when energy shifts upward. |
| RMS bandwidth | Spread around the centroid, in Hz. |
| 85% roll-off | Frequency bin at which accumulated power first reaches 85%. |
| Entropy | Near zero means concentrated power, near one means evenly distributed bin power. |
| Flux | Change in normalized spectral distribution between consecutive valid hops; 0 means identical, 1 means disjoint distributions. |

The four power bars are relative shares of included bin power, not absolute sound levels. A uniform gain change ideally leaves these measures unchanged; microphone response, noise and clipping can still change them. The 31.25 Hz bin spacing does not guarantee pitch accuracy. DC and Nyquist are omitted. A tone may occupy several bins because of the Hann window and leakage. Quiet or clipped frames have no descriptor; after an interruption, flux needs a second usable frame. Stale and disconnected states show dashes rather than stale measurements.

For an ordinary acoustic experiment, compare a steady fan sound or comfortable-volume tone with a different normal mode. Note the profile, gain and microphone position, and compare the panel. Use V18 labeled trials to test alarm quality separately. V19 does not save descriptors to flash, add them to CSVs, train models on them or modify any alarm thresholds. The browser polls snapshots rather than recording all 62.5 hops per second. `/api/status` exposes current descriptors for developers. No retraining is required solely for V19.


## V20 — Acquisition and system health

Open **Reliability** in the dashboard. The panel is available during training and when audio is unavailable, provided telemetry is fresh. A running ADC driver is not proof of good audio; also check valid samples, clipping, spectrum and the main monitor.

| Field | Interpretation |
| --- | --- |
| ADC recovery requests | Acquisition problems that explicitly requested driver recovery |
| Retry attempts / successful starts | Scheduled start attempts versus all successful starts (including startup and routine restarts) |
| Driver / acquisition faults | Recorded fault stages, including teardown and initialization failures; one incident can cause several faults |
| Consecutive timeouts | Empty or timeout reads since the last nonempty well-formed read or successful start |
| Last fault stage / code | Most recent fault and numeric ESP-IDF error (0 for logical overflow/packet faults) |
| Boot reset reason | Numeric value reported by `esp_reset_reason()` for the last reset |
| Minimum sampled heap / largest block | Lowest observed internal heap and largest contiguous free block, sampled roughly once per second |
| Audio / web task stack watermark | Minimum unused stack reported by ESP-IDF in bytes for each task at the time sampled |

A single timeout invalidates the partial audio frame and resets evidence. Three consecutive empty/timeout reads, a read failure, an overflow or malformed ADC output request recovery. While the driver is unavailable, the dashboard shows retry pending and the firmware does not read ADC data. It attempts to restore acquisition after at least one second, without rebooting or erasing saved models. Monitoring is interrupted during recovery. If retries persist, check board configuration, power and serial messages; stop using the monitor until the underlying issue is resolved. Disconnect power before changing wiring. No fault should be deliberately induced on live machinery.

All new counters and minima reset on reboot. Export existing event and history CSVs separately if needed; the reliability panel is not persistent. A reset reason is diagnostic information, not a root-cause analysis. V20 does not add a watchdog or guarantee recovery from permanent hardware/SDK faults. The startup path still halts if no training workspace can be allocated. Check the original PSRAM troubleshooting instructions in that case.

### Board validation checklist

1. Compile with the included partition layout and the selected N16R8 settings. Back up profiles and flash first; do not erase flash unnecessarily.
2. Record the reset reason, free internal memory, PSRAM, both stack watermarks and successful starts after boot.
3. Train with representative normal sound. Observe the 16 ms processing budget, clipping, dropped frames and timing distribution, including during dashboard use and model saves.
4. Check the dashboard and serial messages during normal operation and controlled, ordinary acoustic changes. Export evaluation results and note any invalid or discarded windows.
5. Restart the board normally and verify that saved profiles load. Reliability counters reset; saved acoustic history remains governed by the existing checkpoint rules.

Actual hardware, target timing and real power-loss recovery are not verified in the supplied test results. Never rely on this experimental monitor as a safety system.


## V21 — Upgrade and developer-edited dashboards

V21 changes the organization of the firmware, not the acoustic detector. The dashboard works as in V20, apart from the version branding and AP name `SoundAnomaly-V21`. Existing fitted profiles, multiscale calibration, labeled events, long-term history and `.sa17` model backups retain their formats. Back up flash and export CSVs before updating; no new training is required just for V21. Actual device migration is not tested.

Use the complete extracted directory, not just the short `.ino` file. The supplied `DashboardPage.cpp` contains the already generated local web page, so regular users do not need Python, Node.js or a separate web server. If Arduino reports missing headers, re-extract the full ZIP; do not copy headers into Arduino's library folder. The `web/dashboard.html` file is provided for developers and does not need to be uploaded separately. Opening it as a static file does not connect to your ESP32 automatically; use the ESP32 IP address for live operation.

The V20 hardware validation checklist remains applicable. V21 passed host and mocked-browser tests but has not been built with the actual ESP32 SDK or run on physical hardware.

## V22 — Passive acoustic effects

Connect as before, using `SoundAnomaly-V29`, and select **Acoustic effects**. The panel is available during valid monitoring (after initial training or model restore). The new measurements are descriptive, not alarms or automatic sound labels.

| Field | Interpretation |
|---|---|
| Interpolated tone | Frequency estimate for a concentrated spectral peak; unavailable for broadband sounds or a peak at an excluded edge |
| Peak neighborhood power | Fraction of included spectral power in the peak and adjacent bins (zero if peak at an edge) |
| Frequency shift / 128 ms | Signed difference across eight consecutive hop intervals; held until next estimate or invalidated |
| Frequency slope | Shift divided by 0.128 seconds, not speed |
| Level change / hop | Relative RMS level difference in dB; not calibrated SPL |
| Crest factor | Peak/RMS, useful for describing impulsiveness |
| Envelope variation | Standard deviation of relative level across 32 frames (nominal 512 ms of hop observations) |
| Envelope repetition | Largest positive normalized envelope correlation over a restricted set of lags, not an echo probability |

A positive frequency shift means the measured tone rose; negative means it fell. A changing source pitch, a different dominant tone, noise, or motion can cause such changes. A stationary source with a changing pitch can look like a moving source; do not infer motion or speed from the display. Active sonar requires an emitted reference signal and a suitable transmitter/receiver system. V22 does not implement that function. Repeating sounds can also be generated by modulation or recurring environmental activity, so the repetition metric does not establish an echo or reverberation time.

To explore these measurements, observe a steady quiet tone, then a tone whose pitch changes, and compare with ordinary broadband room sound. Keep audio at a comfortable listening level. The frequency estimate is not a calibrated frequency meter. The shift needs nine consecutive usable tonal frames; envelope statistics require 32 usable frames. A constant envelope does not have a meaningful repetition correlation. Quiet audio, clipping, gaps, nonfinite features and training reset the cues. Browser charts use the existing 30/60/120 s history selection and sampled telemetry; rapid transitions may be missed. Exporting model backups does not include these live-only observations. Inspect the Performance panel for additional load and ADC diagnostics for gaps; actual timing is unverified.


## Replace or delete a normal profile (V23 controls, V27 history policy)

1. In **Normal profiles & backups**, download the outgoing `.sa17` model. Export `/condition.csv`, `/long-history.csv`, `/events.csv` and `/evaluation.csv` as needed, and retain your flash backup. This preserves observations before the edit.
2. Finish any evaluation trial and wait for idle monitoring without training, fitting or active alarms. Pause adaptation (not acquisition). Select the intended profile.
3. To replace: choose a compatible, trusted `.sa17` backup and press **Replace selected profile**. It must differ from every current fitted model. No free slot is needed. To delete: select the last profile and press **Delete last profile**. One profile must remain; delete-all remains a separate serial command. Earlier slots do not shift.
4. Choose **Keep other profiles’ history** (default) or **Reset all condition history**. Review the confirmation. The default clears the selected profile’s completed minute records, summary, hour/day records and partials only; an interrupted live minute is discarded regardless of profile. The full reset clears all profiles’ condition records. Both invalidate the current evaluation session (completed results can still be exported). Anomaly events and cluster labels are retained, but old event profile numbers refer to the slots at the time of recording, not necessarily today's models.
5. Wait for the device acknowledgement. `Saved` means the fitted model, calibration and name writes succeeded. `History preparation failed` means the model was not changed; some saved or RAM history may have been lost. `Model save failed` means the selected history policy was already applied but the previous fitted model remains in RAM; resolve the storage warning and save/verify before retrying. `Model changed; calibration or name save failed` means the fitted change succeeded, but supporting metadata may not survive restart. Do not retry blindly after an uncertain request. Refresh, inspect the library and storage indicators, and export the current model if appropriate.
6. Resume adaptation only if desired. Monitor the replaced profile in representative normal conditions; an imported model may not fit the local microphone gain or environment.

An ordinary append import and name edit keep the existing condition history. The V27–V29 firmware upgrades themselves preserve the existing record formats and do not erase history. No physical target compilation, NVS power-loss or endurance test has been performed.


## V24 — Explore acoustic analytics

Use the sticky navigation and choose **Analytics**. The four measurement families group values with the same units; select a 30, 60 or 120 second window and use the checkboxes to show or hide series. Switching families restores all series for that family. The data are sampled when your browser polls the ESP32, typically about four times per second plus request overhead. Short events can be missed; invalid readings and gaps break chart lines. No raw microphone waveform is recorded.

The correlation table compares the four primary detector scores for the current valid profile and threshold. Values near +1 indicate positive linear association, near -1 inverse association, and near zero little linear association. A dash means not enough paired data or insufficient variation. Hover on a cell to inspect the number of paired samples. Correlations are descriptive, not accuracy or confidence scores. Repeated polls, overlapping acoustic frames and changing surroundings limit interpretation.

Use **Download sampled CSV** to save the selected time window and family. All family series are exported, including hidden ones. Missing descriptors are empty cells; invalid rows retain their timestamp and validity flag. Timestamps are browser clock values, not the ESP32's measurement times. Data are local to the current page; reloads, reboots or detected library identity changes clear history. During stale/disconnected states the chart may retain earlier valid samples for export but the correlation matrix is unavailable. The ESP32 condition CSV and persistent history exports are unchanged.


## V26 — Explore harmonic fingerprints

After initial training or restoring a compatible profile, select **Harmonics** in the navigation. The panel shows a candidate fundamental between 125 and 2,000 Hz, detected bands (up to six), coverage, band/residual ratio, relative overtone deviation and eight-frame frequency variation. H1 is the candidate fundamental band and H2–H6 are bands near integer multiples. Bars represent shares of total included spectral power, not shares relative only to the harmonics. Zero means no matched band (including out-of-range bands); a dash means unavailable. A pure tone can produce one matched band with no overtone deviation. A strong second harmonic can be louder than the fundamental.

Use a normal, steady audio source at a comfortable listening level to compare fingerprints; change the sound's pitch or timbre and observe the history. Quiet, clipped, broadband or interrupted inputs may hide the panel values. If an observed candidate changes abruptly the stability history starts again. Eight accepted frames are required for frequency variation; it describes relative variability, not confidence. The band/residual ratio includes unrelated tones and leakage in its residual, and is not a true harmonic-to-noise measurement. Multiple sources can accidentally fit a harmonic series. Do not infer machine faults, physical motion or echoes from these descriptors alone.

In **Analytics**, choose Harmonic measurements (%) and a time window. The four series are explained power, fundamental-band share, overtone deviation and frequency variation. Export the sampled CSV before closing the page. Unready values are blank; the browser samples only some audio hops. The measurements are observational and do not alter alarms or model learning. There is no new history persisted to flash.

### Advanced fingerprint measurements

| Measurement | Interpretation |
|---|---|
| Strongest harmonic | H1–H6 with greatest matched power; ties favor lower order. |
| Overtone fraction | Percent of matched harmonic power in H2–H6 (not percent of total spectrum). |
| Power-weighted harmonic order | Mean harmonic index weighted by matched band power, between 1 and 6. |
| Fingerprint change | Difference between the current and previous usable frame’s normalized six-band shapes, 0–100%. Zero means identical relative distribution, not necessarily identical sounds. |
| Signed detuning | Per-partial frequency difference from its expected integer multiple, divided by that expected frequency; positive is above, negative below. H1 is the reference. |

Fingerprint change needs two continuous supported candidates and clears after a gap, unsupported input or a jump of more than 62.5 Hz. The frequency-variation measurement still needs eight frames. Unmatched/out-of-range detuning is shown as a dash; its power share is zero. A pure tone can have zero overtone fraction and order 1. The shape chart plots overtone fraction and frame-to-frame change; browser points are sampled and are not every 16 ms hop.

In Analytics choose **Fingerprint shape (%)**, **Harmonic orders**, **Harmonic band shares (%)**, or **Signed harmonic detuning (%)**. The detuning chart has a signed axis and skips unmatched partials. Toggle any series and download the selected family as CSV. Export while the tab remains open. These values do not change sensitivity, learning, alarms or persistent history.

### V26 performance checks

Use Performance and Reliability after upgrading to compare frame mean/p95, total frames exceeding 16 ms, free heap and stack watermarks with your own V25 device under equivalent conditions. Include four-profile monitoring, Wi-Fi polling and fitting. The host benchmark is not an ESP32 timing prediction. During training the observational descriptors are deliberately unavailable; learned features, spectrum and heatmap computations remain intact. Back up fitted profiles and CSVs before updating and reconnect to the V27 AP after flashing.

## V27 — Automatic acoustic patterns

Open **Patterns** after training/restore while valid monitoring audio is available. The read-only classifier describes acoustic shape rather than guessing a machine or fault. It never feeds anomaly scores, normal-profile selection or learning.

| Pattern | Rule evidence |
|---|---|
| Tonal | Concentrated dominant spectral band |
| Harmonic | Supported fundamental with multiple harmonic bands and overtone power |
| Broadband | High spectral entropy, low dominant-band concentration |
| Transient | Sudden level change or a high crest factor with spectral change |
| Modulated / repeating | Repeated envelope variation |
| Mixed | Usable audio that meets none of the preceding rules |

Transient and modulation rules take priority over spectral shape. Sustained labels need four consecutive matching analysis frames; a transition shows the candidate and warming-up status instead of holding an old label. A transient can appear immediately. Quiet audio, clipping, gaps, nonfinite observations and training make classification unavailable. The 32-frame envelope window means repeating patterns need more initial observations.

The categorical timeline displays the 30, 60 or 120 second selection; each mark is a browser poll. The distribution is computed from classified samples only, and the unavailable count is shown separately. Export Pattern CSV to save browser epoch time, boot ID, profile number, validity and the class code/name. Unavailable classes are blank. Closing/reloading the tab, rebooting or detecting a changed model library discards local chart history; download it first. Background polling is slower, and brief transients may be missed. Do not interpret percentages as classifier confidence or measured duration. No audio files or learned class labels are saved.

### V27 selective profile-history migration

The default preservation policy is local to the same device: unaffected fitted profile slots and their hashes remain unchanged. The retained complete minute windows and EMA summaries stay in RAM until reboot; valid hour/day observations and their partial accumulations are checkpointed before the model edit. History from the replaced or deleted slot is deliberately not transferred to another model. The first new record starts a new identity and partial count. Import-as-new and rename continue to leave existing condition history intact. Tail-only deletion prevents renumbering. The event archive remains unchanged, with historical slot references; SA17 files still contain models/calibration, not condition history. The feature is not cross-device history import.

Keep exports and a model/flash backup before editing. A verified history checkpoint can be committed even if the subsequent model save fails. An error is not an all-or-nothing rollback; inspect library identity, storage status and history before retrying. Physical flash/power-loss validation is pending.

## V29 — Compatibility and architecture upgrade

V29 retains V28's 29 compiled core modules and all monitoring, pattern, harmonic, history and profile functions. The Wi-Fi AP is `SoundAnomaly-V29` and the page header/footer show V29. C++ symbols now live inside `soundanomaly`; the HTTP `alarm` field, stored model layout and detector mathematics are unchanged. No retraining or history reset is intended solely for this update. Do not mix older implementation headers or `Firmware.cpp` into it. If deploying later, preserve the complete extracted folder and export profiles/history first. Host validation does not establish hardware compatibility.

## Offline replay without hardware

**Browser-only:** extract the ZIP and open `web/replay_viewer.html`. It loads an embedded example generated by the host replay test. The summary distinguishes processed, valid, alarm, clipped and pattern-unavailable frames. The score chart preserves per-pixel min/max and marks gaps; pattern distribution counts only valid, pattern-ready frames. Use **Open replay CSV** to load a different V29 replay CSV. Files remain on the device running the browser. The explorer accepts up to 8 MiB / 150,000 rows and does not connect to a physical ESP32. It cannot itself train the models or read raw WAV files.

**Optional host replay** (Linux with Python 3 and GCC/Clang C++17; no Arduino or physical device):

```sh
python3 tools/replay_audio.py --demo --out demo.csv
python3 tools/replay_audio.py --train normal.wav --monitor separate_test.wav --out test.csv
```

WAV inputs must be uncompressed 16 kHz mono signed 16-bit PCM, and training and monitoring should come from independent recording sessions. Use at least 40 seconds of representative normal audio; fitting uses the first 1,200 accepted windows (nominally 38.4 s, longer if clipping rejects frames). Trailing training audio is not used. Replay starts a fresh model, pauses adaptation after fitting, and feeds the second recording into the actual firmware loop with simulated ADC packets. Default digital gain maps PCM to 12-bit ADC counts; `--gain` optionally changes that scale. Use the same gain for both recordings. It is not SPL calibration or a simulation of a specific microphone's frequency response. Invalid WAV layouts, insufficient training, and existing output paths are rejected. Raw inputs stay local; the generated CSV contains derived telemetry only.

Open the result CSV in the browser-only explorer. Its `sample_end` and `time_ms` columns are relative to the monitoring file, not wall-clock or actual ADC timestamps. `frame_processed=0` means no new complete frame; invalid/unready values are blank, not zero. Alarm frames are not events or verified detections. Synthetic example counts are not accuracy measures. Real hardware latency, electrical behavior, physical flash durability and field accuracy remain unverified. You can continue software-only development without attempting these hardware tests.

For a local labeled replay, create a label CSV with sorted, non-overlapping intervals:

```csv
start_ms,end_ms,label
0,29999,normal
30000,59999,anomaly
```

Then run:

```sh
python3 tools/evaluate_replay.py test.csv labels.csv
```

The output reports valid-frame confusion counts, unavailable and clipped fractions, and first-alarm delay for detected anomaly intervals. Labels must be `normal` or `anomaly`; unlabeled processed frames are reported separately. These are synthetic replay metrics, not independent accuracy validation or evidence of hardware behavior.
