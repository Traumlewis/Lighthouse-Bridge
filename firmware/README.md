# Lighthouse Bridge firmware

The release uses ESP-IDF 5.5.5, NimBLE and Rust with rs-matter. It keeps
both 1.875 MiB OTA slots and the existing NVS and partition layout.
The Arduino build is retained for comparison. The native firmware
uses ArduinoJson only in host comparison tests.

## Build a board

Install Espressif Rust 1.97.0.0 with espup and source its export file.
Use Python 3.12 and the pinned ESP-IDF checkout below.

    mkdir -p .tools
    git init .tools/esp-idf
    git -C .tools/esp-idf remote add origin https://github.com/espressif/esp-idf.git
    git -C .tools/esp-idf fetch --depth 1 origin b774170ff46c393eeb5e495ea37936038d3f4f4f
    git -C .tools/esp-idf checkout --detach FETCH_HEAD
    git -C .tools/esp-idf submodule update --init --recursive --depth 1
    .tools/esp-idf/install.sh esp32,esp32c3,esp32s3,esp32c6
    . .tools/esp-idf/export.sh
    python -m pip install -r tools/requirements-matter-build.txt
    python tools/build_native_idf.py --board c3-supermini --release

Use a separate build directory per chip and flash configuration.
The release workflow assembles all profiles before calling
`python tools/build_pages.py`. Packages are under `dist/rs-matter/`.
Upload the matching `.lhota` file for a Wi-Fi update. The WebFlasher
uses the bootloader, partition table, initial OTA data and application
for USB installation. A clean install erases existing settings.

C6 firmware uses the first 4 MiB on all variants.
Use the native USB Serial/JTAG interface for flashing and setup logs on the
C6 DevKits. The Waveshare DEV-KIT can expose both that port and a CH343 port
through one cable.
