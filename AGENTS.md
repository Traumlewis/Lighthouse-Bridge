# Lighthouse Bridge — project instructions

Read this file before edits. Update it in the same change when requirements,
hardware, architecture, auth, flashing, workflows or verification status
change. Keep current facts. User instructions win.

## Current release

- LH-Bridge 0.1.133 uses the native ESP-IDF 5.5.5 build for all 14
  WebFlasher profiles. This supersedes earlier Arduino release instructions.
  Use tools/build_native_idf.py --release with the pinned IDF and Rust
  toolchains. Keep separate build directories per chip and PSRAM mode.
  The Arduino implementation remains a test reference. Keep diagnostic
  images and device credentials out of release assets.
- Approved C3 SuperMini testing confirmed Identify completion, On and
  Sleep for station 1 and two uploads accepted by the new receiver.
  After the pending-image restart test 0.1.129 was available again.
  USB did not capture the probe marker. The standard image was restored
  and both slots held 0.1.129 before the next trial. Remote Mode was excluded.

## Native development after 0.1.129

- In 0.1.133 Rust sequences the saved-network startup and the five-second
  BOOT gesture. A disconnect while joining schedules a retry after one
  second within the existing 20-second deadline. Keep manual AP setup
  and Local Mode free of automatic joins. Keep hardware I/O and setup
  flag writes in the adapter. Do not log wireless credentials.
  All 14 packages, local Pages, browser and host checks passed.
  Approved C3 SuperMini WLAN OTA from 0.1.132 rejoined home Wi-Fi,
  retaining the previous slot, 16 entries and paired Matter. No radio
  loss was forced. Intermittent HTTP disconnects remain under investigation.

- In the local 0.1.130 trial Rust owns session selection, renewal,
  eviction and revocation, login checks, HTTP dispatch and radio startup
  sequencing. The four 56-byte session slots are foreground-only.
  Keep secret comparisons, credential storage, sockets and SDK calls in
  the adapter. Never retain borrowed cookie bytes or radio configurations.
  Build test OTA packages separately from the published release.
  All 14 packages passed local checks. The C3 SuperMini accepted the
  approved WLAN update and USB confirmed 0.1.130, but it entered AP+STA
  recovery without a home IP. After the owner's manual reconnect,
  authentication, dashboard, configuration, paired Matter and four
  reachable stations passed. Automatic reconnection remains unverified.
- Local 0.1.131 presents scan results in an explicit setup selector.
  Retry empty results up to three times without replacing form inputs.
  Keep manual SSID entry available. C3 SuperMini accepted the approved
  OTA from 0.1.130. USB confirmed 0.1.131 and AP+STA recovery again.
  A later manual setup timed out with no clients. Home Wi-Fi, dashboard,
  configuration and paired Matter recovered on automatic restart.
  The owner subsequently reported working setup.
- In local 0.1.132 keep the network selector inside the Wi-Fi name
  field. Only the editable SSID is submitted. Preserve manual input
  during refresh and keep the picker accessible by keyboard.
  Approved C3 SuperMini WLAN OTA retained 0.1.131. Automatic home
  reconnection, dashboard, configuration and paired Matter passed.
  The inline picker still needs a physical setup-mode test.

## Scope and device authorization

- Work on `main` in `Traumlewis/Lighthouse-Bridge`. The owner authorized the
  consolidation to rs-matter, cleanup of legacy builds and WebFlashers, and
  publication through GitHub Pages. Preserve Git history.
- Ask explicitly before any device change, including firmware writes, restart,
  factory reset and commissioning. Previous approvals cover only the specified
  actions, including the 0.1.29 OTA. Credentials do not grant standing approval.
  Read-only checks may proceed.
- One firmware family, rs-matter, with fourteen WebFlasher profiles. Classic
  ESP-WROOM-32 / ESP-32S with at least 4 MB flash and CH340 USB-C is the owner’s
  board. Also build WeAct ESP32-C3FH4, C3 SuperMini, S3 SuperMini, and Seeed
  Studio XIAO ESP32-C3 and ESP32-S3. The SuperMini S3 uses 4 MB flash and 2 MB
  QSPI PSRAM. The standard XIAO S3 uses 8 MB flash and 8 MB OPI PSRAM; the
  same partition table uses its first 4 MB. Keep the chip and S3 flash
  capacity checks in OTA. The XIAO builds have board-specific GPIO allowlists
  for exposed pins and USB CDC on boot. An owner C3 booted 0.1.30 on home Wi-Fi
  and discovered four stations, with severe heap pressure and truncated
  dashboard transfers. Full C3/S3 hardware verification is pending.
  The wuxx ESP32-KEY profile targets the ESP32-PICO-D4 with 4 MB flash,
  DIO at 40 MHz and CH343P USB serial. Both OTA slots use the existing
  classic ESP32 layout. Keep its GPIO-button allowlist empty because the
  board exposes no button inputs. All seven local packages and Pages
  assembly passed. The ESP32-KEY image uses 1,951,984 of 1,966,080 app-slot
  bytes. Browser checks verified board selection and rejected a wrong
  bootloader offset. Hardware verification is pending.
  The Waveshare ESP32-C3-Zero targets ESP32-C3FH4 with 4 MB flash.
  The ESP32-S3-Zero targets ESP32-S3FH4R2 with 4 MB flash and 2 MB QSPI
  PSRAM. Both use native USB and the existing partition table, and cover
  the Zero-M models with headers. Keep GPIO10 on the C3-Zero and GPIO21
  on the S3-Zero unavailable for GPIO buttons and Remote Mode because
  they drive onboard RGB LEDs. Physical Zero verification is pending.
