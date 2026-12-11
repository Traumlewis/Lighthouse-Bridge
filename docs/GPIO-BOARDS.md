# rs-matter GPIO buttons and board profiles

Candidate 0.1.18 adds two optional momentary buttons. Connect each contact between
its assigned GPIO and GND. The input uses the internal 3.3-V pull-up; do not apply
external voltage. Both bindings start disabled. Sign in with your own password,
open **GPIO buttons**, choose separate GPIOs and assign **All on** / **All off**.
The two actions can be swapped. Saving does not switch any station.

| WebFlasher choice | Example button GPIOs | Flash / PSRAM profile | USB bootloader offset |
| --- | --- | --- | --- |
| ESP-WROOM-32 / ESP-32S | 25 and 26 | 4 MB / disabled | 0x1000 |
| ESP32-KEY (wuxx) | — | 4 MB / none | 0x1000 |
| WeAct ESP32-C3FH4 | 3 and 4 | 4 MB / none | 0x0000 |
| ESP32 C3 SuperMini | 3 and 4 | 4 MB / none | 0x0000 |
| ESP32 S3 SuperMini | 4 and 5 | 4 MB / 2 MB QSPI | 0x0000 |
| Seeed Studio XIAO ESP32-C3 | 3 (D1) and 4 (D2) | 4 MB / none | 0x0000 |
| Seeed Studio XIAO ESP32-S3 | 4 (D3) and 5 (D4) | 8 MB / 8 MB OPI | 0x0000 |
| Waveshare ESP32-C3-Zero | 3 and 4 | 4 MB / none | 0x0000 |
| Waveshare ESP32-S3-Zero | 4 and 5 | 4 MB / 2 MB QSPI | 0x0000 |
| Espressif ESP32-C6-DevKitC-1 | 1 and 2 | 8 MB / none | 0x0000 |
| Seeed Studio XIAO ESP32-C6 | 1 (D1) and 2 (D2) | 4 MB / none | 0x0000 |
| Waveshare ESP32-C6-Zero / Zero-M | 1 and 2 | 8 MB / none | 0x0000 |
| Waveshare ESP32-C6-DEV-KIT | 1 and 2 | 8 or 16 MB / none | 0x0000 |
| ESP32-C6 SuperMini | 1 and 2 | 4 MB / none | 0x0000 |

Use GPIO numbers, not physical header positions. Verify the labels and exposed
pins of your exact board. The supported selection excludes boot straps, flash,
PSRAM, USB, serial and common LED conflicts. BOOT still opens setup after a
five-second hold. It is GPIO9 on C3/C6 and GPIO0 on ESP32/S3, and cannot be assigned.

On C6, Remote Mode uses only GPIOs that the SDK supports for deep-sleep wake.
The XIAO uses the Seeed variant to initialize its antenna switch and offers its
exposed GPIOs. The C6-Zero reserves GPIO8 for its RGB LED and keeps its rear
pads out of the button selector.

The [wuxx ESP32-KEY](https://github.com/wuxx/esp32-key) profile targets the
ESP32-PICO-D4 revision with 4 MB flash. Its CH343P USB-to-serial bridge controls
GPIO0 and reset for flashing. The board does not expose GPIO button inputs.
Use the dashboard to reopen Wi-Fi setup. GPIO actions and Remote Mode are
unavailable on this profile. Hardware verification is pending.

The [Waveshare ESP32-C3-Zero](https://docs.waveshare.com/ESP32-C3-Zero)
reserves GPIO10 for its RGB LED. The
[Waveshare ESP32-S3-Zero](https://docs.waveshare.com/ESP32-S3-Zero) reserves
GPIO21. Both profiles cover the corresponding Zero-M with headers.
The S3 profile targets the 4 MB flash / 2 MB QSPI PSRAM model.
Hardware verification on both Zero boards is pending.

Presses are debounced for 40 ms and never repeat while held. Booting or saving
with a button pressed does not send power: release it before the next press.
All off follows each station's saved SLEEP/STANDBY preference. BLE remains serial
and measured status remains authoritative. Presses blocked during setup, OTA or
restart are discarded rather than replayed. No extra physical station read/write
is introduced merely by configuring a button.

Choose the exact board before installing. Every profile has a separate manifest,
source ZIP and OTA package; image chip IDs are checked before flashing/OTA. All
profiles retain the complete partition table and both existing OTA app slots.
The original ESP32 cannot run C3/S3 firmware. New physical boards need their own
Wi-Fi/assignments/pairing; do not copy raw NVS partitions between chips.

The XIAO profiles use the Arduino core's Seeed board definitions with USB
serial enabled at boot. The [XIAO ESP32-C3](https://wiki.seeedstudio.com/XIAO_ESP32C3_Getting_Started/)
uses 4 MB flash. The standard [XIAO ESP32-S3](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/)
uses 8 MB flash and 8 MB octal PSRAM. The S3 SuperMini uses 4 MB flash and 2 MB
quad PSRAM. Use each board's own OTA package. The S3 profiles check the image's
flash size during OTA. The existing partition table uses the first 4 MB of
flash on all boards.

Pin exclusions follow Espressif's [C3 GPIO reference](https://docs.espressif.com/projects/esp-idf/en/v4.4.4/esp32c3/api-reference/peripherals/gpio.html)
and [S3 GPIO reference](https://docs.espressif.com/projects/esp-idf/en/v4.4.3/esp32s3/api-reference/peripherals/gpio.html).


## Remote Mode (rs-matter 0.1.20)

Save one All on and one All off button on two distinct wake-capable pins.
Wiring stays active-low: connect each momentary switch from its GPIO to GND.
The dashboard lists the available wake pins for the selected firmware:

| Board | Remote Mode wake pins |
| --- | --- |
| ESP-WROOM-32 / ESP-32S | 25, 26, 27, 32, 33 |
| WeAct ESP32-C3FH4 / ESP32 C3 SuperMini | 0, 1, 3, 4, 5 |
| ESP32 S3 SuperMini | 1, 2, 4–18, 21 |
| Seeed Studio XIAO ESP32-C3 | 3, 4, 5 |
| Seeed Studio XIAO ESP32-S3 | 1, 2, 4–9 |
| Waveshare ESP32-C3-Zero | 0, 1, 3, 4, 5 |
| Waveshare ESP32-S3-Zero | 1, 2, 4–18 |

In **GPIO buttons & Remote Mode**, confirm **Activate Remote Mode**. The bridge
reboots and sleeps. A single button wakes it. Release the button to run its
command. All off uses the saved SLEEP/STANDBY preference of each station. The
bridge waits for Bluetooth command results and then returns to deep sleep.
Hold both buttons together for five seconds to leave Remote Mode and restore
the previous home or local Wi-Fi mode. Wi-Fi, Alexa and the dashboard are
unavailable while the bridge is in Remote Mode.

The GPIO wake and sleep current depend on the actual board and wiring.
Physical wake, chord recovery and current draw still need hardware verification.
