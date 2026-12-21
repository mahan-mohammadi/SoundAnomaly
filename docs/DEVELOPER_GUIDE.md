# Developer guide

This guide explains how to build, test, and modify SoundAnomaly V29.

## 1. Project map

```text
SoundAnomalyV29.ino       Arduino setup/loop wrapper
src/firmware/*.cpp        29 firmware implementation modules
src/firmware/*.h          Module declarations and shared types
Firmware.h                Public firmware entry points
DashboardPage.cpp         Generated embedded dashboard
web/dashboard.html        Editable dashboard source
tools/                    Build, replay, CSV, and asset tools
tests/                    C++ host tests and browser tests
examples/synthetic_replay.csv
```

Arduino compiles `src/firmware/*.cpp` separately. Do not include implementation `.cpp` files in the sketch or another translation unit. Include public interfaces rather than implementation headers.

The sketch uses only these global entry points:

```cpp
void setup();
void loop();
```

Firmware-owned declarations and definitions live in the `soundanomaly` namespace.

## 2. Local host build

Requirements:

- Linux
- GCC or Clang
- C++17
- Python 3
- Node.js

Run the complete host suite:

```sh
bash tests/run_tests.sh
```

Run sanitizers:

```sh
SANITIZE=1 bash tests/run_tests.sh
```

Select a compiler:

```sh
CXX=clang++ bash tests/run_tests.sh
```

The suite checks:

- Separate-object linking.
- Header isolation and include-order coexistence.
- Project symbol ownership.
- Dashboard source/generated asset equivalence.
- Synthetic model and replay behavior.
- Storage and failure-injection behavior.
- Partition bounds.
- Mock HTTP/API payloads.
- JavaScript syntax.

## 3. Offline replay

Generate a replay from the synthetic demo:

```sh
python3 tools/replay_audio.py --demo --out replay.csv
```

Generate one from separate recordings:

```sh
python3 tools/replay_audio.py \
  --train /path/to/normal.wav \
  --monitor /path/to/monitor.wav \
  --gain 1 \
  --out replay.csv
```

The WAV must be:

- 16 kHz
- Mono
- Signed 16-bit PCM
- Uncompressed

The Python tool converts WAV samples into mock ADC counts, builds the firmware test executable, runs it, and copies the complete CSV output. It requires a C++17 host compiler.

Open `web/replay_viewer.html` or run:

```sh
python3 -m http.server 8000
```

Then visit `http://localhost:8000/web/replay_viewer.html`.

The viewer accepts the replay CSV and plots score, validity, clipping, alarm, pattern, and harmonic fields.

## 4. Target build

Install Arduino CLI, then run:

```sh
bash tools/build_esp32.sh --install
```

Without `--install`:

```sh
bash tools/build_esp32.sh
```

The script pins Arduino ESP32 core 3.2.1 and verifies the binary against the 4 MB application slot. It does not upload or erase a board.

The target board configuration is:

- ESP32-S3
- OPI PSRAM
- QIO flash
- 16 MB flash
- Custom partition scheme
- 240 MHz CPU
- USB CDC on boot

Use `partitions.csv` unchanged unless the storage migration is intentionally versioned.

## 5. Runtime flow

```text
ADC1 CH3
  -> continuous DMA callback
  -> 512-sample frame
  -> feature extraction and FFT
  -> profile fitting or monitoring
  -> primary and advisory detectors
  -> synchronized snapshot
  -> HTTP dashboard task
```

There are two main tasks:

- The audio/application path owns fitted models, archive, command processing, and flash writes.
- The web task serves HTTP and copies a bounded snapshot for formatting.

HTTP mutations enter a single-slot mailbox. The application task validates and applies them, then publishes the result. Do not perform flash writes or large allocations in the web task.

## 6. Firmware module ownership

The implementation is divided into focused modules:

| Area | Representative modules |
| --- | --- |
| Configuration and types | `Config.h`, `Types.h`, `State.h` |
| ADC and frame acquisition | `Acquisition.cpp`, `FrameProcessing.cpp` |
| DSP and feature extraction | `FeatureExtraction.cpp`, `NumericAndDspInit.cpp` |
| Fitted and recurrent models | `ModelFitting.cpp`, `PredictorModel.cpp`, `RecurrentModel.cpp` |
| Temporal and multiscale logic | `TemporalModel.cpp`, `MultiscaleModel.cpp`, `DriftCalibration.cpp` |
| Learning and runtime | `AdaptiveModel.cpp`, `Runtime.cpp`, `State.cpp` |
| Storage and archive | `ModelStorage.cpp`, `EventArchive.cpp`, `LongHistory.cpp` |
| Profile lifecycle | `ProfileBackup.cpp`, `ProfileCommands.cpp` |
| HTTP and commands | `Network.cpp`, `HttpApi.cpp`, `CommandMailbox.cpp`, `ControlApi.cpp` |
| Dashboard exports | `StatusApi.cpp`, `ExportApi.cpp`, `ProfileApi.cpp` |

