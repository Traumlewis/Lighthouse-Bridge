# Lighthouse Bridge

Control up to 16 Valve Lighthouse V2 base stations over Bluetooth from a local
dashboard, a local HTTP API, or a Matter controller. The bridge uses the
Rust rs-matter stack and presents V2 stations as individual Matter lights.

The 0.1.56 trial also supports HTC Vive Lighthouse V1 over Bluetooth.
Add a V1 station in the dashboard using its Bluetooth address and the
eight-digit BSID from the label. V1 supports individual and group On/Off
through the dashboard, local API and GPIO. Matter continues to expose V2.

[**Open the WebFlasher →**](https://traumlewis.github.io/Lighthouse-Bridge/) ·
[Setup guide](docs/WEBFLASHER.md) · [Version history](VERSION.md)

<img src="docs/dashboard-preview.png" width="760" alt="Lighthouse Bridge web dashboard showing two base stations, group controls and settings">

## Install and set up

1. Open the WebFlasher in desktop Chrome or Edge. Connect the board with a USB
   data cable, select its exact profile and leave **Erase device** unchecked.
2. Read the setup Wi-Fi name and key over USB. Join that Wi-Fi and open
   `http://192.168.4.1/` to connect the bridge to your home network or choose
   Local Mode.
3. Open the dashboard address shown over USB. Sign in with the setup key and
   choose a web password. Discover and assign your base stations.
4. In home-network mode, open **Matter Setup & Smart Home** in the dashboard.
   Generate a pairing code and add the bridge in your Matter controller.

| WebFlasher profile | Flash and hardware |
| --- | --- |
| ESP-WROOM-32 / ESP-32S | 4 MB or more, including CH340 USB-C boards |
| ESP32-KEY (wuxx) | ESP32-PICO-D4, 4 MB flash, CH343P USB serial |
| WeAct ESP32-C3FH4 | 4 MB |
| ESP32 C3 SuperMini | 4 MB |
| ESP32 S3 SuperMini | 4 MB flash, 2 MB QSPI PSRAM |
| Seeed Studio XIAO ESP32-C3 | 4 MB flash |
| Seeed Studio XIAO ESP32-S3 | 8 MB flash, 8 MB OPI PSRAM |
| Waveshare ESP32-C3-Zero / Zero-M | ESP32-C3FH4, 4 MB flash |
| Waveshare ESP32-S3-Zero / Zero-M | ESP32-S3FH4R2, 4 MB flash, 2 MB QSPI PSRAM |
| Espressif ESP32-C6-DevKitC-1 | 8 MB flash, native USB port for setup logs |
| Seeed Studio XIAO ESP32-C6 | 4 MB flash, native USB |
| Waveshare ESP32-C6-Zero / Zero-M | ESP32-C6FH8, 8 MB flash, native USB |
| Waveshare ESP32-C6-DEV-KIT | N8/N16 and header variants, native USB Serial/JTAG through the onboard hub |
| ESP32-C6 SuperMini | 4 MB flash, native USB |

The classic ESP32 and C3 SuperMini were tested with four physical stations and
Alexa. The C6 SuperMini booted after USB installation and served its dashboard
after joining home Wi-Fi. Physical BLE, Matter and OTA testing is pending on
the C6 SuperMini. The other four C6 profiles were verified through local
build, package and WebFlasher checks. All C6 profiles use the first 4 MiB and
the existing two OTA slots.

## Features

| Feature | What it provides |
| --- | --- |
| Station control | Switch individually or together, choose Sleep or Standby, and see measured state and reachability. |
| Matter | Pair over home Wi-Fi. Each station appears as an individual light. |
| Local and Remote modes | Connect directly over local Wi-Fi or use [GPIO buttons](docs/GPIO-BOARDS.md) for Bluetooth control from deep sleep. |
| Dashboard and [local API](docs/API.md) | Manage stations and access, inspect Bluetooth diagnostics, restart, or confirm a factory reset. |

For Wi-Fi updates, choose the `.lhota` that matches your board and upload it in
the dashboard. The OTA container validates the board chip and file integrity.
Use firmware from the project WebFlasher. Keep power connected until it restarts.

## Build

See [firmware build instructions](firmware/README.md) for pinned dependencies,
the nine build commands, and local checks. GitHub Actions builds all nine profiles
and deploys the verified files to the same WebFlasher.

## License

[MIT](LICENSE). See [protocol and dependency sources](docs/SOURCES.md) and the
third-party notices included in the firmware ZIP.

## Trademarks

Valve and Valve Index are trademarks of Valve Corporation.
Lighthouse Bridge is an independent open-source project.