- The C6 WebFlasher profiles are Espressif DevKitC-1 (8 MiB), Seeed XIAO
  (4 MiB), Waveshare C6-Zero/Zero-M (8 MiB), Waveshare C6-DEV-KIT
  N8/N16 including header variants, and C6 SuperMini (4 MiB).
  They use separate firmware identities and manifests with the first
  4 MiB of flash, DIO at 40 MHz, native USB CDC and bootloader offset 0.
  Use the Seeed Arduino variant to initialize its antenna switch.
  Build the SDK with `tools/prepare_c6_sdk.py` before compiling C6 firmware.
  Keep the ESP-IDF origin configured so Git can resolve relative submodule
  URLs when Actions checks out the pinned revision from scratch.
  The isolated overlay and staged NimBLE adjustment are part of the CI
  and source package build recipe. The profiles use image chip ID 13 and
  the unchanged OTA/NVS layout.
  Keep the RISC-V outliner disabled and validate C6 ROM/IRAM addresses.
  Use GPIO9 for BOOT and exclude the SuperMini's LED, strap and USB pins
  from configurable buttons. Limit remote wake to allowed LP GPIOs.
  The first 0.1.64 link produced a 2,105,488-byte image, exceeding the
  1,966,080-byte slot by 139,408 bytes. Arduino rejected it and emitted a
  NimBLE NPL type mismatch warning. Resolve the size and validate the
  NimBLE interface before a hardware trial. USB passthrough enumerated
  serial devices, but no ESP32-C6 ROM handshake completed. No write or
  physical verification took place.
  The isolated SDK trial uses the Arduino 3.3.12 SDK's exact ESP-IDF
  5.5.5 revision `b774170ff46` and GCC 14.2.0 in
  `.tools/c6-sdk-trial/`. Rebuild public SDK components for size and
  link with the generated linker scripts. Preserve the radio driver
  archives, IPv4/IPv6, Wi-Fi setup and security, local BLE central/GATT
  client, rs-matter and both OTA slots. The trial omits unused Thread
  and 802.15.4 SDK components. It stages a NimBLE-Arduino 2.5.2 header
  copy that matches the C6 SDK's additional NPL function table member.
  The first linked SDK trial used 2,017,600 app bytes, saving 87,888
  bytes. It passed the cache-safe libc, diagnostic, Wi-Fi init and OTA
  writer symbol checks. It exceeded the slot by 51,520 bytes.
  The next trial also enabled RISC-V register save/restore helpers,
  kept DIO at 40 MHz, and omitted the unused BLE Mesh stack and flash
  core dump writer. The production partition table has no core dump
  partition. The panic print/reboot behavior and bridge diagnostics
  remain enabled. The app used 1,980,624 bytes. Linking the rebuilt
  mbedTLS archives with the same algorithms then reduced it to
  1,975,968 bytes, a saving of 129,520 bytes from the stock SDK build
  and 9,888 bytes above the slot. The final ELF passed the cache-safe
  libc, diagnostic, Wi-Fi init and OTA writer symbol checks and had
  all 26 linked register helpers in IRAM. The NimBLE type warning did
  not recur and the generated partition binary matched the baseline.
  The C6 board and linker tests passed. Neither SDK trial produced
  a flashable package or ran on hardware.
  The follow-up shares the setup portal's translation code, uses the
  original DOM text for English, and removes an overwritten copy of
  the Wi-Fi portal style. This saved 624 bytes. Share JSON document
  serialization for HTTP, USB and NVS, preserving payloads and write
  contracts, to save another 1,008 bytes in the measured build.
  A Rust Matter dispatch and inlining trial passed all eight Rust tests
  but grew the image by 48 bytes and was reverted. For C6 only, the
  builder uses RustCrypto's compact software SHA-2 and AES backends
  with the same algorithms and Matter options. With the local rebuilt
  SDK the app fits at 1,958,896 bytes, leaving 7,184 bytes per slot.
  The optimized ELF, IRAM helpers, USB manifest, offsets, partition
  binary, OTA payload, package checksums and ZIP passed local checks.
  Compact software AES-128 and SHA-256 passed known-answer vectors.
  The 0.1.68 crypto audit rebuilt C6 and C3 SuperMini with 1,920,880 and
  1,946,096 app bytes, respectively. Their linked RustCrypto SHA-256
  compression symbols occupy 548 and 12,994 bytes. ESP-IDF's SHA-256
  implementation is also live. The disassembly shows SDK flash-image
  verification calling it and the Wi-Fi supplicant calling mbedTLS
  PBKDF2. Application callers include password hashing, remembered
  session digests and OTA package validation. Moving only those callers
  to Rust would leave the SDK callers in place.
  An isolated C3 SuperMini build with only RustCrypto's compact SHA-2
  backend enabled used 1,933,664 app bytes, saving 12,432 bytes and
  leaving 32,416 bytes per slot. Static RAM remained 54,328 bytes.
  The partition table, bootloader and boot-app0 matched the baseline.
  OTA payload, package checksums and ELF guards passed. Eleven SHA-256,
  HMAC-SHA256 and PBKDF2-HMAC-SHA256 reference vectors agreed between
  both software backends. All eight Rust release tests passed with the
  compact backend on the host. Use the same compact SHA-2 backend for
  all profiles. From 0.1.70 use compact RustCrypto AES on all profiles.
  Isolated compact AES builds against local 0.1.69 saved 2,960 bytes
  on C3-Zero, 2,496 on classic ESP32 and 2,480 on S3 SuperMini.
  The respective free bytes per app slot were 32,064, 41,440 and
  102,432. Static RAM and pre-app segments were unchanged. USB layout,
  OTA payloads, checksums and ELF guards passed. Both software backends
  passed the AES-128 reference vector and 80 host AES-CCM cases against
  an independent reference, including rejection of altered tags.
  Local 0.1.70 packages and isolated Pages assembly passed on C3-Zero,
  classic ESP32 and S3 SuperMini with 32,064, 41,456 and 102,464 bytes
  free per slot respectively. Dashboard browser checks passed.
  Opening the C3-Zero USB port appeared to reset the board on 0.1.69.
  The owner-authorized WLAN OTA succeeded on the first upload. The
  exact 0.1.70 dashboard, login, 16 entries, four reachable stations,
  paired Matter status and previous slot 0.1.69 were verified.
  Station 1 reported booting 2,501 ms after the On request and confirmed
  sleep 5,280 ms after the next request. Full On was not observed before
  sleep. No baseline command was observed on 0.1.69. No new commissioning
  or physical compact AES test on classic ESP32 or S3 was performed.
  A subsequent 10-minute C3-Zero 0.1.70 test used the existing Alexa
  pairing. Station 1 reached On seven times, with six intervening sleep
  states, and was last observed On. All 120 HTTP status samples showed
  16 entries, four reachable stations and Matter ready and paired.
  No BLE_NO_MEMORY appeared in those samples. Ten dashboard reloads
  matched the initial payload and uptime increased throughout.
  Sampled free heap ranged from 9,224 to 18,748 bytes. The smallest
  observed largest data block was 7,668 bytes. The sum of per-region
  minimum free heap values reached 148 bytes. HTTP sampling does not
  rule out transient allocation failures between requests.
  The local 0.1.71 C3 trial holds station snapshots in at most 1,920
  bytes of request-local loop stack. Keep the existing stack reservations,
  separate discovery allocations, two-pass snapshot, response pacing and
  BLE memory guard. Native tests verified byte-identical compact and full
  output, zero station heap allocations, and cleanup after partial discovery
  allocation failures. AddressSanitizer and UndefinedBehaviorSanitizer passed.
  On C3, authenticated status accepts memory=1 for allocation, DMA and
  stack counters. Count failed attempts even when UART output is throttled.
  Counts during HTTP include concurrent activity and do not identify
  the allocating task. The C3-Zero image uses 1,934,752 bytes with 31,328
  free per slot and 54,344 bytes of static RAM. Both new heap-hook counters
  were verified in internal DRAM. The owner-approved WLAN update from
  0.1.70 succeeded on the first attempt. The board served the expected
  dashboard, retained Wi-Fi, web login, all 16 entries and Matter pairing,
  and offered 0.1.70 in the other slot.
  Both three-minute samples completed 36 status requests and three
  dashboard reloads. Median sampled free heap was 16,808 bytes before
  and 19,402 after OTA. Different uptimes limit direct comparison.
  By the last 0.1.71 status sample, 29 allocation attempts had failed,
  20 requesting 2,312 bytes and nine requiring DMA. Of the 29, 24
  occurred during HTTP transfers. The BLE guard counted zero refusals.
  Minimum sampled foreground and worker stack headroom was 6,548 and
  3,452 bytes respectively. All four real stations were reachable from
  the second sample onward. Long-term fragmentation remains untested.
  The local follow-up found 442 logged 2,312-byte allocation failures
  across eight historical logs, all with capabilities 0x1800 (internal
  and default). The 0.1.71 C3 ELF shows Wi-Fi allocation functions
  forwarding to the standard allocator. The NimBLE platform allocator
  uses 0x804. Size and capabilities alone cannot identify the caller.
  The owner subsequently authorized a WLAN test of the isolated
  0.1.72 C3-Zero diagnostic build. Installation succeeded on the first
  upload. Its dashboard matched, with 0.1.71 available in the other
  slot. The three-minute cutoff left 35 complete status samples and
  two verified dashboard reloads. All samples showed 16 entries, four
  reachable stations, paired Matter and no BLE memory refusals or reset.
  All 11 failed 2,312-byte requests ran in the Wi-Fi task with caps
  0x1800 and the same return PC. The matching ELF and map identify
  esf_buf_alloc_dynamic in libpp.a(esf_buf.o). Two additional attempts
  required DMA. All 13 occurred during HTTP transfers. The direction
  of the Wi-Fi traffic is unknown. The allocator wrappers are local
  diagnostics only.
  The isolated 0.1.73 C3-Zero trial checks for a 4,096-byte internal
  default block alongside the existing 2,048-byte DMA guard. Extra
  waits are limited to four 12 ms retries per chunk and 24 per response.
  Native transport tests and package checks passed. Owner-approved WLAN
  OTA succeeded and 0.1.72 remains available. The monitor stopped after
  120 seconds when the loop stack low-water mark fell from 6,376 to 712
  bytes between samples. No reset occurred. All 25 status samples and
  both dashboard reads passed with all four real stations reachable.
  Over the same 120 seconds, 0.1.72 recorded nine 2,312-byte and two
  DMA failures versus seven and zero on 0.1.73. Eight extra waits were
  counted. This single comparison does not establish a causal improvement
  or explain the stack low-water mark. Keep the trial out of releases.
  The isolated 0.1.74 C3-Zero diagnostic build recorded foreground
  stack low-water marks around HTTP and Matter calls. The owner-approved
  WLAN upload disconnected on the first attempt. The board stayed on
  0.1.73 until the second upload succeeded at 7 ms per 256-byte block.
  The dashboard matched and the previous slot reported 0.1.73.
  All 35 status requests and two dashboard reloads passed in 170 seconds.
  Four physical stations remained reachable and Matter stayed paired.
  The lowest observed reserve was 6,376 bytes during the Matter pump
  inside a compact status write. The stack pointer was already 6,496
  bytes below the loop reference on entering that probe. Five 2,312-byte
  allocation failures occurred, with no DMA failures or extra RAM waits.
  The 712-byte minimum did not recur and its cause remains unconfirmed.
  Release 0.1.75 combines the compact AES and C3 snapshot changes from
  0.1.70 and 0.1.71. Guard the two new C3 counters in the linked ELF.
  Keep the 0.1.72–0.1.74 allocator wrappers, experimental pacing and
  phase probes out of production. The next C3 investigation is reducing
  nested Matter polling during status transfers. See docs/VALIDATION.md.
  Actions run 49361441498 published 0.1.75 from 5e6c447. All 14 local
  profiles built and 29 Python tests passed. Live USB and OTA packages,
  manifests, checksums, source ZIPs and EN/DE browser checks passed for
  all profiles. Published app slots have 31,360–121,904 bytes free.
  The owner’s C3 SuperMini was observed running 0.1.75.
  Local C3 trial only. Poll Matter before entering the non-inlined
  status handler and at 24 ms intervals on successful writes. Keep
  polling on every socket retry and after handleClient. In the native
  16-write simulation at 12 ms spacing, seven nested polls and one
  initial poll ran. HTTP pressure, deadline, timer wrap, status and
  sanitizer checks passed. Keep this trial separate from published 0.1.75.
  The C3 SuperMini on 0.1.75 reported a loop minimum of 600 bytes
  after about 96 minutes. The owner-approved isolated 0.1.76 WLAN
  upload disconnected at 7 ms per 256 bytes. After a prepare timeout
  and reservation expiry the 5 ms retry succeeded, retaining 0.1.75.
  All 35 samples over 170 seconds retained 16 entries and paired Matter.
  Four stations were reachable from sample two onward. Both dashboard
  downloads matched. Loop and worker minima were 6,408 and 3,340 bytes.
  There were 31 failed 2,312-byte requests, 41 DMA failures and zero BLE
  refusals. Different uptimes preclude a stack or allocation comparison.
  Alexa latency and the cause of the earlier minimum remain unverified.
  The local adoption builds save 12,432 bytes on WeAct C3 and C3
  SuperMini and 12,448 bytes on C3-Zero, with 32,416–32,432 bytes free
  per app slot. All three still use 54,328 bytes of static RAM. The C6
  SuperMini regression build matched its previous app and RAM sizes.
  Verify the retained 548-byte Rust SHA-256 compression routine, ELF
  guards, matching bootloader and partition segments, and OTA payloads.
  The XIAO C3 saves 12,464 bytes and has 50,464 bytes free per slot.
  The classic ESP32 saves 11,200 bytes. ESP32-KEY and all three S3
  profiles save 11,184 bytes each. The linked Xtensa SHA-256 compression
  routine shrank from 11,714 to 525 bytes. Static RAM was unchanged
  on all six follow-up builds. ELF, USB and OTA payload, checksum and
  unchanged pre-app segment checks passed, as did 28 Python tests.
  Physical OTA with this change remains untested on classic ESP32,
  S3 and C3. Classic ESP32 and S3 commissioning remain untested.
  The owner-authorized C3-Zero USB trial backed up the active 0.1.67
  app and verified its image digest. The local compact 0.1.68 app
  (1,933,648 bytes) was written and hash-verified in app0 only.
  The ROM bootloader still answered after the automatic reset.
  After the owner reconnected USB, 0.1.68 rejoined home Wi-Fi.
  The login endpoint answered and the dashboard matched the built
  payload exactly. USB reported 16 stations, four reachable, Matter
  ready and paired with its commissioning window closed. Operational
  Matter DNS-SD answered. The owner-authorized C3-Zero pairing window
  closed after 31 seconds. The allocation failure count stayed at eight
  throughout the sample. The log included unsupported attribute,
  command and cluster responses and a successful attribute write.
  The owner confirmed that Alexa showed the bridge and all four real
  stations after setup. The paired flag was already true before the
  test. At 396 seconds uptime, USB still reported Matter ready and
  paired, no Matter error and four reachable stations. Switching from
  Alexa was not tested during this trial.
  Evaluate a Rust application on ESP-IDF one subsystem at a time.
  Preserve the Wi-Fi and web-auth records, Matter fabrics and endpoint
  identities, and the complete two-slot OTA layout. Before adopting a
  migration, verify a normal WLAN OTA from the previous firmware on the
  C6, including Wi-Fi reconnect, existing web credentials and remembered
  login, and control from the existing Matter pairing. Rebuild the C3
  for flash-size regression checks.
  The local first Rust migration trial enables LH_RUST_CONFIG in the
  Arduino sketch. Keep the native C++ validators as the comparison
  baseline. Run bash test/check_rs_config.sh for byte-level comparison
  and integration through the C ABI. Do not treat the trial as hardware
  verified. The C6 OTA and persistence checks above remain open.
  Owner-approved isolated 0.1.86 C3 SuperMini WLAN OTA from 0.1.84
  succeeded in 31.8 s. The previous slot retained 0.1.84. Password
  login, dashboard bytes and the configuration digest matched. At
  9.8 s uptime four stations were reachable among 16 entries and
  Matter reported ready and paired. No controller commands were tested.
  The local second Rust trial enables LH_RUST_STATUS for station and
  discovery JSON rows. Keep status capture, header, two-pass length
  calculation, transport pacing and BLE/Matter state ownership in C++.
  The synchronous ABI borrows frozen strings and a bounded sink only.
  Run bash test/check_rs_config.sh for reference comparisons. The
  owner-approved 0.1.87 C3 SuperMini WLAN OTA succeeded in 31.5 s.
  The 13-request hardware check passed with 8,548 bytes minimum loop
  stack reserve. Different uptimes limit comparison with 0.1.86. See
  docs/VALIDATION.md. C6 hardware verification remains open.
  The local GET /api/status trial moves query option interpretation
  and top-level JSON fields to Rust. Preserve authentication before query
  handling, omit memory counters outside C3, and keep both passes on one
  frozen snapshot. HTTP routing, headers and socket ownership stay in C++.
  Host route comparisons and C3/C6 packages passed. Owner-approved
  0.1.88 C3 SuperMini WLAN OTA succeeded in 34 s, retaining 0.1.87.
  Login, dashboard, configuration digest, station keys and Matter
  status passed. See docs/VALIDATION.md for latency and stack measurements.
  The new status handler remains untested on C6 hardware.
  The owner-approved isolated C3 SuperMini 0.1.89 diagnostic OTA
  retained 0.1.88. All 43 status reads passed. In four long stalls
  before chunk nine, the DMA guard deferred sending 23 times each.
  See docs/VALIDATION.md. Keep the 2,048-byte guard and exclude the
  isolated timing probes from release builds. The 0.1.90 early wait
  experiment worsened latency and is excluded. The approved slot switch
  restored 0.1.89 with 0.1.90 inactive. One truncated status response
  was followed by three successful reads. HTTP reliability remains open.
  The isolated 0.1.91 trial uses Rust to plan power, scan and refresh
  requests. Keep authorization, locks and BLE queue ownership in C++.
  Native comparisons, eight Rust tests and C3/C6 SuperMini packages passed.
  Owner-approved C3 SuperMini WLAN OTA retained 0.1.89. Login, dashboard,
  configuration, paired Matter status, invalid command rejection, refresh
  acceptance and discovery passed. No physical switching or C6 hardware
  test was performed. See docs/VALIDATION.md.
  The isolated 0.1.92 trial serializes common errors and simple HTTP 202
  acknowledgments in Rust. Keep HTTP headers and transport in C++.
  Native comparisons, eight Rust tests and both SuperMini packages passed.
  Approved C3 OTA retained 0.1.91. Both invalid power responses and the
  refresh acknowledgment matched. C6 hardware verification remains open.
  The isolated 0.1.93 trial borrows flat /api/power JSON in Rust after
  authorization. Keep the 8192-byte limit and the non-inlined ArduinoJson
  compatibility decoder for escaped values and extended bodies. Native
  comparisons, eight Rust tests and both SuperMini packages passed.
  Approved C3 OTA retained 0.1.92. Login, configuration, dashboard,
  paired Matter status and two invalid power requests passed.
  Physical switching and C6 hardware verification remain open.
  The isolated 0.1.94 parser trial checks string boundaries directly
  and reuses the String decoder. Native tests, eight Rust tests and C3/C6
  packages passed. The approved C3 OTA succeeded on retry and retained
  0.1.93. See docs/VALIDATION.md. C6 hardware remains untested for this trial.
  The isolated 0.1.95 trial moves station slot reservation, allocation
  and persistent ID counter rules into Rust. Keep the 16-slot mask and
  retired group ID in sync with bridge_core.h. Both SuperMini packages
  passed. The approved C3 OTA succeeded on retry, retaining 0.1.94 and
  the 16 assignments. Live edits and C6 hardware remain untested.
  The isolated 0.1.96 trial moves station field resolution and duplicate
  checks into Rust. Keep StationConfig offsets checked against Station and
  run bash test/check_rs_config.sh for native comparisons. Both packages
  passed. The approved C3 OTA retained 0.1.95 and all assignments. No
  live edits or C6 hardware validation. See docs/VALIDATION.md.
  The isolated 0.1.97 trial streams station records, save replies and
  backup station arrays through Rust. Preserve the two-pass writer and
  C++ NVS commit path. Both packages and 68 byte comparisons passed.
  Approved C3 OTA and one unchanged 16-station save retained the exported
  configuration and paired Matter status across both restarts.
  The isolated 0.1.98 trial uses Rust for GPIO binding validation,
  debounce and remote gestures. Keep board pin policies and hardware
  I/O in C++. Eleven host variants and both SuperMini packages passed.
  Approved C3 OTA retained 0.1.97 and the complete exported settings.
  Physical button, deep sleep and C6 hardware checks remain open.
  The isolated 0.1.99 trial covers backup serialization and ID matching,
  login and network decisions, OTA validation, HTTP writes and BLE command
  handling. Keep Arduino hardware adapters and the two OTA slots. See
  docs/VALIDATION.md for the remaining dependencies. Classic ESP32 and
  C3/S3/C6 SuperMini packages passed local verification. Approved C3 OTA
  retained 0.1.98. Login, export, backup dry run and Matter status passed.
  In the isolated 0.1.100 trial use RustStore for typed NVS access
  in place of Preferences, preserving namespace, key and type. Keep
  the dedicated reset, configuration and Matter blob operations.
  Use esp_ota_write with sequential erase for every dashboard profile.
  Reject a linked Arduino Update writer. LH_RUST_HTTP uses Rust for
  HTTP request framing and streaming with a NetworkServer adapter,
  explicit routes and one request per connection. WiFiManager still
  uses WebServer for setup. Run bash test/check_rs_config.sh for
  storage, framing and socket regressions. See docs/VALIDATION.md.
  Four local profiles passed packaging and replay. The approved C3
  SuperMini OTA succeeded on retry and retained 0.1.99. A single
  unchanged save of 16 assignments restarted the bridge as expected.
  Login, dashboard, export and Matter status passed after both boots.
  The authorized 0.1.101 WLAN OTA through the 0.1.100 Rust receiver
  took 42.1 seconds. Both application packages used 1,906,944 bytes
  on C3 SuperMini. Login, dashboard, full export, backup validation,
  16 assignments, four reachable stations and paired Matter passed.
  Trial 0.1.102 removes WiFiManager and Arduino WebServer from the
  firmware build. Rust controls Wi-Fi startup decisions and form
  validation. Keep radio, DNS and flash access in the hardware adapter.
  Setup and dashboard routes must remain mutually exclusive. Preserve
  local confirmation, the 180-second manual setup timeout and indefinite
  initial setup. Reject linked legacy servers and require the Rust
  handlers and ESP-IDF OTA writer. The approved 0.1.102 C3 SuperMini
  OTA retained 0.1.101. Home Wi-Fi, login, dashboard, unchanged settings,
  four reachable stations and paired Matter passed. After the owner
  selected Local Mode, C3 USB diagnostics confirmed AP-only operation,
  16 entries, four reachable stations and paused Matter. Local HTTP
  showed an incomplete dashboard write with 49,140 bytes minimum
  largest DMA block and no allocation failures, then a complete
  30,509-byte write in 502 ms and successful compact status. The
  disconnect cause, failed joins and C6 checks remain open. Subsequent
  USB diagnostics confirmed home Wi-Fi and paired Matter on 0.1.102.
  The isolated 0.1.103 trial gives only the Local Mode dashboard GET
  5 seconds without progress and 10 seconds total. Keep 2.5/8 seconds
  for other responses. Log incomplete socket writes with reason,
  last errno, DMA guard, byte counts and elapsed time. The approved
  C3 SuperMini WLAN OTA retained 0.1.102. Five home-network reloads
  passed with 16 entries, four reachable and paired Matter. The
  owner confirmed that the Local Mode dashboard, Wi-Fi scan and
  reconnection worked on C3 SuperMini 0.1.103 on retest.
  Trial 0.1.104 uses LH_RUST_SCAN for allocation-free discovery and
  retry report handling. The worker retains the GAP operation and
  callback lifetime. Keep NimBLE-Arduino as the single host until
  client, GATT and host initialization can switch together. The
  stock classic ESP32 SDK selects Bluedroid. Run the native and Rust
  scan comparisons in test/check_rs_config.sh.
  The approved 0.1.104 C3 SuperMini WLAN OTA retained 0.1.103.
  Active scans before and after found the same four assigned devices.
  No switching or forced retry test was performed.
  In the isolated 0.1.105 trial Rust sequences read-only connections,
  power reads and device information queries. Keep NimBLE-Arduino as
  the synchronous client and GATT adapter. The last attribute is borrowed
  only until the next read. Writes, Identify and post-write reads retain
  their existing path. Approved C3 SuperMini OTA retained 0.1.104.
  Station 1 returned all eight information fields unchanged. Four
  stations were reachable and Matter remained paired. See docs/VALIDATION.md.
  In the isolated 0.1.106 trial Rust also controls power writes,
  Identify, response preference and readback timing. Keep the NimBLE
  adapter synchronous and retain the selected characteristic through
  readback. A failed read after a successful power write is reported
  as ReadFailed with the write accepted. Keep worker retry policy and
  client cleanup in C++. Approved C3 SuperMini OTA retained 0.1.105.
  Station 1 completed Identify without a reported error and confirmed
  On and Sleep via the dashboard API. See docs/VALIDATION.md.
  In the isolated 0.1.107 trial Rust selects the next BLE job, ranks
  station reads and writes, rechecks pending commands after recovery
  scans and calculates retry delays. Borrow one row at a time under the
  existing worker lock. Keep generation checks, queue mutation, C3
  memory deferral, radio I/O and FreeRTOS waits in C++. Retain the C++
  selection helpers as the differential oracle in test/test_rs_worker.cpp.
  Run bash test/check_rs_config.sh for the 50,000 queue comparisons.
  Approved C3 OTA retained 0.1.106. All four real stations refreshed.
  On 0.1.107 the last three test slots eventually recorded failures
  at 302–308 seconds uptime. In trial 0.1.108 use a separate cursor for
  ordinary reads. Priority refreshes, confirmations and recovery probes
  must not consume this rotation. Approved C3 SuperMini OTA retained
  0.1.107. All 16 entries completed within 80.4 seconds of the refresh
  baseline, including the twelve absent peers. See docs/VALIDATION.md.
  In isolated trial 0.1.109 use direct NimBLE C GATT discovery, reads
  and writes. Keep NimBLE-Arduino 2.5.2 as the only host, connection
  owner and security adapter. One BLE worker owns the single active
  transaction. Late callbacks must never access expired stack frames.
  Run test/check_rs_config.sh for mock GATT tests. Approved C3
  SuperMini OTA retained 0.1.108. Station 1 information matched and
  four stations were reachable. Station 1 completed Identify and
  confirmed On and Sleep over direct GATT. See docs/VALIDATION.md.
  In isolated trial 0.1.110 use Rust for connection address, timeout,
  establishment guard and retry policy, GATT service selection, read
  fallback, response and security retries. Keep SDK event structures,
  mbuf handling and host synchronization in C++ with one link at a time.
  The selected build still needs NimBLE-Arduino for its host and lifecycle.
  SDK-only comparison binaries are local experiments, not OTA candidates.
  The approved C3 SuperMini WLAN OTA retained 0.1.109. Station 1 returned
  identical information and confirmed On then Sleep. See docs/VALIDATION.md.
  In local 0.1.116 Rust waits for encryption and disconnect completion.
  Keep callback-visible state in the SDK adapter. The Arduino build's
  optional --sdk-ble trial uses ESP-IDF NimBLE on C3, S3 and C6. Preserve
  the default release host until hardware verification is complete.
  Use tools/build_native_idf.py for isolated native OTA packages for all
  14 profiles with the pinned IDF. Preserve variant
  GPIO policies, XIAO C6 antenna selection and XIAO S3 octal PSRAM with
  an 8 MiB image header. Keep rollback enabled and confirm pending images
  only after the portal or dashboard listener starts. Use buffered USB
  Serial/JTAG where supported and delimit responses after partial logs.
  No Arduino core or NimBLE-Arduino is linked in this path. Preserve the
  one-link central/observer host, NVS and both OTA slots. See
  docs/VALIDATION.md for checks. Approved native C3 SuperMini WLAN OTA
  retained 0.1.115. Login, export, dashboard, four reachable stations
  and paired Matter passed. The owner confirmed Alexa switching on
  the C3 SuperMini after OTA. USB LH_INFO failed on 0.1.117.
  Native 0.1.118 restored USB replies but did not offer 0.1.117 for
  rollback. Native 0.1.119 offered 0.1.118 and passed the C3 WLAN,
  dashboard, BLE scan, station info and configuration checks. Keep
  native trials separate from the published WebFlasher.
  Approved C3 SuperMini OTA to 0.1.120 retained 0.1.119. Login, export,
  12 dashboard reads, BLE discovery, station 1 info, paired Matter and
  USB query retries passed. An incomplete startup record was discarded.
  No forced rollback or power commands. All 14 native 0.1.120 packages
  passed local OTA replay and slot checks. See docs/VALIDATION.md.
  Approved manual C3 SuperMini slot switches 0.1.120 to 0.1.119 and back
  passed both reboot checks. Automatic rollback remains untested.
  In native 0.1.129 Rust handles individual and group write retries,
  scan publication, Identify results, worker admission and exit timing.
  Keep radio, mutex, task and flash operations in the adapter. Both
  upload transports use lh_upload_event. Require a second owner check
  before selecting the new boot image. See docs/VALIDATION.md.
  All 14 packages passed local checks. Approved C3 SuperMini WLAN
  OTA retained 0.1.128. Configuration, paired Matter, all 16 read
  attempts, discovery and station 1 information passed. Verify the
  new receiver on the next authorized OTA. No live writes to stations.
  In native 0.1.128 Rust takes BLE jobs, checks read resumption,
  handles read completion and retry timing, and decides whether a
  successful V1 write needs another attempt. Keep the 12-byte WorkerJob
  and StationReadRetry layouts aligned. Borrow state only under the
  worker lock. Radio calls, logging and task delays remain in C++.
  Compare against the Arduino reference via test/check_rs_config.sh.
  All 14 native packages passed replay and slot checks. Approved
  C3 SuperMini WLAN OTA retained 0.1.127. All 16 entries recorded
  attempts within 77.829 seconds of the baseline. Four stations were
  reachable and Matter stayed paired. No switching. See docs/VALIDATION.md.
  In native 0.1.127 Rust binds the 35 operational and nine portal
  routes, selects access policy, formats HTTP response headers and
  manages station connectivity, retries and network changes. Keep
  OTA streaming authorization and final owner checks in the adapter.
  Match each Rust route with one handler before the listener starts.
  Preserve the distinct Arduino dispatcher guard. Test both via
  bash test/check_rs_config.sh. All 14 profiles passed local checks.
  Approved C3 SuperMini OTA retained 0.1.126. Home Wi-Fi, authenticated
  and public HTTP checks, dashboard, unchanged settings, backup dry
  run and paired Matter passed. Live network loss and setup mode remain
  untested on this build. See docs/VALIDATION.md.
  In native 0.1.126 Rust owns station request and result transitions,
  group scheduling, Matter command dispatch, reachability, endpoint
  allocation and JSON parsing and serialization. Keep the 52-byte
  StationState ABI, the fixed document pools and mutable input lifetime.
  Hardware, locks and storage commits remain in the ESP-IDF adapters.
  Keep ArduinoJson 6.21.5 only for the Arduino build and reference tests.
  Run bash test/check_rs_config.sh for both paths. The native package
  checks require the Rust symbols and reject ArduinoJson. All 14
  packages passed local verification. Approved C3 SuperMini WLAN OTA
  retained 0.1.125. Login, dashboard, unchanged settings, backup dry
  run, four reachable stations and paired Matter passed. Physical
  switching and forced rollback remain untested on this build.
  See docs/VALIDATION.md for build and hardware status.
  Local native 0.1.125 moves backup label validation and MAC/BSID
  resolution for local station IDs to Rust. Preserve JSON type checks,
  ignore imported IDs and keep the dry run free of NVS writes. Approved
  C3 SuperMini WLAN OTA from 0.1.124 passed login, dashboard, backup
  dry run, unchanged export and paired Matter. C6 checks remain local.
  Local native 0.1.124 uses Rust for four-slot session replacement,
  freshness selection and username/remember preference validation.
  Keep secret comparisons, password hashes, cookies and storage in the
  adapter. Both SuperMini packages passed local checks. Approved C3
  WLAN OTA retained 0.1.121. Login, two-session logout isolation,
  dashboard, configuration and paired Matter passed. The new receiver
  accepted 0.1.125 on the C3. C6 hardware checks remain open.
  Local native 0.1.123 moves OTA readiness, cancellation, reservation
  expiry and slot switch eligibility to Rust. Preserve owner checks in
  the HTTP adapter. Both SuperMini builds and 2,048 state combinations
  passed locally. C3 stays on 0.1.121. Defer forced rollback testing.
  Native trial 0.1.122 checks OTA chunk bounds and streaming product
  matches in Rust. Keep SHA-256, writes and commit in the adapter.
  C3 and C6 SuperMini packages passed local replay. No device change.
  Native trial 0.1.121 scans slot chunks in Rust. Keep ESP-IDF verification,
  bounded reads and slot switching in the adapter. Run both readers in
  test/check_rs_config.sh. C3 and C6 SuperMini local packages passed.
  Approved C3 OTA and manual switch to 0.1.120 and back to 0.1.121
  passed login, configuration, dashboard and paired Matter checks.
  C6 hardware validation remains open.
  In isolated trial 0.1.115 Rust validates bundled labels and auth
  record lengths, derives default device names, interprets maintenance
  actions and sequences boot reset operations. Keep the durable reset
  request and NVS access in the adapter. Test erasure with fake storage.
  Rust handles USB line framing and all three JSON responses. Copy a
  bounded station snapshot under the lock and release it before serial
  output. Never expose a code on an already paired USB response. Keep
  HTTP Origin and OTA Origin checks aligned. Run bash test/check_rs_config.sh.
  Approved C3 SuperMini OTA retained 0.1.114. Login, dashboard, 16
  assignments, four reachable stations and paired Matter passed. USB
  returned valid device, Wi-Fi and Matter responses. See docs/VALIDATION.md.
  In isolated trial 0.1.114 Rust builds wildcard setup DNS replies,
  sequences Wi-Fi operations, validates the portal Origin and selects
  exact HTTP method/path matches. Keep AsyncUDP on setup port 53 only,
  separate from Matter mDNS. The adapter owns radio calls and dispatches
  handlers after Rust returns. The ELF check rejects legacy DNSServer.
  Run bash test/check_rs_config.sh for DNS, radio, HTTP and portal checks.
  Approved C3 SuperMini home WLAN OTA retained 0.1.113. Login,
  dashboard, all assignments, four reachable stations and paired Matter
  passed. The new setup DNS still needs physical portal verification.
  In isolated trial 0.1.113 Rust renders setup HTML and decides whether
  the root request needs a redirect. Keep static templates and HTTP
  delivery in the adapter. Measure the manual page before reading scan
  results. Never repeat the scan on fallback. Run bash test/check_rs_config.sh
  for template, redirect and bounded output comparisons.
  Approved C3 SuperMini WLAN OTA retained 0.1.111. Login, dashboard,
  16 assignments, four reachable stations and paired Matter passed.
  Home mode stayed active. Physical setup portal checks remain open.
  In local trial 0.1.112 Rust selects Wi-Fi scan actions and escapes
  up to 24 SSIDs directly into the setup form. Keep radio calls in C++,
  avoid duplicate scans while running and retain manual entry when the
  option list crowds out the form. See docs/VALIDATION.md. The owner
  requested local checks only for 0.1.112. It was never installed.
  In isolated trial 0.1.111 Rust owns Wi-Fi boot and portal phases,
  join deadlines, fallback to setup and the order of credential and
  mode persistence. Keep HTTP dispatch outside the Rust state borrow.
  The C++ adapter operates the radio, DNS, NVS and service startup.
  Keep initial setup indefinite and manual setup limited to 180 seconds,
  allowing a running join to finish first. Approved C3 SuperMini WLAN
  OTA retained 0.1.110. Home reconnection, dashboard, login, station
  assignments and paired Matter passed. See docs/VALIDATION.md.
  EN/DE setup and Local Mode browser and native HTTP, station config,
  GPIO preferences, endpoint registry and status tests passed.
  All eight Rust release tests passed with the compact flags. The
  stock-SDK C3 SuperMini regression build and package checks passed at
  1,949,696 bytes with its existing Rust backends and partition layout.
  The owner-authorized same-version 0.1.64 C3 WLAN OTA installed this
  setup portal and JSON update on the first upload. The reboot was
  verified by uptime. The dashboard and compact status answered, all
  16 assignments and the Alexa Matter pairing persisted, and all four
  real stations were reachable in the 14-second uptime sample.
  The owner-authorized first C6 USB flash confirmed an ESP32-C6FH4
  revision v0.2 with 4 MiB flash after the board was reattached in
  download mode. The former partition table area was blank. esptool
  wrote and verified all four parts with sector erases limited to those
  parts. After a manual RESET, USB confirmed LH-Bridge 0.1.64 and
  setup AP mode with a matching configured SSID/key and no AP
  configuration error. After owner Wi-Fi setup, USB confirmed home
  mode and a LAN address. The unauthenticated login capability and the
  dashboard GET both passed, with the C6 SuperMini board label visible.
  BLE, Matter and OTA remain pending on C6 hardware.
  Keep the exact hardware-tested USB and OTA images with SHA256SUMS in
  `.tools/c6-sdk-trial/hardware-tested-baseline/`. Its app SHA-256 is
  `09aa1e081709bab6b189b70e7fdb79d7d6ff76cdd60cb6c7e5fa6fdcbaadcdef`.
  The release recipe built all five C6 profiles locally. Their app images
  use 1,949,296 bytes on XIAO, 1,958,912 on Waveshare C6-DEV-KIT, and
  1,958,896 on the other three. All five use DIO at 40 MHz and fit the
  existing 1,966,080-byte slots. For the other four C6 boards, local build,
  package and WebFlasher checks meet the owner's release requirements.
  All 14 LH-Bridge 0.1.64 profiles passed local packaging and Pages
  assembly with identical partition tables, matching USB and OTA app
  payloads, and verified checksums and source ZIPs. All 28 Python tests,
  the native C++ workflow checks, eight Rust release tests and the full
  local browser suite passed.
  Chromium verified all 14 selections and consent gates in EN/DE and
  rejected wrong offsets, chip families and a different C6 board's
  manifest. Actions run 48729026885 published 0.1.64 from afe6b37.
  All 14 live manifests, chip headers, USB segments, partition tables,
  OTA payloads, checksums and source ZIPs passed. Live Chromium verified
  all 14 board selections and consent gates in EN/DE at 390 px, with
  layout checks at 320, 390 and 1040 px. The published DevKitC-1 and
  Waveshare DEV-KIT apps use 1,958,912 bytes. The XIAO uses 1,949,296
  bytes, and the Zero and SuperMini each use 1,958,896 bytes.
