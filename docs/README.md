# SoundAnomaly documentation

## Start by goal

- **Explore without a board:** [offline replay](../README.md#offline-replay-no-hardware-required)
- **Install and use the device:** [user guide](USER_GUIDE.md)
- **Build or modify the firmware:** [developer guide](DEVELOPER_GUIDE.md)
- **Check or compare detector formulas:** [mathematical reference](MATHEMATICS.md)
- **Understand validation coverage:** [test results](../TEST_RESULTS.txt)
- **Review the release history:** [development history](DEVELOPMENT_HISTORY.md)
- **See proposed next work:** [roadmap](ROADMAP.md)

## Documentation conventions

- **Saved profile** means a fitted normal model stored in flash.
- **Working model** means an in-RAM adapted copy.
- **Advisory** means an observational score or status that does not itself trigger the primary alarm.
- **Host validation** means a mock or synthetic test, not physical verification.
- **Ready** means the required context or acoustic data is available; missing measurements are not hidden measurements.

The project is intentionally local and private: the dashboard uses the ESP32 access point, with no cloud account or external asset dependencies.

## Safety and interpretation

An alarm means the monitored sound differs from the current learned normal profile. It does not prove an exact fault, identify a component, or establish a calibrated probability.

Do not use the project for safety shutdown, medical monitoring, legal evidence, or any application where a false negative could cause harm.
