# WebFlasher

Open the [Lighthouse Bridge WebFlasher](https://traumlewis.github.io/Lighthouse-Bridge/)
in Chrome or Edge on a computer. It offers the same rs-matter firmware for 14
board profiles. **Detect ESP** identifies the chip family over USB and briefly
restarts the ESP. The board picker then shows profiles for that chip family.
If several match, select your exact model, then choose **Install on ESP**.
Leave **Erase device** unchecked to keep settings.

On the Waveshare ESP32-C3-Zero or ESP32-S3-Zero, hold BOOT and press RESET
while connected over USB to enter download mode. The S3-Zero profile is for
the 4 MB flash / 2 MB PSRAM version, including Zero-M with headers.

The WebFlasher uses four USB segments at board-specific offsets. The partition
table, both 1.875 MiB app slots and NVS addresses match across the profiles.
For subsequent Wi-Fi updates, open the firmware update panel in the dashboard.
When it finds a newer version, select **Download and install** and confirm the
restart. You can also upload the selected board's `.lhota` manually. The ZIP
includes USB segments, OTA, checksums, source and
dependency license notices.

Close the installer to let the USB panel read the setup key and address.
The same connection can read Matter commissioning status via
`LH_INFO` and `LH_MATTER_INFO`. Keys and pairing codes stay in page memory.
You can also retrieve the Matter code from the dashboard after signing in with
your own password.

The site is assembled in a fresh directory so obsolete installers and binaries
disappear when the GitHub Pages workflow publishes it. ESP Web Tools is served from
the checked-in vendor bundle. Its integrity is verified at build time.

See the [main guide](../README.md) for initial Wi-Fi setup and
[firmware build instructions](../firmware/README.md) for local builds.
