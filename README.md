# Ebb Flow Control

[![GitHub release](https://img.shields.io/github/v/release/phofmeier/EbbFlowControl?label=Current%20Release)](https://github.com/phofmeier/EbbFlowControl/releases)
[![Build](https://github.com/phofmeier/EbbFlowControl/actions/workflows/build.yml/badge.svg)](https://github.com/phofmeier/EbbFlowControl/actions/workflows/build.yml)
[![Pre-commit](https://github.com/phofmeier/EbbFlowControl/actions/workflows/pre-commit.yml/badge.svg)](https://github.com/phofmeier/EbbFlowControl/actions/workflows/pre-commit.yml)

Ebb Flow Control is ESP32 firmware for an ebb-and-flow hydroponics system. It schedules the nutrient pump and dimmable grow light and measures the distance to the nutrient solution. It publishes telemetry and accepts schedule updates over MQTT 5.

## Quick start

Connect an ESP32 with 4 MB flash over USB. On the host, run the release helper with Bash, `curl`, `unzip`, and Python with `esptool` 5 installed. Substitute your board's serial port for `/dev/ttyUSB0`.

```sh
./scripts/download_and_flash_release.sh --port /dev/ttyUSB0
```

The helper flashes the **factory** firmware from the latest published GitHub release by default. Pass a release version as the final argument to select it explicitly. Versions with or without a leading `v` are accepted. The `--hard-reset` option erases all flash, including the saved configuration.

To flash manually, download `FactoryBuildFiles.zip` from the release, extract it, and run this from the extracted `build_factory/` directory. [GitHub releases](https://github.com/phofmeier/EbbFlowControl/releases)

```sh
python -m esptool --chip esp32 --port /dev/ttyUSB0 write-flash @flash_project_args
```

### First configuration

1. Join the `EbbFlowControl-Setup` Wi-Fi network using the first QR code or the default password `ebbflowcontrol`.
2. Open the second QR code or visit <http://192.168.4.1/> while connected to the setup network.
3. Enter a board ID from `0` to `255`, the Wi-Fi credentials, and your MQTT 5 broker URI, for example `mqtt://broker.local:1883`. Enter MQTT credentials if your broker requires them. Give each controller sharing a broker a unique board ID.
4. Submit the form. Re-enter any required passwords each time you submit. The controller saves the settings, closes the setup page, joins the configured Wi-Fi network, and downloads and boots the main firmware. The network needs to reach the configured firmware URL and MQTT broker.

| Join the setup Wi-Fi | Open the setup page |
| --- | --- |
| ![Setup Wi-Fi QR code](EbbFlowControl-Setup_wifi_qr.png) | ![Setup page QR code](EbbFlowControl-Setup_connection_url_qr.png) |

## Firmware and OTA updates

- The factory app serves the setup page and installs the main app into an OTA slot. The release bundle `FactoryBuildFiles.zip` contains the factory flash files and setup QR codes.
- The main app runs the controls and MQTT client. It checks for a newer image around local midnight, with a randomized delay of up to one hour. By default it fetches `EbbFlowControl.bin` from the latest GitHub release over HTTPS. Set `CONFIG_OTA_FIRMWARE_UPGRADE_URL` in [menuconfig](#build-configuration) to override the URL.
- Updates alternate between two OTA slots. The main app attempts to mark a new OTA image valid after 25 hours of uptime once both Wi-Fi and MQTT have connected successfully. A restart before validation can trigger rollback.

At startup the main app gives Wi-Fi and SNTP a shared 60-second budget by default (`CONFIG_WIFI_SNTP_INIT_WAIT_TIME_MS`). Pump and light schedules start with synchronized local time if available. If Wi-Fi fails or time synchronization runs out of time, the schedules start on a provisional clock set 10 minutes before the first daily pump cycle, or at midnight for an empty pump schedule. Networking continues in the background. Each successful time sync wakes the pump task to reevaluate its schedule, and the first sync after provisional startup also wakes the light task.

For maintainer instructions on tagging and publishing firmware, see the [release guide](RELEASE.md).

## Hardware

- ESP32 with 4 MB flash
- Active-low relay board and nutrient pump
- HC-SR04 ultrasonic level sensor
- GP8211S I²C DAC and a grow light with a 0–10 V dimmer input

```mermaid
flowchart LR
    Broker[MQTT broker] <-->|Wi-Fi| ESP32
    ESP32 --> Relay[Relay board] --> Pump[Nutrient pump]
    ESP32 -->|I2C| DAC[GP8211S DAC] -->|0–10 V| Light[Grow light]
    ESP32 <-->|Trigger and echo| Sensor[HC-SR04]
```

| Function | Build setting | Default GPIO |
| --- | --- | --- |
| HC-SR04 trigger | `CONFIG_HC_SR04_TRIGGER_PIN` | 5 |
| HC-SR04 echo | `CONFIG_HC_SR04_ECHO_PIN` | 18 |
| Pump relay output | `CONFIG_PUMP_GPIO_OUTPUT_PIN` | 4 |
| GP8211S I²C SCL | `CONFIG_GP8211S_I2C_SCL_PIN` | 22 |
| GP8211S I²C SDA | `CONFIG_GP8211S_I2C_SDA_PIN` | 21 |

## Build and flash

Open the repository in the default [ESP-IDF QEMU devcontainer](.devcontainer/devcontainer.json) for ESP-IDF 6.1.1. To share OpenCode settings and data, ensure `~/.config/opencode` and `~/.local/share/opencode` exist on the host, then use **Dev Containers: Switch Container** in VS Code to select **ESP-IDF QEMU with OpenCode mounts**.

Run these build commands from the repository root inside the devcontainer.

| Task | Command |
| --- | --- |
| Build both images and generate setup QR codes | `./build_all.sh` |
| Build the factory image | `idf.py @profiles/factory build` |
| Build the main image | `idf.py @profiles/app build` |

### Flash over USB from the host

The default devcontainer leaves the serial device on the host. Connect the board and open a host terminal at the same repository checkout. Use a Python environment with `esptool` 5 and `pyserial` installed. Run `python -m serial.tools.list_ports` to find the port and use it in both commands below. Typical ports are `/dev/ttyUSB0` on Linux and `/dev/cu.usbserial-*` on macOS.

To flash the factory build and open its serial monitor, run these commands on the host.

```sh
cd build_factory
python -m esptool --chip esp32 --port /dev/ttyUSB0 write-flash @flash_project_args
python -m serial.tools.miniterm /dev/ttyUSB0 115200
```

For the main build, use `build_app/` as the working directory. Direct serial flashing of the main image writes it to the factory partition. Flash the factory image to restore the setup app. The OTA image is `build_app/EbbFlowControl.bin`.

### Build configuration

Run `idf.py @profiles/app menuconfig` or `idf.py @profiles/factory menuconfig` to edit the selected profile. Each profile has its own generated `sdkconfig` and loads initial values from `sdkconfig.defaults` and `sdkconfig.private`. Keep real credentials out of committed configuration files.

Under **Component config**, **Configuration Application Config** contains defaults for the board ID, Wi-Fi and MQTT credentials, and the maximum number of pump cycles. **Pump Application Config** contains the GPIO and `CONFIG_LOCAL_TIME_ZONE`, which defaults to Central European time with daylight saving. Pump and light schedules use local time. The Wi-Fi, MQTT, and OTA component menus provide the setup network, MQTT topics, and firmware URL settings.

## MQTT configuration

The main firmware subscribes to `ef/efc/config/set` (`CONFIG_MQTT_CONFIG_RECEIVE_TOPIC`). Send a JSON object with the settings to update. An `id` addresses a single board. Omitting `id` applies the update to all subscribed boards. Set the board ID and network credentials through the factory setup page or the build defaults.

If the MQTT client fails to start, local schedules continue and the controller retries MQTT after `CONFIG_MQTT_WAIT_TIME_BETWEEN_RETRY_MS`.

The controller saves valid schedule changes to NVS. If either schedule in a message is invalid, the controller keeps both schedules as they were. It publishes its current configuration on broker connection and after each config message it handles, including messages for another board ID. Match the response by `id` on `ef/efc/static/config`.

This example sets the pump to run for 120 seconds at 08:00, 13:00, and 20:30 on board `0`.

```json
{
  "id": 0,
  "pump_cycles": {
    "pump_time_s": 120,
    "nr_pump_cycles": 3,
    "times_minutes_per_day": [480, 780, 1230]
  }
}
```

### Pump schedule (`pump_cycles`)

| Field | Value |
| --- | --- |
| `pump_time_s` | Pump run time in seconds (`0`–`65535`) |
| `nr_pump_cycles` | Number of daily starts, from `0` to `CONFIG_MAX_NUMBER_PUMP_CYCLES_PER_DAY` (default `24`) |
| `times_minutes_per_day` | Start times in strictly increasing order, as local minutes after midnight (`0`–`1439`) |

Send `nr_pump_cycles` and `times_minutes_per_day` together, with the count matching the array length. To clear the schedule, send `0` and `[]`. You can update `pump_time_s` on its own. At startup and after a clock correction, the pump skips cycles scheduled at or before the current minute. During each boot, the controller keeps pump starts for four local dates in memory to avoid repeating those cycles.

### Light schedule (`light`)

| Field | Value |
| --- | --- |
| `nr_light_changes` | Number of daily changes (`0`–`10`) |
| `times_min_per_day` | Change times in strictly increasing order, as local minutes after midnight (`0`–`1439`) |
| `intensity` | Target DAC values (`0`–`32767`) |
| `rise_time_min` | Ramp duration in minutes (`0`–`255`). Use `0` for an immediate change. |

Send all four light fields together. Each array must have `nr_light_changes` entries. With one entry, the controller applies its intensity immediately and holds it. To turn the light off and clear the schedule, send `0` and three empty arrays.

## MQTT telemetry

All payloads are JSON and contain the board `id`. Timed messages also include `ts`, a local timestamp with microseconds and a UTC offset, for example `2026-03-15T12:34:56.123456+0100`. The status, configuration, and telemetry topics use retained messages. When multiple boards share a topic, a new subscriber receives the last retained message for that topic.

| Default topic | Build setting | Payload fields |
| --- | --- | --- |
| `ef/efc/static/config` | `CONFIG_MQTT_CONFIG_SEND_TOPIC` | `id`, `pump_cycles`, `light`. See [MQTT configuration](#mqtt-configuration). |
| `ef/efc/static/status` | `CONFIG_MQTT_STATUS_TOPIC` | `id`, `connection` (`connected` or `disconnected`), `version`, and `rssi_level` in dBm when a reading is available on connect. The broker publishes the disconnect message as the MQTT last will. |
| `ef/efc/timed/pump` | `CONFIG_MQTT_PUMP_STATUS_TOPIC` | `id`, `ts`, `status` (`start` or `stop`) |
| `ef/efc/timed/light` | `CONFIG_MQTT_LIGHT_STATUS_TOPIC` | `id`, `ts`, `intensity` (commanded DAC value) |
| `ef/efc/timed/level` | `CONFIG_MQTT_LEVEL_STATUS_TOPIC` | `id`, `ts`, `distance_mm` (distance from the sensor to the surface) |
| `ef/efc/timed/heap` | Fixed | `id`, `ts`, `free_heap_size`, `min_free_heap_size`, `store_total_bytes`, `store_used_bytes`, with sizes in bytes |

## Tests

### Native pump schedule tests

Use CMake 3.24 or later and a C11 compiler. The first configure downloads Unity 2.6.1. To use an existing Unity 2.6.1 checkout, add `-DFETCHCONTENT_SOURCE_DIR_UNITY=/path/to/unity` to the configure command.

```sh
cmake -S tests/host -B build_host_tests
cmake --build build_host_tests --config Debug
ctest --test-dir build_host_tests --build-config Debug --output-on-failure
```

### ESP-IDF component tests

Build the separate test app from the repository root in the ESP-IDF environment. It exercises NVS configuration persistence and FreeRTOS pump-state notifications without a network, pump, or sensors.

```sh
idf.py -C tests/device -B "$PWD/build_device_tests" build
```

For an unattended run, keep the ESP-IDF environment active so `esptool.py` is on your `PATH`, and add Espressif's `qemu-system-xtensa` to your `PATH`. CI uses the pytest command below after building both firmware profiles and the test app.

```sh
python -m venv build_device_tests/pytest-env
build_device_tests/pytest-env/bin/python -m pip install -r tests/device/requirements.txt
build_device_tests/pytest-env/bin/python -m pytest -s tests/device/test_controller.py \
  --embedded-services idf,qemu --app-path tests/device --build-dir "$PWD/build_device_tests"
```

To run on hardware, use a spare ESP32 with 4 MB flash. The test app replaces the board's partition table and factory app. Follow the [host flashing steps](#flash-over-usb-from-the-host) from `build_device_tests/`, then enter `*` at the Unity prompt to run all cases.

To flash and run the same suite through pytest, install `tests/device/requirements.txt` in a host Python environment and run the pytest command from the repository root on the host. Substitute `--embedded-services esp,idf --port /dev/ttyUSB0` for `--embedded-services idf,qemu` and use your board's serial port.