- The owner’s classic ESP32 runs 0.1.29 with four reachable stations and
  persistent Alexa Matter pairing. Owner-approved OTA from the observed
  0.1.28-rs-matter baseline succeeded with one upload. A live browser check
  verified the new label. The device returned four serials as text in 0.1.26.
  One 0.1.27 Dangerzone restart was confirmed by uptime. The served dashboard
  reloaded after a simulated reconnect. No physical reset, GPIO wake or
  Identify LED behavior is verified. Other Matter platforms are listed as
  compatible-controller options, with Alexa the one tested.
- The bridge supports up to 16 stations. No additional phone app or
  smartwatch-specific workflows. No Improv Serial.

## Build and release

- 0.1.85 integrates the C3 polling, upload and status changes, shared
  discovery cache, smaller multipart buffers and ESP32/S3 Rust recovery.
  Keep the 0.1.80–0.1.82 probes and 0.1.84 C3 recovery trial out of this
  release. Local native OTA receiver, HTTP memory and status tests passed.
  The classic ESP32 0.1.85 package, single-profile Pages assembly, OTA
  replay, USB protocol, 29 Python tests and eight dashboard browser scripts
  passed locally. No 0.1.85 hardware update was performed.
  Leave GitHub Actions monitoring and publication verification to the owner
  for this release.

