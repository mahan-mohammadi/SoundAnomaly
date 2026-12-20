# SoundAnomaly V29

SoundAnomaly is an offline acoustic monitoring project for an **ESP32-S3-WROOM-1-N16R8** and a MAX4466 microphone. It learns normal sound patterns, compares later audio with those patterns, and exposes the result through a local Wi-Fi dashboard.

It is an experimental research and learning tool, not a certified alarm, fault detector, or machine-identification system.

## Choose a starting point

| You want to | Start here |
| --- | --- |
| Try the project without hardware | [Offline replay](#offline-replay-no-hardware-required) |
| Install and operate a physical device | [User guide](docs/USER_GUIDE.md) |
| Build, test, or change the firmware | [Developer guide](docs/DEVELOPER_GUIDE.md) |
| Understand the detector equations | [Mathematical reference](docs/MATHEMATICS.md) |
| See what has and has not been validated | [Test results](TEST_RESULTS.txt) |
| Review planned work | [Roadmap](docs/ROADMAP.md) |

## What it can do

- Learn up to four named normal acoustic profiles.
- Run static, temporal, autoregressive, and recurrent anomaly detectors.
- Monitor approximate tone, spectral, envelope, harmonic, and morphology features.
- Display live scores, device health, events, and short-term histories.
- Export event, condition, and long-history CSV data.
- Save and restore fitted profiles and portable `.sa17` backups.
- Run the firmware with synthetic or 16 kHz mono PCM WAV input on a host computer.

No raw microphone recordings are saved, no cloud service is used, and no internet connection is required for the device dashboard.

## Offline replay: no hardware required

Open `web/replay_viewer.html` in a browser to inspect the included synthetic replay. It has no external assets or network dependency.

To generate a replay with a separate 16 kHz mono signed-16-bit PCM WAV for training and monitoring:

```sh
python3 tools/replay_audio.py \
  --train examples/training.wav \
  --monitor examples/monitor.wav \
  --gain 1 \
  --out replay.csv
```

For the built-in demo:

```sh
python3 tools/replay_audio.py --demo --out replay.csv
open web/replay_viewer.html
```

The replay CSV contains frame validity, clipping, alarm state, score, threshold, profile, pattern, and harmonic results. Replay validation uses mock timing and storage; it does not demonstrate real ESP32 latency or acoustic accuracy.

## Run host tests

Requirements: Linux, GCC or Clang, C++17, Python 3, and Node.js.

```sh
bash tests/run_tests.sh
```

Run with AddressSanitizer and UndefinedBehaviorSanitizer:

```sh
SANITIZE=1 bash tests/run_tests.sh
```

The suite builds all firmware modules separately, audits symbols, runs replay and storage regressions, checks partition bounds, validates dashboard assets and runs mock-browser checks. Some browser tests require Playwright and Chromium.

Optional hosted CI definitions are in `.github/workflows/host.yml`.

## Physical deployment

Minimal wiring:

| MAX4466 | ESP32-S3 board |
| --- | --- |
| VCC | 3.3 V |
| GND | GND |
| OUT | GPIO4 / ADC1_CH3 |

Additional guidance, first training, dashboard controls, and troubleshooting are in the [user guide](docs/USER_GUIDE.md).

The target build is not yet physically verified. Before installing a board:

1. Confirm that the board really has 16 MB flash and 8 MB OPI PSRAM.
2. Install Arduino ESP32 core 3.2.1.
3. Keep `partitions.csv` in the sketch folder.
4. Build with the custom partition table and the board settings described in the developer guide.
5. Use the compile-only script to verify an image:

```sh
bash tools/build_esp32.sh --install
```

The script does not upload, erase, or modify a device.

## Project layout

```text
SoundAnomalyV29.ino       Thin Arduino setup()/loop() entry point
src/firmware/             Independently compiled firmware modules
DashboardPage.cpp         Generated embedded dashboard
web/dashboard.html        Editable dashboard source
docs/                     User, developer, math, history, and roadmap guides
tools/                    Replay, build, benchmark, CSV, and generation scripts
tests/                    Host C++, sanitizer, replay, and browser tests
examples/                 Synthetic replay input
partitions.csv            ESP32-S3 flash layout
```

The generated dashboard is checked against `web/dashboard.html` in tests. Edit the HTML source, then run:

```sh
python3 tools/embed_dashboard.py
```

## Current validation status

Host C++ tests, Clang/GCC builds, sanitizers, replay tests, and mocked Chromium tests have passed in the recorded validation environment.

The following are not established: real ESP32-S3 compilation in this environment, ADC and microphone accuracy, target timing and memory placement, physical concurrency behavior, NVS behavior under power loss, and real-world detection accuracy.

Read [TEST_RESULTS.txt](TEST_RESULTS.txt) for exact coverage and limitations.

## Documentation

- [Documentation index](docs/README.md)
- [User guide](docs/USER_GUIDE.md)
- [Developer guide](docs/DEVELOPER_GUIDE.md)
- [Mathematical reference](docs/MATHEMATICS.md)
- [Development history](docs/DEVELOPMENT_HISTORY.md)
- [Improvement roadmap](docs/ROADMAP.md)
