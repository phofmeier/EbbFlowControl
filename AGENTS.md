# AGENTS.md

- This repo contains ESP-IDF firmware for the ESP32. The factory and main entry points are `main/main_factory.c` and `main/main.c`. Component code and Kconfig settings live under `components/`.
- Use the build profiles and test commands in [README.md](README.md). Native tests live in `tests/host/`. The app in `tests/device/` runs the configuration and state component suites under QEMU or on a spare ESP32.
- Keep [README.md](README.md) in sync with setup, build, and MQTT changes. Record notable changes under `[UNRELEASED]` in [CHANGELOG.md](CHANGELOG.md).