- `firmware/` contains the Arduino entry point and no_std Rust library.
  `src/main.cpp` owns the worker and HTTP workflow. `src/dashboard.html` is the
  dashboard source, with its firmware version substituted at build time and
  embedded as gzip. Embed the selected board profile's label in the
  sign-in footer, including after logout. Once signed in, keep showing the
  network address in the footer. `include/` contains shared firmware headers.
  Use the owner's logo in `site/lhb-logo.svg` for WebFlasher branding.
  Generate the shared WebFlasher and demo favicon from this SVG with the
  same lime background as the header mark.
  Actions run 47955062411 published the favicon from 09f982e. Chromium
  loaded it on both live pages. All nine live 0.1.55 packages passed checks.
  Embed the same SVG in the demo, device dashboard and custom Wi-Fi pages.
  Include it in firmware source packages and the source fingerprint.
  Serve the setup portal's shared CSS and language script as same-origin
  gzip assets from the setup AP; include both source assets in packages
  and the source fingerprint. Keep dynamic SSID and local-mode confirmation
  tokens in the HTML generated on the device.
  The local portal asset trial saved 2,576 bytes on ESP32, 2,512 on C3
  SuperMini, 2,560 on S3 SuperMini, and 2,512 on C6 SuperMini compared
  with the preceding QR-free builds. The C6 image leaves 55,888 bytes
  per OTA slot. All four package checks and the Python suite passed.
  Chromium loaded the generated gzip assets over HTTP and passed EN/DE
  portal layout and language continuity, Local Mode, and dashboard
  regressions. The owner confirmed the setup portal works over the
  physical C6 SuperMini setup AP with the compressed assets.
  The owner-authorized C6 SuperMini USB update backed up and verified
  the preceding app, then wrote and verified the active app0 image.
  After boot, all four saved stations were reachable and the existing
  Matter fabric remained ready. Home Wi-Fi HTTP, the .local address,
  and operational Matter DNS-SD answered.
  Actions run 47856474655 published 0.1.55 from 18e330d. The logo rendered
  on the live WebFlasher and demo, and in local dashboard and Wi-Fi setup
  checks. All nine local and live packages passed artifact verification.
  The published classic ESP32 app uses 1,965,360 of 1,966,080 slot bytes.
  Physical firmware installation was not tested.
