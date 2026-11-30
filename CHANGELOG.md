# Changelog

Record notable changes under `[UNRELEASED]`. Prefix entries with the release impact, for example `[Patch]` or `[Minor]`.

## [UNRELEASED]

- [Patch] Keep pump shutoff independent of telemetry and wall-clock changes. Share one startup deadline between Wi-Fi and SNTP before starting the controls with synchronized or provisional time.
- [Patch] Preserve pump starts across clock corrections so irrigation resumes after the clock is corrected without repeating recorded cycles.
- [Patch] Retry MQTT startup and restart failures without interrupting local control. Start MQTT if optional user properties are unavailable and publish connection status if signal strength is unavailable.
- [Patch] Close the factory setup server before joining Wi-Fi and remove saved passwords from the setup page and runtime logs.
- [Patch] Validate MQTT schedule updates and apply them as a single configuration change.
- [Patch] Generate firmware release notes from the tagged changelog and open a changelog pull request after stable releases.
- [Patch] Bound the level sensor echo wait to prevent watchdog resets when the sensor is disconnected.
- [Patch] Applied different fixes and small hardening improvements across the firmware (connectivity, updates, configuration, and related tooling).
- [Patch] Update the devcontainer and CI toolchain to ESP-IDF 6.1.1.
- [Patch] Make the devcontainer's OpenCode mounts opt-in and fix its default Docker command.
- [Patch] Run native pump schedule tests and ESP-IDF configuration and state tests in CI, using QEMU for the ESP-IDF tests.
- [Patch] Require passing CI before publishing firmware, verify the factory bundle, and support both legacy and v-prefixed release tags when flashing.
- [Patch] Reset pump schedule tracking at the local date change so midnight cycles can run on consecutive days.
- [Minor] Add level sensor measuring the level of the nutrition solution.
- [Patch] Rework data store and remove duplicated code.

## [0.2.0] - 2026-03-27

- [Patch] Updated IDF version.
- [Minor] Added control for a grow light.

## [0.1.1] - 2026-01-13

- [Patch] Add configuration webpage for network configuration.

## [0.1.0] - 2026-01-03

- [Minor] Add over the air update feature.
- [Minor] Add factory build to load latest version.
- [Minor] Add automatic update scheduler.

## [0.0.1] - 2025-07-11

### Added
- [Patch] Save data logs to the flash if not connected.
- [Patch] Save logging messages if not connected to sent later.
- [Patch] Send value for start and stop of pump.
- [Patch] Wifi and MQTT connection only tries to connect every 10 min after multiple failed attempts.
- [Patch] First Version
