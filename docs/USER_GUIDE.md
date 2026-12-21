# User guide

This guide covers normal use of SoundAnomaly V29. If you do not have an ESP32, start with the [offline replay instructions](../README.md#offline-replay-no-hardware-required).

## 1. What the device does

The microphone samples surrounding sound. During collection, the ESP32 creates a fitted model for normal operation. During monitoring, it compares each frame with the selected normal profile and raises an alarm when the difference remains large enough.

The result is local and descriptive:

- It does not identify the source of a sound.
- It does not estimate failure probability.
- It can be fooled by poor training, microphone movement, gain changes, or a changing environment.
- It is not suitable for safety-critical or certified monitoring.

## 2. Hardware setup

You need:

- ESP32-S3-WROOM-1-N16R8 board with 16 MB flash and 8 MB OPI PSRAM.
- MAX4466 analog microphone module.
- USB data cable.

Wire the board with power off:

| MAX4466 | Board |
| --- | --- |
| VCC | 3.3 V |
| GND | GND |
| OUT | GPIO4 / ADC1_CH3 |

Keep wiring short and confirm the board pinout. Do not assume GPIO labels are the same on every ESP32-S3 development board.

The full project folder must remain intact. In particular, keep `src/firmware/`, `DashboardPage.cpp`, `DashboardPage.h`, `Firmware.h`, `SoundAnomalyV29.ino`, and `partitions.csv` together.

## 3. Install the firmware

1. Install Arduino ESP32 core 3.2.1.
2. Open `SoundAnomalyV29.ino` in Arduino IDE.
3. Select the ESP32-S3 board and appropriate USB CDC settings.
4. Select OPI PSRAM, QIO flash mode, 16 MB flash, and the custom partition scheme.
5. Use `partitions.csv` from the repository.
6. Build and upload the sketch.

For a compile-only check on Linux:

```sh
bash tools/build_esp32.sh --install
```

The script can download and install the pinned core, but it never uploads or erases a device.

Back up existing profiles and CSV exports before flashing. Avoid a full flash erase if you need to preserve saved data.

## 4. Learn a normal profile

At first boot, collection starts automatically. Run the microphone while representative normal equipment behavior is active.

- Use 38.4 seconds, 2 minutes, 5 minutes, or 10 minutes.
- Include normal speed changes and background conditions when those are normal for the monitored environment.
- Do not introduce a test anomaly into normal collection.
- Keep microphone position and gain stable.
- Use separate profiles for distinct operating modes.

The dashboard's Training panel shows:

- Accepted and rejected windows.
- Quiet, clipped, and interrupted audio.
- Collection and fitting progress.
- PSRAM or internal-SRAM fallback.

Training can run longer than the selected duration because rejected frames are not counted. Select a duration, then choose **Learn profile** or **Restart collection**.

Four fitted profiles can be stored. Repeated or changing normal conditions may require retraining.

## 5. Connect to the dashboard

At boot, the ESP32 starts a Wi-Fi access point:

- SSID: `SoundAnomaly-V29`
- Password: printed in the Serial Monitor at 115200 baud
- Address: normally `http://192.168.4.1`

Join the AP and open the address in a browser. A phone may warn that the network has no internet connection; that is expected.

The dashboard is served locally and has no external assets or accounts. Anyone with the AP password can view it or send controls, so do not publish the password or expose the AP to an untrusted network.

## 6. Read the dashboard

| Section | Meaning |
| --- | --- |
| Overview | Live score, threshold, active profile, alarm state, and uptime |
| Detectors | Static, temporal, AR(2), recurrent, and related readiness |
| Spectrum | Relative FFT and band information, not calibrated dB SPL |
| Training | Collection progress and rejected or quiet frames |
| Events | Recent completed, interrupted, or filtered anomaly summaries |
| Condition | Boot-local time-window trends |
| Long history | Persistent observation-hour and observation-day summaries |
| Patterns | Automatic descriptive acoustic morphology |
| Harmonics | Observational harmonic-band measurements |
| Profiles | Normal-profile names, backups, replacement, and deletion |
| Reliability | ADC faults, retries, heap, reset reason, and task health |
| Evaluation | Operator-labeled trial measurements |

Most live charts are browser history, not permanent device logs. Reconnect or reload behavior should be interpreted together with the freshness and stale indicators.

## 7. Control learning and sensitivity

Use the **Alarm sensitivity** panel (Monitor menu, then Sensitivity): drag the slider, type a value from 2.0 to 12.0, step by 0.1 or 0.5, or pick a preset, then press **Apply** (active until restart) or **Apply & save** (also stored in flash). A higher threshold is less sensitive; a lower one is more sensitive. The panel compares the live score with your draft threshold and logs each change in its console. Over serial, **+** and **-** still step the threshold by 0.5. Save thresholds explicitly. Threshold adjustment cannot compensate for an unrepresentative training profile.

Adaptation modifies a working copy, while the fitted baseline remains protected. Use the pause and restore controls when a stable comparison is needed.

| Serial command | Action |
| --- | --- |
| `1`, `2`, `5`, `0` | Collect for 38.4 seconds, 2, 5, or 10 minutes |
| `n` | Learn an additional profile |
| `c` | Cancel additional collection |
| `p` | Pause or resume adaptation |
| `b` | Restore baselines and pause adaptation |
| `+`, `-` | Increase or decrease sensitivity |
| `s` | Save state while idle |
| `r` | Erase normal profiles and restart learning |
| `x` | Erase event and fingerprint history while idle |
| `?` | Print help |

Back up data before destructive profile or event commands.

## 8. Events and recurring patterns

When an anomaly finishes, the firmware can place its fingerprint into a recurring group. Up to 12 groups are retained.

For a group, you may:

1. Add a descriptive label of up to 24 ASCII characters.
2. Freeze or unfreeze its acoustic centroid.
3. Export events in CSV.

Labels are user observations, not verified identities. `Fan rattle` and `Motor hum` are examples of names that should only be assigned after independent inspection. Saving a label is separate from changing detection or adaptation.

If a save fails or telemetry becomes stale, reload the dashboard and verify the state before retrying.

## 9. Profiles and backups

The Profiles panel can:

- Rename a saved profile.
- Export a fitted model as `.sa17`.
- Import a compatible model into an empty slot.
- Replace an existing profile.
- Delete any profile if another remains, using the Delete button in its row or Delete selected profile. Deleting a profile other than the last moves later profiles up one number, so all condition and long-term history is reset automatically; deleting the last profile can keep the other profiles' history.

Backups contain fitted models and optional scale calibration. They do not contain raw audio, adaptive working weights, event labels, or all monitoring history.

Only import backups made by a compatible build and hardware configuration. Retrain when changing microphone type, mounting, gain, or operating environment.

Profile replacement and tail deletion can preserve unrelated history. Review the confirmation before a full reset.

## 10. Monitoring analytics

### Spectrum and acoustic effects

Spectral, frequency-shift, and repetition measurements are descriptive. They do not establish range, velocity, echo, Doppler motion, or source identity.

### Harmonics

The harmonic panel reports an observed fundamental and six matched harmonic bands. It is not a validated harmonic-to-noise ratio and may be ambiguous for broadband or mixed audio.

### Patterns

The pattern classifier reports sustained tonal, harmonic, broadband, transient, modulated/repeating, or mixed morphology. Readiness, gaps, clipping, and brief one-frame candidates may make the result unavailable or change between polls.

### Condition and long history

Condition windows summarize deviation from the fitted profile in boot-local periods. Long history uses 48 observation-hours and 14 observation-days.

These summaries are descriptive, not failure predictions or calibrated risk values.

## 11. Evaluation trials

The Evaluation lab is optional and can compare manually labeled normal and abnormal periods.

1. Pause adaptation and clear an active alarm.
2. Start a trial during known normal or abnormal operation.
3. Allow it to complete or stop it manually.
4. Export the CSV before reboot or reset.

Use independent recordings or observations for labels. The device does not verify the accuracy or onset time of a label.

An offline replay can be summarized with:

```sh
python3 tools/evaluate_replay.py replay.csv labels.csv
```

## 12. Troubleshooting

| Symptom | Check |
| --- | --- |
| No Wi-Fi AP | Read the Serial Monitor; verify Wi-Fi and USB settings |
| AP has no page | Open `http://192.168.4.1`; avoid captive-network handling |
| Wrong or unstable measurements | Check pin, 3.3 V supply, ground, gain, and microphone position |
| Many false alarms | Retrain on representative normal operation; use separate profiles; adjust sensitivity |
| Clipping | Reduce microphone gain or source level |
| PSRAM unavailable | Enable OPI PSRAM and confirm the exact board module |
| Slow or missing frames | Inspect Reliability and Performance counters |
| Profile save fails | Wait for idle state, export data, and verify flash/NVS status |
| Label save fails | Reload stale telemetry, then retry when idle and disconnected state clears |
| Frequent reboot/reset | Check power supply and reset reason |

## 13. Limitations

The following are not verified in this repository:

- Real ESP32-S3 target compilation in the current build environment.
- Real ADC and microphone behavior.
- Target latency, stack, heap, and PSRAM placement.
- Flash retention and power-loss recovery.
- Acoustic accuracy on representative real equipment.
- Safety, alarm reliability, or continuous operation endurance.

Host tests do not turn into physical guarantees. Export important profiles and events before upgrades or destructive operations.