- Use the shared settings action row for buttons in dashboard settings.
  Align it with the panel content, keep a 48 px minimum button height,
  and stack grouped actions on screens up to 360 px wide. Keep the
  pairing-code and key copy controls styled as inline text. Local EN/DE
  checks cover 1280, 390 and 320 px.
  Keep the dashboard sign-out symbol ⎆ (U+2386) in a circular button
  directly right of the network status. Match the status badge height and
  keep the translated accessible name. Show the badge-styled language
  picker only on sign-in, directly right of the status and without an
  arrow. Align both header controls to the right on sign-in and in the
  dashboard.
  In Password and Username, offer explicit opt-in to a remembered browser
  before the username checkbox. Keep one remembered personal session with
  a 30-day browser cookie and persist only its token digest in the web-auth
  record. Revoke the old token on sign-out or credential changes. Detect
  reconnection using the new boot ID even when the session remains valid.
  The local browser suite verified remembered sign-in across a simulated
  restart. C3 and C6 SuperMini packages fit the existing OTA slots.
  Actions run 49236269205 published 0.1.68 from 022f2e2. All 14 local
  and live manifests, chip headers, USB segments, partitions, OTA
  payloads, checksums and source ZIPs passed. Published slot headroom
  is 20,048–111,136 bytes. Live EN/DE Chromium verified all board
  selections, consent, simulated USB chip detection and popup colors.
  Keep the sign-in submit button beside the password input at desktop and
  mobile widths, with the ➜ (U+279C) glyph and a translated accessible name.
  The OTA picker styles the native file input with translated empty-state
  text and shows the selected filename. Keep native keyboard access, the
  required `.lhota` input and the separate Install update action.
  From 0.1.69 check the inactive app on panel open and again before
  switching. Require a personal session, same-origin JSON, the prepared
  OTA owner token, idle BLE, matching version, valid ESP image and hash,
  product, chip, flash size and board identity. Only change the boot
  selection after confirmation. Never write either app or NVS on switch.
  Use the LH-SLOT board/version marker for new builds and the legacy
  dashboard ETag table for 0.1.64, 0.1.65, 0.1.67 and 0.1.68. Keep
  unrecognized, invalid or same-version slots hidden. The older dashboard
  may require a normal Wi-Fi update to return to the new firmware.
  Add site/releases/<version>.json for every release with English and
  German entries tagged new, change, fix or remove. Validate it in Pages
  assembly. Load it in the confirmation dialog only on user request,
  before fetching a package. Center both mobile WebFlasher actions.
  Local 0.1.69 builds, package and Pages checks passed on 14 profiles,
  with 29,088–119,408 bytes free per app slot. The native slot reader
  identified 56 legacy and 14 new images and rejected mismatched profiles.
  The legacy identifiers matched all 14 published 0.1.68 packages.
  All 28 Python tests and browser scenarios passed, including simulated
  successful, refused and cancelled switches, bilingual release notes
  and mobile button text centering. The owner confirmed a successful
  physical slot switch. The board and version pair were not specified.
  Separately, the C3-Zero served the exact 0.1.68 dashboard and reported
  home Wi-Fi, Matter ready and paired, and four reachable stations out
  of 16 entries. Its uptime did not indicate a recent restart.
  Actions run 49313504677 published 0.1.69 from 55958f7. All 14
  live manifests, chip headers, USB segments, partitions, OTA payloads,
  checksums, slot markers and source ZIPs passed. Published slot headroom
  is 29,152–119,472 bytes. The release notes matched the bilingual source.
  Live Chromium verified all board choices, USB detection with simulated
  serial, consent and mobile button text centering in English and German.
  The signed-in Wi-Fi update panel fetches the public manifest for
  the firmware's specific board when opened. Compare numeric versions,
  omit credentials and referrers, and cancel a check on close or sign-out.
  For a newer release, offer an explicit download-and-install action with
  restart confirmation. Fetch the official board-specific HTTPS package
  into the browser with a size limit before preparing the existing OTA
  upload. Keep the manual package picker. The dashboard demo does not
  perform manifest or package requests.
  The owner-authorized WLAN OTA installed the local 0.1.66 C6 SuperMini
  build on the first upload. The app uses 1,911,728 bytes with 54,352
  bytes free per slot. After restart all four stations were reachable
  and the Matter fabric remained paired. Live Chromium read the
  compressed public OTA package and, with a simulated newer manifest,
  verified one download and an intercepted OTA prepare request. The
  public WebFlasher still served 0.1.65 during the trial.
  The 0.1.67 WebFlasher hero lists all four chip families, including C6,
  in EN/DE. Keep its update instructions in sync with dashboard downloads.
  All 14 local 0.1.67 images fit the existing OTA slots. Local free
  app-slot space ranges from 21,504 bytes on three C3 profiles to
  112,224 bytes on XIAO ESP32-S3. Compiler-reported static RAM ranges
  from 53,496 to 66,748 bytes.
  Actions run 48843350108 published 0.1.67 from 12a0a4f. All 14
  live manifests, chip headers, USB segments, partitions, OTA payloads,
  checksums and source ZIPs passed. Live Chromium verified the C6
  hero label, board selection and consent in EN/DE at 320, 390 and
  1040 px. The published packages leave 21,568–112,272 bytes per slot.
  The published C6 SuperMini app uses 1,919,488 bytes and was rebuilt
  in CI. The earlier local app was the image installed on hardware.
  The local browser checks covered a newer release, an equal and older
  release, invalid data, an unavailable network, and no request while
  collapsed. Manifest rendering was checked for all 14 profiles.
  The owner-authorized C6 SuperMini OTA installed the V1 Matter and
  version-check trial on the first paced WLAN upload. The bridge
  confirmed installation, rebooted, and served the exact new dashboard
  payload. All four saved stations were reachable and the existing
  Matter fabric persisted. Live Chromium observed zero public manifest
  requests before opening the panel and one board-specific request
  on open. The installed and published versions both displayed 0.1.64.
  Actions run 48806807035 published 0.1.65 from 79d47cd so the version
  checker distinguishes the new WebFlasher packages from 0.1.64.
  All 14 local builds, Pages assembly, the Python and Rust tests and
  the browser suite passed. All live manifests, chip headers, USB
  segments, partitions, OTA payloads, checksums and source ZIPs passed.
  Live Chromium verified all board selections and consent in EN/DE,
  with responsive checks at 320, 390 and 1040 px. The published C6
  SuperMini app uses 1,911,152 bytes with 54,928 bytes free per slot.
  Keep Identify and Remove side by side in each station header. If the
  title and actions need more space, wrap the action pair together.
  Dangerzone configuration backups require a personal session. Include
  station assignments, room label, custom hostname and GPIO bindings.
  Exclude credentials, Matter fabric data and Matter endpoint identities.
  Validate the file before confirmation and allow keeping the target
  GPIO bindings. Keep local IDs and Matter bindings for matching stations.
  Store a confirmed import's settings together in the station NVS record,
  reusing the existing endpoint checkpoint order and restart workflow.
  The owner-authorized C6 SuperMini OTA to the local 0.1.67 build
  succeeded on its first upload. The app uses 1,919,488 bytes with
  46,592 bytes free per slot. The four saved stations were reachable
  after reboot and Matter remained paired. Live Chromium verified
  authenticated export, preview validation with 4 and 16 stations,
  rejection of an unsupported GPIO, and cancellation. The final
  import request was intercepted to preserve the device configuration.
  The owner-approved WLAN OTA installed a local 0.1.47 layout test build
  on the C3 SuperMini in one upload. All 16 assignments and Matter pairing
  persisted, and all four real stations were reachable. A live 390 px
  browser check verified the station header and all five settings actions.
  The public WebFlasher was on 0.1.46 at the time of this trial.
  The owner-approved 0.1.48 C3 SuperMini layout trial includes the shared
  action rows and the new native OTA file-picker styling with the original
  lime accent. The first WLAN upload disconnected and left 0.1.47 booted.
  A retry in 256-byte blocks completed the OTA. All 16 assignments and
  Matter pairing persisted, and the four real stations were reachable.
  A live 390 px browser check opened the firmware picker and verified the
  displayed filename without submitting another update.
  The owner-authorized WLAN OTA installed the local 0.1.51 dashboard trial
  on the C3 SuperMini in one upload. All 16 assignments and the Matter
  fabric persisted, and the four real stations became reachable after
  startup. Live Chromium at 390 px verified the board label, version
  separator and arrowless language picker next to the sign-in status.
  The owner-authorized C3 SuperMini WLAN OTA from 0.1.51 to 0.1.52
  succeeded in one upload. All 16 assignments and the Matter fabric
  persisted. All four real stations reported reachable after startup.
  Live Chromium at 390 px verified the sign-in arrow, language hover,
  board label and version separator. C3 and classic ESP32 local builds
  fit the existing app slots.
- Starting with 0.1.29, the WebFlasher, dashboard, boot banner and Matter
  software version string show `LH-Bridge <version>`. Manifest, API and USB
  protocol version fields use the numeric version without a product suffix.
  The USB reader also accepts the previous suffixed Matter versions.
  Actions run 45140983557 published 0.1.29. All four live artifact checks
  and EN/DE WebFlasher checks at 1040, 390 and 320 px passed.
- Pin Arduino ESP32 3.3.12, NimBLE-Arduino 2.5.2,
  ArduinoJson 6.21.5, Espressif Rust 1.97.0.0, espup 0.19.0 and rs-matter rev
  `43f61585a439f1a1e90924b696a6280850ef0145`. Keep Cargo resolution locked.
- From 0.1.45 through trial 0.1.101 the builder staged WiFiManager and omitted
  registration of its two firmware upload routes, which the bridge already
  blocks. Verify in the final ELF that the setup handlers and the chip's
  normal OTA writer are present and the WiFiManager upload handlers are
  absent. Keep the protected Wi-Fi setup and dashboard OTA paths. All six
  local packages passed layout, slot capacity, checksum and OTA checks.
  Against 0.1.44, the app is 5,520 bytes smaller on all C3 profiles,
  2,832 bytes smaller on classic ESP32 and 2,608–2,704 bytes smaller
  on S3. Bootloader, partition table and boot-app0 match 0.1.44 on all
  six local boards. Actions run 46150204353 published 0.1.45. All six
  live manifests, chip and USB layouts, partition tables, OTA payloads,
  checksums and source ZIPs passed. The live EN/DE board selection and
  consent checks passed at 1040, 390 and 320 px. On 0.1.45, the owner's
  C3 SuperMini retained its four real stations and Matter pairing in
  the November 29 configuration test. Physical setup and installation
  via OTA to 0.1.45 were unverified.
- Preserve the complete partition table including both 1.875 MiB app slots,
  NVS and OTA addresses. USB flash parts are bootloader at 0x1000 on classic or
  0x0 on C3/S3/C6, partition table at 0x8000, boot-app0 at 0xe000 and app at
  0x10000. Match Rust targets, board chip IDs, offsets, USB and OTA manifests.
  Require checksum, app marker, correct chip and capacity. Never erase standard
  NVS except after an explicitly confirmed factory reset.
- `tools/build_rs_matter.py` emits per-board USB segments, verified app-only
  OTA, checksums, and source ZIP with license notices. Keep stale fingerprints,
  unsafe chip/offsets and invalid OTA payloads out. Never package credentials,
  raw private diagnostics, attachments or Rust target directories.
- Resolve cache-safe ESP-IDF libc before Rust and keep the Rust static library
  inside the rescan group. Preserve ROM/IRAM guards for memcpy, memmove,
  memset, memcmp and strlen, diagnostic symbol guards, Wi-Fi init wrapper,
  pinned stack and arena sizes, host-only NimBLE configuration, and C3
  critical-section portable atomics. Fast paths must fit both OTA slots.
- The C3 Rust release build disables the LLVM machine outliner. Reject
  linked C3 images containing machine-outlined functions. Keep the C3
  SDK log level at errors for slot capacity, with typed
  state, endpoint, network and heap traces preserved.
  Actions run 45281600753 published 0.1.36. All six live packages passed;
  all three C3 release ELFs are free of machine-outlined functions.
  The Alexa commissioning result on C3 still needs a hardware check.
  The owner reported the temporary return to 0.1.29 did not help and
  requested 0.1.36 as the active source and WebFlasher baseline again.
  Actions run 45290565133 republished the original 0.1.36 Pages artifact.
- The 0.1.56 V1 trial limits classic ESP32 rs-matter release logs to warnings
  and errors to fit both protocol paths in the existing slots. Preserve typed
  Matter state, endpoint, transport and heap diagnostics.
  All nine local builds passed USB and OTA packaging. Their bootloaders,
  partition tables and boot-app0 match public 0.1.55. The classic build
  uses 1,950,736 of 1,966,080 app-slot bytes. The local mixed V1/V2 browser
  test and native protocol, migration, status and Matter checks passed.
  The owner-authorized C3 SuperMini WLAN OTA from 0.1.52 succeeded on
  the second upload, paced at 256 bytes. All 16 assignments and the
  Matter fabric persisted, the four real stations reported reachable,
  and the served dashboard includes the V1 BSID field. Physical switching
  of a V1 station remains unverified.
  Actions run 47972193116 published 0.1.56 from da0334d. All nine live
  manifests, USB segments, OTA payloads, checksums and source ZIPs passed.
  The published classic ESP32 app uses 1,950,528 of 1,966,080 slot bytes.
  Live EN/DE browser checks passed for all board selections and consent
  at 320, 390 and 1040 px. The demo exposes V1 selection and BSID
  validation in EN/DE, with network isolation verified.
- The 0.1.57 trial stores station errors as typed one-byte codes. Preserve
  their serialized strings, numeric BLE errors, retry and reachability
  semantics. On C3, log free internal heap and the largest internal and
  DMA blocks when the existing BLE memory guard rejects a job. Keep
  the guard thresholds and retry scheduling unchanged. Compact status
  snapshots omit detailed fields and still own a coherent copy through
  both serialization passes. Preserve the full API and unlocked writes.
  The C3 layout reduces the 16 station states from 2,304 to 832 bytes.
  Compact station snapshots use 88 bytes each, down from at least 121
  bytes including the previous trailing error string. Full snapshots
  use 120 bytes each, including the error code.
  All nine local 0.1.57 packages fit the existing slots. Bootloaders,
  partition tables and boot-app0 match public 0.1.56. The owner-authorized
  0.1.57 OTA succeeded on the C3 SuperMini on its first paced upload.
  All 16 assignments and the Matter fabric persisted, and all four real
  stations stayed reachable in 32 post-update status samples. One
  sampled status showed BLE_NO_MEMORY before USB monitoring began.
  The following passive 120-second USB sample captured 15 successful
  reads of real stations and no new memory-guard rejection.
- The 0.1.58 trial omits embedded Rust panic source locations with the
  pinned toolchain's `-Zlocation-detail=none` target flag. The panic
  handler reports the fault through the existing FFI. Preserve typed
  diagnostics, separate debug ELFs, and the C3 no-outliner flag.
  The local C3 SuperMini app uses 1,947,280 bytes, saving 3,072 bytes
  from the local 0.1.57 build. The classic ESP32 app uses 1,942,528
  bytes, saving 6,992 bytes. Both retain the existing slot layout.
  Before the update, nine minutes of passive serial on 0.1.57 captured
  73 successful reads from real stations and no BLE memory-guard
  rejection or reboot. All four real stations stayed reachable in 126
  compact and full status requests. The allocator hook logged 52
  failed 2,312-byte internal/default requests and one 446-byte DMA
  request. Periodic largest DMA blocks ranged from 5,364 to 11,764
  bytes. These samples do not locate the earlier BLE_NO_MEMORY event.
  The owner-authorized C3 SuperMini WLAN OTA succeeded on the first
  paced upload. All 16 assignments and the Matter fabric persisted.
  All four real stations stayed reachable in 96 post-update status
  requests. The 225-second USB follow-up captured 32 successful real
  station reads, no memory-guard rejection and no reboot. The allocator
  hook still reported failures under dashboard polling.
  All nine local packages and Pages assembly passed. The app savings
  range from 3,072 to 8,944 bytes across profiles. Bootloaders, partition
  tables and boot-app0 match public 0.1.56. Rust release tests with the
  target flag and local dashboard and package tests passed.