Related standalone headers include `SpectralAnalysis.h`, `AcousticEffects.h`, `HarmonicAnalysis.h`, `Reliability.h`, `Evaluation.h`, `PatternClassification.h`, and `LongHistory.h`.

## 7. Persisted state

The flash namespace is `sound-v8`. Key records include:

| Key | Purpose |
| --- | --- |
| `profiles` | Legacy-compatible fitted profile store |
| `scales12` | Per-profile multiscale calibration |
| `trend16a`, `trend16b` | Alternating long-history checkpoints |
| `events` | Legacy or labeled event archive |
| `names17` | Profile names and model hashes |

The flash layout is defined in `partitions.csv`. Persistent writes are not claimed to be atomic across all keys. An interrupted edit can result in partial history or model state. Add recovery work explicitly rather than assuming NVS transactions make related records atomic.

Before changing a record:

1. Add compile-time size and layout checks.
2. Add a version or migration rule.
3. Add valid, corrupt, stale, and write-failure tests.
4. Preserve a legacy read path when practical.
5. Document data-loss and downgrade behavior.

## 8. HTTP API

The dashboard communicates over the local ESP32 AP.

| Method and path | Purpose |
| --- | --- |
| `GET /` | Embedded dashboard |
| `GET /api/status` | Live snapshot and command results |
| `GET /events.csv` | Completed event summaries |
| `GET /condition.csv` | Boot-local condition summaries |
| `GET /api/long-history` | Persistent observation history |
| `GET /long-history.csv` | Observation-hour and observation-day CSV |
| `GET /evaluation.csv` | Operator-labeled trial results |
| `POST /api/control` | Serialized control commands |
| `POST /api/cluster` | Recurring-group labels and centroid freeze state |
| `POST /api/sensitivity` | Set the alarm threshold directly: `token` and `tenths` (integer 20..120) |

`/api/sensitivity` parses `tenths` with `parseU32` (no float parsing on the device) and queues mailbox tag `t`; `executeThreshold()` sets `store.threshold=tenths/10`, restarts the condition window when the value changes, invalidates evaluation and is refused during an evaluation trial. It reports through `commandSequence` and `commandResult` like any command.

Any profile slot can be deleted. `closeSlot()` shifts profiles, scales, names, drift, live models and adaptation health together, `reopenSlot()` undoes it if the model write fails, and `activeProfile` is reset to -1. Deleting before the last slot renumbers later profiles, so `KEEP_OTHER_HISTORY` is rejected and a full history reset is required.

HTTP `202` means a valid command was queued, not that flash storage or a model edit succeeded. Poll `/api/status` for the corresponding sequence and result fields.

The API is local rather than internet-facing. A token is not a substitute for TLS or authenticated users.

## 9. Dashboard workflow

Edit the readable source:

```text
web/dashboard.html
```

Regenerate the embedded C++ source:

```sh
python3 tools/embed_dashboard.py
```

Check without editing:

```sh
python3 tools/embed_dashboard.py --check
```

Use browser mock telemetry for dashboard work. Browser samples are not continuous device logs and can miss short events.

## 10. Test conventions

Add focused tests next to the existing suite:

- C++ behavior: `tests/test.cpp` or a focused test executable.
- ADC/replay: `tests/audio_replay.cpp`.
- Host storage failures: `tests/reliability_test.cpp` or focused state tests.
- Source layout/symbols: `tools/check_refactor.py` and `tools/check_symbols.py`.
- Dashboard: `tests/browser_test.py`.
- Offline CSV: `tools/evaluate_csv.py` and replay tools.

Tests should cover:

- Valid and invalid input.
- Empty, quiet, clipped, and interrupted data.
- Malformed and stale HTTP state.
- Storage success and failure.
- Maximum profile, archive, and history capacities.
- Deterministic fit and replay parity.
- Include-order and symbol collisions.

## 11. Change checklist

Before merging a firmware change:

1. Run `bash tests/run_tests.sh`.
2. Run `SANITIZE=1 bash tests/run_tests.sh` for memory-sensitive changes.
3. Run `python3 tools/embed_dashboard.py --check` after dashboard edits.
4. Run `python3 tools/replay_audio.py --demo --out <fresh-file>`.
5. Check for stale profile, archive, or HTTP format assumptions.
6. Update the relevant guide and test record.
7. Do not claim target correctness without an actual ESP32 build and hardware test.

## 12. Reference files

- [User guide](USER_GUIDE.md)
- [Mathematical reference](MATHEMATICS.md)
- [Development history](DEVELOPMENT_HISTORY.md)
- [Roadmap](ROADMAP.md)
- [Recorded validation results](../TEST_RESULTS.txt)