- The 0.1.59 dashboard schedules status requests after the previous
  response. Use 5 s while idle and 2.5 s during a scan, pending/busy
  station, observed startup, or the 30 s following a dashboard power
  command. Suspend automatic status reads while the tab is hidden and
  refresh on return. Keep commissioning quiet time, one in-flight
  status request and restart/OTA suspension.
  All nine local packages, Pages assembly, Python and browser tests
  passed. The owner-authorized C3 SuperMini WLAN OTA succeeded on the
  first paced upload and retained all 16 assignments and the Matter
  fabric. Live status reported the four real stations reachable.
  Two matched dashboard runs per version produced 30 visible status
  replies in 75 s and eight in 20 s of simulated tab hiding on 0.1.58,
  versus 13 and zero on 0.1.59. Both 0.1.59 runs refreshed within 51 ms
  of the simulated return. Throttled allocator log lines fell from
  12 and 12 to five and seven. One other browser navigation timed out;
  a separate dashboard download and the retried browser run completed.
  The second completed 0.1.59 run captured one BLE_NO_MEMORY guard
  sample on station 2: 3,824 bytes free internal versus 4,096 required,
  largest internal 2,548 versus 212 required, and largest DMA 564 bytes.
  The guard fired on total free internal heap. All four real stations
  stayed reachable in both completed 0.1.59 runs.
- The 0.1.60 C3 trial defers an ordinary background BLE read once per
  read cycle for 750 ms when the existing memory guard blocks it before
  client creation. Preserve worker attempt counting, generation checks,
  measured freshness, manual refreshes, writes and verification reads.
  Record the before, lowest sampled, and after DMA block sizes of each
  C3 dashboard, compact status and full status transfer. Retain the
  current pacing, minimum DMA threshold and socket deadlines.
  The owner-authorized C3 SuperMini OTA to 0.1.60 succeeded. All 24
  requests in the live comparison completed. Full status reached a
  308-byte DMA block and sampled a 996-byte median minimum. The
  dashboard and compact status sampled minima of 4,084 and 1,972 bytes.
  Two memory-guard refusals during a full response deferred background
  reads. The four real stations stayed reachable in the status replies.
- The 0.1.61 C3 trial deferred new routine reads for up to one second
  during a full status transfer. It still sampled a 260-byte DMA block.
  The 0.1.62 trial removes that pause and uses 512-byte serialization
  blocks for full C3 status only. Keep the transport pacing, DMA guard,
  response deadline, compact status and dashboard behavior.
  All nine 0.1.62 builds, local packaging, Python and browser checks
  passed. The parts before the app match public 0.1.56. The owner
  authorized the C3 WLAN trials through 0.1.62. Its 16 assignments
  and existing Matter fabric survived each OTA.
  Two matched 0.1.62 runs completed all 48 HTTP requests. All four real
  stations stayed reachable in the status replies. Median full-status
  latency was 443 and 452 ms, versus 940 and 652 ms on 0.1.60.
  The lowest sampled full-status DMA block was 596 bytes on 0.1.62
  versus 308 on 0.1.60. DMA pressure remains present. The 0.1.62
  USB follow-up observed 42 successful real station reads and no BLE
  memory-guard rejection or reboot. Foreground and BLE stack
  low-water marks were 6,936 and 3,328 bytes in these samples.
- From 0.1.63, keep station settings Save available despite cached
  scan or station command activity. The live configuration handler
  still rejects unsafe saves. Show the translated rejection by the
  Save button and preserve the draft. Keep maintenance, active
  save/OTA, restart and uncertain-save gates.
  The owner-authorized C3 OTA to 0.1.63 succeeded on its first upload;
  all 16 assignments and the Alexa Matter fabric persisted. Live
  Chromium at 390 px reproduced a disabled Save on 0.1.62 by supplying
  a cached pending status and verified an enabled Save on 0.1.63.
  The browser intercepted the save and simulated a BLE_BUSY response.
  The inline error and preserved name draft were verified. No station
  configuration write was sent to the device. All nine local packages
  and the Python and browser suites passed.
- The owner's C3 SuperMini on 0.1.63 rejected a four-name edit with
  `ESP_ERR_NVS_NOT_ENOUGH_SPACE` at `nvs_set_str` for the 1,821-byte
  station record. In 0.1.64 omit `alexa_compat=false` and
  `off_state=sleep` from persisted station JSON. Restore omitted fields
  through the existing defaults. Keep the NVS keys, write order, station
  and Matter identities, and complete API fields.
  The native HTTP/config test changed four names in a mixed 16-station
  record, saved 468 bytes, restored every option and verified the API
  response. The C3 SuperMini package passed checksum and OTA layout checks.
  Its app uses 1,951,472 of 1,966,080 slot bytes. The owner-authorized
  WLAN OTA succeeded on the first upload. All 16 assignments and the
  Alexa Matter fabric persisted, and the four real stations reported
  reachable after startup. The owner then saved all four new names in
  one request. USB confirmed a complete successful reply, and the
  authenticated status after reboot confirmed the four changes. All
  16 assignments and the Matter fabric remained present. The four
  real stations were reachable again within the 25-second uptime sample.
- `tools/build_pages.py` assembles a clean site with the supported boards and the
  vendored ESP Web Tools bundle. The project root is the main WebFlasher.
  WebFlasher chip detection uses the existing ESP Web Tools serial loader.
  Theme the ESP Web Tools popups with the WebFlasher palette through
  their dialog host's Material color variables.
  Expose its detector in the assembled site after verifying the vendored
  source. Automatically select the detected chip family and filter the
  board picker to that family. Select a unique profile or retain a matching
  explicit choice. Require the exact model when multiple profiles remain.
  Report unsupported chips and keep installation disabled. Keep the consent
  gate. Detection reads the chip identity without a stub or firmware write
  and releases the USB port.
  Local Chromium tests cover C6 detection from simulated ROM replies,
  refusal of the wrong chip family, consent and translated layout.
  Retire the old installer URLs. The default classic manifest is
  `manifest.json`; board-specific manifests keep their separate names.
  The main-branch workflow builds, checks and deploys Pages. Verify live
  manifests, chip headers, partitions, OTA comparisons and hashes after deploy.
  Keep English/German, safe consent gating, board selection and USB single ownership.
  Label WebFlasher choices with the board model and flash size, plus PSRAM
  size and type where applicable. List compatible Zero-M variants.
  Link to the public dashboard demo from the WebFlasher hero. Assemble it
  from the firmware dashboard at Pages build time. Keep demo state in
  browser memory and block network requests from the demo document.
  Show the station settings, GPIO, network, update, account and maintenance
  panels in the demo. Treat update inputs and restart actions as simulations.
  Actions run 47776459588 published the demo from c8de188. Live EN/DE
  checks covered 1040, 390 and 320 px, group and individual power, scan,
  debug details, sample Matter code, and blocked network requests.
  All nine live 0.1.54 firmware packages passed artifact verification.
  Actions run 47784830762 published the full demo settings from e8fd431.
  Live EN/DE checks exercised station settings, GPIO, OTA simulation,
  maintenance preview, sign-out and sign-in, and verified network isolation
  at 1040, 390 and 320 px. Local checks also exercised restart and reset.
  Show the selected board's verified manifest version at the top right of
  the installation panel. Keep the localized Valve trademark notice in
  the WebFlasher footer and the English notice in the GitHub README.
  Actions run 46620704949 published 0.1.52 from f9f57af. The six live
  manifests, chip headers, partition tables, USB and OTA images, checksums
  and source ZIPs passed. Live EN/DE checks at 1040, 390 and 320 px verified
  the version badge, C3 downloads, consent and trademark notice.
  Actions run 47560874767 published 0.1.53 from 320c7a8. All seven live
  manifests, chip headers, partition tables, USB and OTA images, checksums
  and source ZIPs passed. Live EN/DE checks at 1040, 390 and 320 px verified
  ESP32-KEY selection, downloads and consent. The published ESP32-KEY app
  uses 1,951,744 bytes. Physical ESP32-KEY installation remains unverified.
  Actions run 47697427416 published 0.1.54 from 849d936. All nine local
  and live manifests, chip headers, partition tables, USB and OTA images,
  checksums and source ZIPs passed. Live EN/DE checks at 1040, 390 and
  320 px verified both Waveshare Zero selections, downloads and consent.
  The published C3-Zero and S3-Zero apps use 1,947,312 and 1,889,712 bytes
  of their 1,966,080-byte slots. Physical installation remains unverified.
  Actions run 47748490367 published the board-label update from 9331975.
  Live EN/DE checks at 320, 390 and 1040 px passed for all nine profiles.
  All live 0.1.54 packages passed artifact verification after the rebuild.
- Release 0.1.30 adds the two XIAO profiles and is published from commit
  663a438 (Actions run 45163198385). All six live manifest, chip, flash,
  partition, OTA, checksum and ZIP checks passed. Live EN/DE board selection
  and consent passed at 1040, 390 and 320 px. XIAO hardware remains untested.
- The owner confirmed that 0.1.30 works after disabling the VPN and chose it
  as the active development baseline. Restore the source and six WebFlasher
  profiles from 663a438. The temporary test page from Actions run 45254080953
  is superseded by the root WebFlasher. Actions run 45255471898 redeployed
  the exact original 0.1.30 artifact. Live verification matched all six
  manifests, USB segment hashes, OTA packages and ZIPs to the original.
- 0.1.28-rs-matter is published from commit 3c6c098 (Actions run 45124743206).
  All four live manifests, chip/offset checks, partition tables, OTA payloads,
  hashes and source ZIPs passed. Live EN desktop and DE mobile checks passed
  for selection, downloads and consent.
- Actions run 45127780654 published removal of the old rs-matter installer
  URL. The old page and redirect script return HTTP 404. The root installer
  and all four manifests remain available.
- The WebFlasher groups board installation and downloads separately from USB
  setup in a responsive layout. The repository README links to the main
  WebFlasher and shows a dashboard screenshot with example data. Local EN/DE layout
  checks at 1040, 390 and 320 px and browser board-selection/USB checks pass.
  Actions run 45133612733 published the layout. The live site passed EN/DE
  checks at the same three widths, including board selection and consent.

## BLE and station data

- The single worker scans, connects, reads, writes and disconnects
  sequentially. HTTP stays responsive. Never send automatic power commands
  on boot or reconnect. Startup/periodic reads are intentional.
- Lighthouse V2 uses control service `00001523-1212-efde-1523-785feabcd124`
  and power characteristic `00001525-1212-efde-1523-785feabcd124`.
  Use Random (1) addressing. ON is 0x01, OFF defaults to SLEEP 0x00 and
  may be configured per station as STANDBY 0x02. Validate unique MACs/names.
- The V1 trial uses the same worker for discovery and power, with an
  optional validated eight-digit BSID and saved V1 address type. Missing
  BSID fields in stored configurations identify V2. V1 supports On and
  Sleep. Publish assigned V1 stations as Matter endpoints using the last
  recognized Bluetooth On/Off echo. Mark an unknown or stale echo
  unavailable for Matter and keep V2 measured states and identities.
  A successful Wi-Fi-mode V1 write with an opposite echo can use the
  existing three-attempt budget. A read failure alone does not resend a
  successful write. Preserve Remote Mode and generation checks. Physical
  V1 controller verification is pending.
  Local migration and command tests passed with mixed V1 and V2 entries.
  All four representative chip-family packages fit the existing slots.
- Use fixed local IDs 1–16 and allocate the lowest free one. Reserve retained
  IDs first, sort by ID and never renumber survivors. Keep persisted
  `hue_id` and `next_id` migration fields and their existing identity semantics.
  Preserve separate Matter endpoint IDs and never reuse retired endpoints.
  Generation checks prevent stale BLE results from applying after reassignment.
- A goal is separate from a measurement. Current state always uses observed
  raw values/timestamps and measured reachability. 11 is steady ON, 0 Sleep,
  2 Standby and 1/8/9 Starting. One read failure retains a recent reading and
  retries after 5 s. Two failures, no reading or age >=60 s means unavailable.
  Never grant grace to an unmeasured post-write state. Background reads run
  about every 15 s, faster during startup/verification and slower when unreachable.
- From 0.1.46, eligible command verification reads precede background reads.
  Among due reads, give the oldest previously reachable measurements
  priority from age 30 s. Keep round-robin selection otherwise. Schedule a
  failed read's second attempt as a separate generation-bound BLE job with
  the existing jitter. Preserve the 60 s measured freshness threshold.
  All six local 0.1.46 packages passed layout and checksum verification.
  Native scheduler tests and simulated browser flows passed. An authorized
  WLAN OTA installed 0.1.46 on the owner's C3 SuperMini in one upload,
  retaining all 16 assignments and its Matter fabric. After startup all
  28 status samples reported the four real stations reachable. The first
  successful read gaps were 31.4–32.3 s and the largest observed gap was
  36.3 s, versus 88–90 s on the 0.1.45 trial. All twelve test addresses
  completed both expected timeout attempts, with later retries delayed
  by priority reads. The dashboard GET passed. Actions run 46266687533
  published 0.1.46 from eab399e. All six live manifests, chip headers,
  partition tables, USB parts, OTA packages, checksums and source ZIPs
  passed verification. Live EN/DE board selection and consent passed at
  1040, 390 and 320 px. Long-run validation remains pending.
- A live 0.1.46 dashboard check with 16 configured addresses returned 72
  successful status replies during three minutes without user interaction.
  A separate 75-second Chromium script pause issued no status requests and
  recovered on the first real reply. Forcing one status request to fail in
  the test browser reproduced the warning, which remained after HTTP 200
  restored the online indicator. No spontaneous warning or ESP reset
  occurred during this test.
- For a failed station or Matter registry save, log the NVS operation,
  ESP-IDF error and byte count without logging the stored value. Keep both
  NVS keys, data formats, write sequence and HTTP error contracts.
- Coalesce identical active goals and supersede old jobs with a new target.
  At most three command and two read worker attempts, with one internal
  connect retry per call and a 3 s connect timeout. On HCI 0x3e only, use a
  2 s passive recovery scan matched by saved MAC, using explicit legacy
  connectable report types. Retry the assigned address even when unseen.
  Keep physical BLE-active true through asynchronous cleanup and wait until
  the created-client count is zero before another job or Wi-Fi setup.
  An owner-approved All on test on 0.1.48 with four real and twelve fictitious
  assignments returned HTTP 202 after 85 ms. The command queue processed
  nine fictitious assignments before the real ones. The four real writes
  finished 106–112 s after the click, and all four measured steady ON by
  about 154 s. The remaining three fictitious commands delayed verification
  past the 30 s confirmation window, so the command history remained
  unconfirmed despite fresh ON measurements. No restart occurred.
  In Wi-Fi modes, group commands prioritize stations with a fresh
  measurement. Defer absent or stale group targets while a sent
  group command awaits read-only confirmation. Give due confirmation
  reads priority over fresh group targets from age 15 s. Individual
  commands keep priority. Preserve the 30 s confirmation limit,
  attempt limits and existing Remote Mode scheduling.
  The local 0.1.49 test build passed packaging on classic ESP32, C3
  SuperMini and S3 SuperMini. The authorized C3 WLAN update succeeded
  on the slower second upload and retained all 16 assignments and its
  Matter pairing. In the follow-up with the same four real and twelve
  fictitious assignments, the four real writes finished 5–11 s after
  All on and were confirmed 19–25 s after the click. All twelve
  fictitious commands exhausted their existing retries afterward.
  Background measurements of the four real stations expired during that
  queue tail and recovered after it drained. All four were left on.
  The 0.1.50 trial defers failed Wi-Fi group command attempts with the
  existing backoff and generation checks. Give all first attempts
  priority over deferred retries and service retries by attempt number.
  Before a slow group write, allow due reads of previously reachable
  stations from a measurement age of 30 s. Honor BLE/HTTP pauses and the
  commissioning quiet window. Preserve individual and Remote Mode
  retry behavior, HCI 0x3e recovery and the three-attempt maximum.
  The local 0.1.50 test packages fit the existing slots on classic ESP32,
  C3 SuperMini and S3 SuperMini. The authorized C3 WLAN update passed
  on the first upload, retaining all 16 assignments and the Matter fabric.
  In the browser test with four real and twelve fictitious assignments,
  All on confirmed the four real stations in 20.1–26.5 s. All four stayed
  reachable, with at most 34.6 s between successful measurements after
  confirmation. All twelve fictitious targets exhausted three attempts
  each by 162.5 s. One attempt logged BLE_NO_MEMORY during the test.
  All four real stations were left on.
  A subsequent passive 100-second check on 0.1.52 showed successful reads
  of all four real stations and no new BLE_NO_MEMORY events. The guard
  still lacks measurements at the point of rejection. The captured heap
  samples and follow-up are in the C3 memory list in docs/VALIDATION.md.
- Confirm command delivery with separate read-only checks for at most 30 s
  from last send. Confirm only matching steady ON, Sleep or Standby. Keep
  command history latched independently of later state. Never auto-resend on
  verification failure. Never log credentials or raw private responses.
- Identify is an explicit personal-session V2 action bound to the saved
  station and MAC. Write the Identify characteristic only. The command may
  wake the station. Device information uses the same sequential worker for
  read-only type/name/channel and Bluetooth Device Information Service
  reads. Preserve firmware line breaks, printable serials as text and binary
  numbers as big-endian. Missing attributes are unavailable, and results are
  private/transient.

## Matter, network and privacy

- Keep Rust FFI and poll on the foreground Arduino task. Never poll from BLE,
  interrupts or reentrantly, and hold no state lock during network IO. Rust
  owns mDNS/DNS-SD, fabrics and ACLs in `lhrsmatter` NVS. Preserve the
  `lhmatter/endpoints` registry, aggregator 2 and authorized unbound-endpoint-1
  exception. Keep metadata sorted by actual endpoint ID and retain direct
  and wildcard Descriptor regression coverage. Power commands enqueue physical
  work. Matter OnOff and Reachable report measurements.
- After 0.1.85 all profiles, including C3, reuse rs-matter's DNS response builder for HTTP
  discovery in Local Mode and after a Matter startup or runtime failure.
  Keep the recovery responder on the foreground task and on the active
  Wi-Fi interface. Close Matter sockets before starting it, preserve
  hostname lookups and `_http._tcp` discovery, and never advertise a
  Matter service from recovery. Exclude Espressif mDNS on every profile.
  Keep the C3 Local Mode and forced Matter startup failure hardware tests
  open until both pass. Use the C3 mDNS checklist in docs/VALIDATION.md
  first if a .local regression appears. The owner confirmed
  physical .local access on the C6 SuperMini in Local Mode and with an
  induced Matter startup failure.
  An isolated 0.1.83 SuperMini C3 comparison with the C6 recovery path
  saved 33,104 app bytes and 2,072 static RAM bytes. All eight Rust
  release tests with compact crypto, ELF checks, identical pre-app
  segments, package checksums and OTA replay passed. The recovery task
  requests 3,040 contiguous heap bytes.
  Owner-approved isolated 0.1.84 C3 SuperMini WLAN OTA took 30.5 s
  on the first attempt. The app uses 1,902,080 bytes with 64,000 free.
  Login, dashboard, 16 assignments, four reachable stations, paired
  Matter and previous slot 0.1.83 passed. Home mDNS verified while
  Matter was running. C3 recovery remains untested on hardware.
  The local follow-up using the 0.1.85 version label passed all eight
  Rust host tests, ELF checks, package checksums and OTA receiver replay.
  Free bytes per slot were 63,984 on C3 SuperMini, 82,048 on XIAO C3,
  64,000 on WeAct C3 and 64,016 on C3-Zero. These builds are local only.
  Isolated cross-platform builds compared smaller multipart buffers,
  direct OTA and Rust mDNS recovery. See docs/VALIDATION.md for sizes.
  The ESP32 and S3 Rust recovery builds passed package checks. Eight
  host Rust tests passed with matter-warn-log and c6-mdns-recovery.
  Use 512-byte WebServer multipart buffers for all targets, including
  the WebServer implementation and sketch. Only C3 uses direct raw OTA.
  The local SuperMini image uses 1,925,536 bytes, down 33,360 bytes from
  the published image, and leaves 40,544 bytes in each OTA slot.
  Native Rust tests passed for Matter discovery and simulated hostname
  and HTTP service queries on both the AP and the home Wi-Fi interface.
  All five local C6 packages passed linker, USB layout, OTA payload, ZIP
  and checksum checks. Against 0.1.64 they save 33,360–33,376 app bytes.
  The local C3 SuperMini regression build passed the same package checks
  and still links Espressif mDNS.
  The owner-authorized C6 SuperMini USB update verified the previous app
  against the saved baseline, then wrote and verified only the active
  app0 image. After startup, Wi-Fi and HTTP responded, USB reported four
  saved station assignments and an existing ready Matter fabric, and
  mDNS resolved the dashboard hostname over multicast and direct UDP.
  The operational Matter PTR query also received a reply. This exercise
  covered the regular home-Wi-Fi path.
  In a later read-only sample the C6 was ready with four reachable stations,
  no fabric, and a closed commissioning window. HTTP returned 200, but
  multicast and direct hostname and operational discovery requests had no
  reply. The pinned Matter responder answers queries per advertised service,
  so a healthy runtime with no fabric and no open window also omits its host
  address answer. This state does not activate the startup recovery responder.
- Commission over saved home Wi-Fi and DNS-SD only. No window on startup.
  Restore persisted Matter state directly through `Matter::startup`.
  The firmware linker rejects the unused console QR renderer. Preserve
  the dashboard's explicit commissioning and 11-digit manual code.
  The local QR-free builds saved 13,632 bytes on ESP32, 12,832 on C3
  SuperMini, 15,568 on S3 SuperMini, and 12,832 on C6 SuperMini compared
  with their preceding local builds. The C6 image is 1,912,704 bytes with
  53,376 bytes free per OTA slot. All four builds passed packaging and
  checksum verification. Eight Rust release tests with C6 mDNS recovery
  and 28 Python tests passed.
  The owner-authorized C6 USB trial wrote and verified the active app0
  image. A separate USB UART reset exited download mode. USB reported
  four reachable stations, the existing ready Matter fabric, and a
  closed commissioning window. HTTP, the .local address, and operational
  Matter DNS-SD answered on the home network after boot.
  Explicit personal-session renewal opens a fresh 15-minute Basic window
  after Matter/BLE readiness. Coalesce pending requests, bind the pairing code
  to the active window and clear it on close, failure, logout or restart.
  Opening the panel reads status without opening a window. Alexa is verified.
- On C3, explicit commissioning reserves up to 60 seconds without
  background BLE reads or scans. Finish active BLE work before opening
  when possible, with a six-second bound. Power and command verification
  retain priority, and reads report measured freshness. The dashboard
  skips automatic status polling during this interval. Record redacted
  heap, DMA block, stack and failure samples around this interval.
  Actions run 45292614164 published 0.1.37 and all six live packages passed.
  The owner confirmed Alexa commissioning on a C3 SuperMini with 0.1.37.
  The fabric survived a USB restart, and Matter ON/SLEEP were confirmed by
  readings for all four stations. Heap allocation failures still occurred.
  A subsequent 0.1.37 log kept its Matter fabric but showed two truncated
  full dashboard responses during sustained heap pressure.
  Keep eight subscriptions, two responders and existing stack reservations.
- In 0.1.38 the static dashboard uses a content ETag and revalidates on
  repeat loads. Keep credentials, sessions and API responses out of that
  cache. On C3 full dashboard bodies use paced writes and defer the next
  chunk while the largest internal DMA block is below 2 KiB. Preserve the
  existing bounded socket deadlines. The C3 reload path was verified on
  physical hardware in 0.1.39.
  Actions run 45416552562 published 0.1.38. All six live manifests, chip
  and flash layouts, OTA payloads, checksums and source ZIPs passed.
  Two owner-approved LAN OTA attempts from 0.1.37 lost the HTTP connection.
  The C3 SuperMini still reported 0.1.37, four reachable stations and an
  active Matter pairing afterward. No USB serial device was visible.
- From 0.1.39 the C3 advertises raw OTA with a 768-byte WebServer buffer.
  The isolated 0.1.77 trial sets both C3 WebServer upload buffers to
  512 bytes, saving 256 bytes for raw or 924 bytes for multipart uploads.
  C3 SuperMini uses 1,934,896 app bytes and 54,344 static RAM bytes.
  Package checksums, native receiver and target tests, five Python OTA
  tests, browser OTA regressions and host replay of both 0.1.76 and
  0.1.77 packages with SHA-256 and damaged inputs passed.
  Owner-approved C3 SuperMini WLAN tests installed 0.1.77 and 0.1.78.
  The 0.1.76 receiver disconnected at 5 ms per 256 bytes. At 14 ms
  per 512 bytes it succeeded in 54.1 s. The new 0.1.77 raw receiver
  installed 0.1.78 in one attempt at the same pace in 54.5 s. Both
  boots retained login, 16 assignments, four reachable stations and
  paired Matter. Both dashboards matched and both previous slots were
  recognized. The 0.1.78 app uses 1,934,880 bytes. Multipart on hardware
  and peak DMA usage during installation remain unverified.
  Preserve multipart clients. Both C3 paths use ESP-IDF sequential OTA
  writes to the inactive slot, with boot selection only after verifying the
  package, digest and complete ESP image. Classic ESP32, S3 and C6 use the
  existing multipart and Arduino Update path in that historical build.
  Keep personal-session authorization, upload token and cancellation.
  All six local packages fit the existing slots. The owner-authorized
  C3 SuperMini OTA from 0.1.39 to 0.1.40 verified the raw upload path.
  Actions run 45424333648 published 0.1.39. All six live manifests, USB
  and OTA apps, partition layouts, checksums and source ZIPs passed.
  The owner-approved USB upgrade of the C3 SuperMini from 0.1.38 to 0.1.39
  verified all four flash writes. After a bootloader watchdog reset the
  bridge rejoined Wi-Fi with the same four reachable stations and Matter
  fabric. Five full dashboard reads and 20 conditional GETs passed.
- Starting with 0.1.40 the dashboard calls `/api/status?discovery=0`
  while station setup is closed. Skip discovery snapshot allocations on that
  path and preserve the response shape and scan state. Keep the default full
  status response for existing API callers. In the 0.1.79 dashboard trial
  poll compact discovery metadata even with setup open. Fetch the full
  list once per completed scan timestamp when open, including empty lists.
  Clear the browser cache on logout. Retry a failed list fetch on the next
  poll without dropping the compact status. EN/DE account, polling, V1,
  rename, demo and gzip dashboard browser tests passed.
  The owner-approved C3 SuperMini WLAN update from 0.1.78 to the
  isolated 0.1.79 build succeeded on the first attempt in 54.4 s.
  Login, the dashboard payload, 16 assignments, four reachable stations,
  paired Matter and previous slot 0.1.78 were verified. Live Chromium
  at 390 px observed one full discovery request for four results and
  none during two subsequent polls with setup open. At 51 s uptime
  there were seven failed 2,312-byte requests and zero DMA failures
  or BLE guard refusals. Peak heap savings were not measured.
  A later 77-second 0.1.79 SuperMini check completed 18 test GETs
  and nine counter reads. Of 20 new allocation failures, 19 coincided
  with HTTP. The BLE guard recorded none. Boundary reads also generate
  HTTP traffic. See docs/VALIDATION.md for attribution limits.
  Isolated C3 SuperMini 0.1.80 diagnostic only. Authenticated status
  with memory=2 separates dashboard, compact, full and probe transfers
  from remaining activity. Rows record total failures, 2,312-byte
  failures, DMA failures, calls and elapsed ms. Outside contains only
  the three failure counts. These are timing correlations. Native tests,
  package checks and host replay passed. App 1,936,400 bytes, static
  RAM 54,424 bytes. Owner-approved SuperMini WLAN OTA from 0.1.79
  succeeded in 54.4 seconds. Login, previous slot, dashboard bytes,
  16 assignments, paired Matter and four reachable stations passed.
  The short test counted 12 failed 2,312-byte requests, nine during
  full status, two during compact status and one outside measured
  transfers. No DMA failures or BLE guard refusals were observed.
  Keep the 0.1.80 probe out of releases.
  Isolated 0.1.81 C3 SuperMini trial retains the probe and changes
  only the full status writer from 512 to 256 bytes. The 16-station,
  16-result fixture produced identical 10,231-byte responses. Native
  sanitizer checks, ELF guards, package checksums and OTA replay passed.
  App 1,935,920 bytes, static RAM 54,424 bytes. Owner-approved SuperMini
  OTA disconnected at 14 and 18 ms per 512 bytes, then succeeded in
  32.1 s at 5 ms. Login, previous slot 0.1.80, dashboard, 16 assignments,
  four reachable stations and paired Matter passed. Six full responses
  took 5,761 ms with 12 failed allocations versus 2,703 ms and nine
  on 0.1.80. The 256-byte trial was discarded.
  Isolated 0.1.82 C3 SuperMini trial uses 768-byte full status writes.
  Native sanitizer tests, byte comparison, package and OTA replay passed.
  Owner-approved WLAN installation took 31.1 s on the first attempt.
  Login, dashboard, 16 assignments, four reachable stations, paired
  Matter and previous slot 0.1.81 passed. Six full transfers took
  1,213 ms with two allocation failures. Loop minimum was 7,160 bytes.
  The repeated 0.1.82 run completed all 18 GETs. Six full transfers
  took 1,957 ms with seven of ten failed allocations. Keep 768-byte
  writes for C3 full status only. Keep the per-route probe out of
  releases and preserve the original authenticated memory=1 counters.
  The local 0.1.83 SuperMini app uses 1,935,200 bytes and 54,344 bytes
  of static RAM. Owner-approved OTA succeeded in one upload (32.3 s).
  Login, dashboard, 16 assignments, four reachable stations, paired
  Matter and previous slot 0.1.82 were verified after reboot. The ELF
  excludes the probe and memory=2 returns normal status on the device.
  Live status on the C3 SuperMini returned four discovery results in full
  mode and none in compact mode, with the same scan timestamp and stations.
  A passive 0.1.40 check measured a 7,020-byte foreground stack low-water
  mark across six complete samples while reading all four stations.
  A local C3 diagnostics build adds the BLE worker's stack low-water
  mark and largest free internal DMA block during normal operation and
  after a successful OTA write. The diagnostics build retained the
  18,432-byte foreground stack, 8,192-byte BLE worker stack and Rust arena
  while collecting commissioning, OTA and BLE job samples. The owner-approved USB install
  of the diagnostics build retained all four stations, Matter pairing and
  dashboard reachability. After USB reconnected, three samples covering
  background reads, discovery and a full dashboard request showed
  minimum foreground and BLE stack headroom of 10,360 and 4,808 bytes,
  and a smallest sampled DMA block of 10,228 bytes. The owner-approved
  diagnostic OTA reinstallation succeeded. Immediately before reboot the
  foreground and BLE low-water marks were 6,936 and 4,808 bytes and the
  largest free internal DMA block was 2,292 bytes. An Alexa attempt reached
  PASE with 7,464 bytes of foreground stack headroom; the app reported
  failure. The next owner-approved Alexa attempt completed in a fresh
  window, and the owner confirmed all four stations appeared in Alexa.
  The foreground stack margin was 5,228 bytes at completion and reached
  4,716 bytes shortly afterward. BLE stayed at 4,756 bytes. The largest
  free internal DMA block dipped to 2,036 bytes in the post-pairing samples.
  The owner approved a 0.1.41 C3 trial at 7,168 bytes for the BLE worker
  in Wi-Fi modes. Keep 8,192 bytes for Remote Mode and other chips, and
  retain the foreground stack and Rust arena. Keep the numeric diagnostics.
  The owner-approved USB installation verified all four parts and retained
  the same reachable stations and Alexa pairing. Ordinary reads and a
  discovery scan left at least 3,856 bytes free in the smaller BLE stack.
  Two WLAN attempts from 0.1.40 disconnected before installation.
  A same-version 0.1.41 binary WLAN reinstallation passed with the same
  512-byte pacing as the previous failed retry. The 7,168-byte stack
  boot reservation was logged, and all four stations and Matter pairing
  survived. The end-of-OTA DMA sample was 9,204 bytes and BLE stack
  watermark 3,728 bytes. Treat DMA samples as workload-dependent.
  After that test, the owner observed the dashboard failing again. BLE
  station reads continued while both the dashboard and public login
  endpoint timed out and the largest DMA block stayed at 1,460 bytes.
  The 0.1.42 C3 trial limits dynamic Wi-Fi RX buffers to six, honoring
  the static RX count and RX block-ack window as floors. Keep TX,
  aggregation, other chips and all existing stack reservations.
  The owner-approved restart restored HTTP on 0.1.41. The subsequent
  authorized OTA to 0.1.42 passed in one upload, retaining all four
  reachable stations and Matter pairing. Five full dashboard requests
  and 20 cache revalidations passed on the physical C3.
  With 16 saved entries, 0.1.43 status snapshots allocate only the actual
  NUL-terminated error text per station. Keep the status JSON fields,
  coherent snapshot, discovery behavior and unlocked network writes.
  With 16 empty error strings, C3 station record allocations total 1,872
  bytes before allocator overhead. The 0.1.43 WLAN upload disconnected
  after more than 1.3 MB; the owner-approved USB installation passed.
  A repeated 16-entry status test still reproduced an HTTP timeout with
  a 2,036-byte largest DMA block and continued BLE reads. The owner-approved
  recovery restart allowed a complete single status reply with all 16
  entries, four reachable assigned stations and a retained Matter fabric.
  The 0.1.44 dashboard requests `details=0` outside Debug mode. Keep all
  fields in the default status API. On C3, pace status response blocks and
  use the existing DMA guard and socket deadlines.
  The owner-approved removal of the twelve unassigned rows 5–16 on
  0.1.43 was verified after reboot. IDs 1–4 retained their assignments,
  were reachable, and the Matter pairing persisted.
  The owner-approved 0.1.44 OTA succeeded in one upload. All four
  assignments and Matter pairing persisted. Eight live compact
  status replies with four stations used 1,586 bytes each; the full
  status API returned 2,736 bytes with its diagnostic fields present.
  All six local packages and browser tests passed. An owner-approved
  physical 0.1.44 test saved four retained assignments and twelve
  unassigned rows. Twelve compact and eight full status requests passed.
  A live browser check and a two-tab trial passed with all 16 entries,
  four reachable stations and the same Matter fabric. The smallest
  sampled largest free DMA block was 2,548 bytes after the save.
  Preserve the distinction between sixteen saved rows and sixteen real
  BLE stations. Long-duration verification remains pending.
  On 0.1.45 two owner-approved attempts to assign test addresses to all
  twelve empty rows returned HTTP 503 at the station configuration save
  (`SAVE_FAILED`). The USB log reached the persistence phase, and the
  station rows and uptime stayed unchanged. Saving a test address for
  row 5 alone succeeded and restarted the C3. The four real stations
  read successfully and Matter retained its fabric. The fictional
  address timed out with BLE code 13. Seven status requests passed.
  The approved follow-up save for rows 6–16 again returned HTTP 503
  `SAVE_FAILED`, with no restart. The dashboard remained reachable.
  A later approved test removed rows 5–16, verified the restart with
  only the four real assignments, then recreated all twelve rows with
  addresses already filled in one save. Both saves and restarts passed.
  All 16 addresses persisted, along with the existing Matter fabric.
  All twelve test addresses timed out with BLE code 13. The first
  successful read interval for stations 1–4 grew to 88–90 seconds and
  briefly made all four unavailable before their next reads. All 24
  status requests and a full dashboard GET passed. The smallest
  sampled largest DMA block was 1,076 bytes. Rows 5–16 retain the test
  addresses. Long-duration behavior remains unverified.
  An isolated 0.1.44 flash trial removed WiFiManager's two shadowed
  upload route registrations. App size fell by 2,832 bytes on classic
  ESP32 and 5,504 bytes on C3 SuperMini, with setup and regular OTA
  symbols retained. The trial left the installed library and 0.1.44
  production build intact. The build-time change shipped in 0.1.45.
- Keep Wi-Fi modem sleep enabled with WIFI_PS_MIN_MODEM before BLE and after
  reconnect. Seed the Matter network store from saved Wi-Fi. Preserve IPv6
  policy, custom hostname, AP and DNS-SD behavior.
- Default setup SSID and hostname are `Lighthouse-Bridge-Setup-XXXXXX` and
  `lighthouse-bridge-xxxxxx` using the STA MAC suffix. Valid custom names take
  precedence. The Rust HTTP receiver serves a protected setup portal with
  USB diagnostics. BOOT is GPIO9 on C3 and GPIO0 on classic/S3.
- Release 0.1.34 uses the 0.1.30 WiFiManager auto-connect and portal
  path. The setup experiments in 0.1.31 through 0.1.33 are historical.
- On C3, the single-client NimBLE host uses 12 MSYS2 blocks and 12 incoming
  HCI ACL blocks. Preserve their block sizes, controller and advertising event
  configuration. This releases fixed heap reservations for HTTP and Wi-Fi.
  Actions run 45260071299 published 0.1.34. All six live profiles and firmware
  packages passed verification. C3 login and BLE behavior still need a
  hardware check with 0.1.34.
- With four stations on C3, 0.1.34 saved configuration and restarted as
  intended. Full dashboard transfers then stalled during BLE reads.
  From 0.1.35 the dashboard returns to sign-in in the open page after a
  station save and uses the public login-options version to detect a
  firmware change. On C3 full dashboard transfers reserve a brief BLE
  scheduling window, drain active work, and release it on every exit.
  Actions run 45267392693 published and verified all six profiles. The
  simulated save/restart flow passed. Physical C3 verification is pending.
  An owner-approved C3 SuperMini OTA from 0.1.34 was rejected with
  `OTA_WRITE_FAILED`; a paced retry also failed. Read-only verification
  afterward found 0.1.34 still running and all four stations reachable.
- Keep the 24-hex API key in NVS as the setup Wi-Fi password and integration
  key. First sign-in uses the key, then forces an own password. Store the
  salted PBKDF2-SHA256 hash, preserve optional username and session gates,
  and exclude key/name from public login options. Only show the USB sign-in
  hint before a personal password is set. Keep USB keys and codes in memory.
- Keep Home Wi-Fi and Local Wi-Fi independent of Remote Mode. Local Mode
  offers direct AP access without Matter. Active-low GPIO buttons use board
  allowlists, stable release, 40 ms debounce and one action per press.
  Remote Mode requires valid saved wake bindings for All on/All off and a
  station. Branch before Wi-Fi/HTTP/Matter, wake only on buttons, complete
  queued commands plus BLE cleanup and confirmation, then deep sleep.
  Two held for five seconds exit Remote Mode without sending power.
- The room label is private, editable and independent of network naming.
  Dangerzone follows account settings. Restart pauses new work, waits on
  BLE idle and reloads the same URL after sign-in becomes reachable. For a
  factory reset only, show a new random session-bound key before confirmation.
  The preview expires in five minutes. An exact confirmed key is written
  with the durable reset flag and reinstalled after erasing standard NVS
  before normal startup. Do not reset OTA selection or app slots. Keep the
  new setup credentials available on the old page after reset acceptance.
