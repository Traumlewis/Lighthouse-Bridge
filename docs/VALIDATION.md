# Firmware validation

## Saved Wi-Fi startup and release checks (0.1.133)

The initial connection used to disable automatic reconnect until the
dashboard started. A disconnect during that interval could leave the
station waiting for the setup timeout. The Rust event handler schedules
a foreground retry after one second. Obtaining an IP cancels the retry.
Manual setup cancels it before disconnecting. The 20-second deadline
is unchanged. The earlier RF disconnect reason remains unknown.

Both Rust suites passed 31 tests each, including boot button timing,
timer rollover, retry cancellation and post-join disconnection. The
native comparison suite, GPIO and OTA target tests, 14 package replays,
Pages assembly and 32 Python tests passed. Free space per OTA slot
ranges from 278,416 bytes on XIAO C6 to 426,016 on XIAO C3 and C3-Zero.

| SuperMini | 0.1.85 app | 0.1.133 app | 0.1.85 static RAM | 0.1.133 static RAM |
|---|---:|---:|---:|---:|
| C3 | 1,935,200 | 1,540,096 | 54,344 | 36,968 |
| C6 | 1,924,352 | 1,687,280 | 53,620 | 42,880 |

Values are bytes. The baseline uses the Arduino comparison builds,
including the original C3 recovery implementation. Native RAM counts
the linked DRAM data and BSS sections. SDK, radio stack and application
changes all contribute to this comparison. Static data excludes runtime
allocations and task stacks. Against 0.1.129 the C3 app grew 2,336 bytes
and C6 grew 2,432 bytes.

The browser suite passed with the classic ESP32 dashboard fixture.
The C3 SuperMini accepted 0.1.133 over Wi-Fi in 42.7 seconds. It rejoined
the home network automatically, with Matter ready and paired. The previous
slot showed 0.1.132. Neither a forced disconnect nor a fresh commissioning
was attempted. One successful boot does not establish retry reliability.

Some HTTP connections closed before returning a response, including
the first post-boot status request. Fifteen subsequent public login reads
returned HTTP 200. A full pass with GET retries logged one dropped status
request at 777 ms. It verified login, API restrictions, logout and cookie
revocation, the exact dashboard, the configuration digest, 16 entries,
four reachable stations and paired Matter. Median free heap over ten
samples was 51,800 bytes versus 51,652 on 0.1.132. No allocation failures
or BLE memory refusals were reported. Uptime differed. The HTTP cause
remains open and the test harness retries are not firmware changes.
A final full pass with retries disabled succeeded with 51,768 bytes
median free heap and no reported allocation failures.

## Inline Wi-Fi selection (0.1.132 trial)

The owner reported working setup on 0.1.131. The next local trial
combines manual entry and a native selector in one visible field.
Playwright checked the editable region and selector hit area, selection
after a manual edit, delayed results and refresh with both fields filled.
English and German passed at 320, 390 and 1280 pixels. The new selector
has only been tested in Chromium. Approved C3 SuperMini OTA took 48.9 s
and retained 0.1.131. After automatic reconnection at this boot, HTTP
confirmed 0.1.132, dashboard bytes, configuration, 16 entries, four
reachable stations and paired Matter at about 25 seconds uptime.

## Setup network selection (0.1.131 trial)

The owner reported a blank network list on 0.1.130. An in-progress
scan can render an empty list and the old form only offered browser
datalist suggestions. The new selector reads completed results and
retries empty lists at 2.2-second intervals, up to three requests.
Playwright passed English and German at 320, 390 and 1280 pixels.
Two simulated empty responses followed by results and a manual refresh
preserved both input fields. Actual RF scanning remains untested.

The C3 SuperMini package passed replay and slot checks with 426,352
bytes free per slot. The approved OTA from 0.1.130 took 57.2 seconds.
USB confirmed 0.1.131 in station mode at 13 seconds with no IP, then
AP+STA recovery at 29 seconds. The configured mode remained home.
The USB last_reason field tracks clients leaving the setup AP and
cannot diagnose the bridge's own connection to the router.

During a later explicit setup, USB reported AP+STA, the expected SSID,
channel 1 and zero joins. The owner could not see the SSID. After the
180-second timeout and automatic restart the bridge joined home Wi-Fi.
Dashboard bytes, configuration, 16 entries, four reachable stations,
paired Matter and fallback slot 0.1.130 were verified. USB configuration
does not establish that the AP transmitted beacons.

## Native sessions, request dispatch and Wi-Fi (0.1.130 trial)

The native session table holds four 48-character hex tokens with a
terminator, timestamp and two flags. On ESP32 this uses 224 static
bytes instead of 80 plus dynamic token buffers. Cookie lookup borrows
the request and checks the existing remembered-token digest on misses.
Credentials, hashes and the saved record format stay unchanged. Rust
selects login checks and dispatches validated requests only after the
parser releases its stack buffer. Radio startup, address configuration,
DHCP and reconnect handling use synchronous SDK operations. The
event thread shares only the atomic station link state.

The 0.1.129 baseline timed out once connecting during a burst of
requests. With 450 ms spacing, the session and HTTP checks passed.
Ten detailed status reads interleaved with five dashboard reloads
reported a median of 51,578 free heap bytes. The device had been up
for nearly an hour. Compare samples as observations, since uptime
and radio activity differ.

Both Rust runs passed 29 tests each. All 14 trial packages passed
local verification. The C3 SuperMini image uses 1,538,912 bytes
(+1,152), leaving 427,168 bytes per slot. The approved WLAN upload
returned HTTP 200 after 40.6 seconds. USB confirmed 0.1.130 and the
saved home mode, with no station connection, mode 3, setup_boot false
and no IP at 85 seconds. Matter was inactive in recovery. The initial
join failure reason is unknown. Only explicit setup has a timed exit.

After manual reconnection by the owner the C3 reported 0.1.129 in the
other slot. The dashboard, login, API access checks, session revocation,
export digest, 16 assignments and paired Matter passed. Ten samples
showed four reachable stations, median free heap 51,798 bytes, zero
allocation failures and zero BLE memory refusals. The 220-byte median
difference is too small to infer an improvement across different uptimes.

## WebFlasher release checks (0.1.129)

All 14 native profiles passed local WebFlasher assembly, image layout
and ZIP checks. The C3 SuperMini package matched the restored hardware
image byte for byte. All 32 Python tests and the full npm suite passed,
including simulated board selection, USB and both dashboard languages.
USB installation on every profile has not been verified physically.

## Native BLE scheduling and upload decisions (0.1.129)

After a write the locked Rust transition either finishes, schedules a
group retry or returns the delay for a private retry. A superseded
command skips further retries. The adapter rechecks the generation
before and after address recovery. Rust controls worker admission,
cursor rotation, idle timing and the Remote Mode stop decision. It
publishes complete scan snapshots and resolves device information
names from the last successful scan when the device omits its name.

The raw and multipart handlers use the same Rust upload decisions.
Only admission samples BLE state under lock. The adapter checks the
session, owner, token and origin again before flash commit. Tests cover
512 input combinations, raw length boundaries, invalid digests,
truncation, scan failures and the four identification outcomes.
Worker comparisons include 50,000 read and write cases plus 272
admission and exit combinations.

Both Rust variants passed 25 tests each, 32 Python tests passed and
all 14 packages passed host replay and slot checks. C3 SuperMini used
1,537,760 app bytes (+640) and C6 SuperMini used 1,684,848 (+672).
The approved C3 OTA took 45.2 seconds using the 0.1.128 receiver.
Login, dashboard bytes, unchanged configuration and backup validation
passed after reboot. The previous slot reported 0.1.128.

All 15 refresh samples showed four reachable stations and paired,
ready Matter. First attempts for the four physical stations completed
within 14.844 seconds of baseline. The last absent peer recorded an
attempt at 70.207 seconds. Minimum loop and BLE stack reserves during
refresh were 10,400 and 3,868 bytes. Discovery found four assigned
stations and station 1 matched the stored eight-field information digest.
After discovery and information retrieval, reserves were 7,720 and
2,620 bytes, free heap was 51,680 bytes and allocation failures and
BLE memory refusals remained zero. These are different workloads.
The owner subsequently approved a physical check of station 1.
Identify completed without a reported error. The dashboard API confirmed
On after 13.0 seconds and Sleep after 6.6 seconds. No other station was
commanded. Remote Mode was excluded.

The 0.1.129 receiver accepted a separate diagnostic image in 39.8 seconds.
It restarts before confirmation only when pending verification. After
17 seconds, the original 0.1.129 reported 11.5 seconds uptime and no
selectable previous slot. This is consistent with automatic rollback.
The USB monitor captured no boot marker, so the exact reset path could
not be verified. A normal 0.1.129 upload then succeeded in 44.6 seconds.
Login, dashboard, all assignments, backup validation and paired Matter
passed. Equal firmware versions are hidden by the slot switcher.
The diagnostic image and its source are excluded from release archives.

## Native BLE worker lifecycle (0.1.128)

Rust copies a job under the worker lock. After a recovery scan, the
worker rechecks the generation, radio restrictions and queue priority
without advancing the read cursor. A stale completion clears the old
retry and cannot confirm the new target. The C3 may defer a background
read once for 750 ms. A deferred second attempt keeps its retry status
and skips the address scan it already performed. Manual refresh and
command confirmation bypass that delay.

The Rust and C++ paths matched across 50,000 deterministic lifecycle
cases. A separate sequence covered timer wrap, connection failure,
address recovery, repeated memory pressure, manual refresh and a
generation change during a retry. The write test compares decisions
only. It sends no Bluetooth commands.

All 14 native packages passed replay and slot checks. The C3 SuperMini
image used 1,537,120 bytes and the C6 SuperMini used 1,684,176.
Both Rust suites passed 25 tests each and 32 Python tests passed.

The authorized C3 SuperMini WLAN upload took 44.3 seconds and retained
0.1.127. Login, dashboard bytes, configuration export and backup dry
run passed. After one refresh, first recorded attempt times relative
to the pre-request baseline were 9.164, 10.914, 12.114 and 14.816 seconds
for stations 1–4. Absent peers 5–16 recorded attempts at 38.266–77.829
seconds. All 16 samples showed four reachable stations and paired,
ready Matter. The loop and BLE stack minima were 10,660 and 3,728 bytes.
Allocation failure and BLE memory refusal counters remained zero.
The sample ended after 78.731 seconds. Long-term stability, physical
writes and recovery under forced memory pressure remain unverified.

## Native HTTP dispatch and Wi-Fi lifecycle (0.1.127)

The native server binds callbacks to the Rust table at startup. The
dashboard and setup portal use separate tables. Each method and path
pair must bind exactly once before the listener can start. Rust selects
the handler and checks session type, API key eligibility, request origin
and JSON media type. Streaming OTA retains token checks before the first
write and owner checks at commit. C++ supplies credentials, performs
route-specific service calls and owns the sockets. The native ELF must
contain lh_api_route. The Arduino build still requires lh_http_route.

Rust tracks connectivity and scan state across SDK events. Home Wi-Fi
continues to reconnect immediately on disconnection. If the driver
rejects the connection request, the foreground loop retries after one
second. A successful lease or manual mode cancels that retry. Setup and
local mode disable automatic reconnect. Credentials go to flash only
after obtaining an IP address. The adapter retains the ESP-IDF event
structures, radio calls and credential buffer.

The host suite exercises both dispatchers on sockets, including the
actual 35 dashboard and nine setup registrations, status reads, denial
responses and both OTA body formats. Rust tests cover 840 combinations
of session, key, origin and media type, HTTP lengths and 304 responses,
256 network change cases, persistence order and timer wrap.
The isolated Python suite passed 32 tests with 0.1.85 fixtures.

All 25 Rust tests passed in debug and release builds. The socket
test with AddressSanitizer and UndefinedBehaviorSanitizer passed both
OTA formats with the full C3 SuperMini package. All 14 profiles passed
native package, partition, linker, replay and slot checks. The C3 and
C6 SuperMini packages passed replay in both the 0.1.126 and 0.1.127
readers. The C3 SuperMini application uses 1,537,168 bytes (+2,608)
with 428,912 free per slot. The C6 SuperMini uses 1,683,984 bytes with
282,096 free per slot.

The approved C3 SuperMini OTA took 42.7 seconds. Home Wi-Fi returned
and the other slot offered 0.1.126. An initial comparison used a
stale XIAO HTML fixture from the shared build directory. Check the
board label when collecting generated files. The installed package
digest matched the final SuperMini rebuild and the dashboard matched
the SuperMini HTML byte for byte. The existing password worked,
the 16-entry export digest was unchanged and a backup dry run passed.
Before and after OTA the same eight unauthenticated requests returned
401, four unavailable paths returned 404 and the ETag returned 304.
Authenticated reads and three dashboard reloads passed. At 54.9 seconds
uptime four stations were reachable, Matter was ready and paired, and
the allocation failure count was zero. No live disconnection, portal
switch, physical power command, commissioning or forced rollback was
performed. Other boards were tested locally only.

## Native station state and JSON documents (0.1.126)

The native ESP-IDF build uses Rust for group and individual requests,
read and write completion, stale generations, command confirmation,
Matter toggles and V1 reachability. A batch uses one timestamp under
the worker lock. Only surviving station identities retain their Matter
endpoints after an interrupted save. The checkpoint still covers up
to 32 bindings for 16 current and 16 proposed stations.

The Rust document reader decodes strings in place, borrows a fixed
node pool and filters bundled settings during boot. The C++ document
views keep the existing route and storage call sites. Input stays alive
through the last read. Rust emits JSON to the existing count and write
sinks. The firmware schema uses integers from -2147483648 to 4294967295.
The document reader rejects duplicate keys, invalid UTF-8, fractional
numbers, more than eight container levels and trailing data. The
fast path for simple power requests retains its existing parser.

Run `bash test/check_rs_config.sh` with the pinned Rust toolchain.
Host checks matched 50,000 state transitions and 1,920 station record
cases against the C++ reference. Native tests covered all 16 Matter
endpoints, V1 and V2 commands, 32 bindings, UTF-8 escapes, output failures
and memory limits. Eight C++ host binaries passed AddressSanitizer and
UndefinedBehaviorSanitizer. An additional local round trip compared
15,000 generated JSON values with Python. The 31 Python tests used
the isolated 0.1.85 release fixtures.

All 19 Rust tests passed in debug and release configurations. All
14 native packages passed symbol, partition, OTA replay, corruption,
truncation and slot identity checks. Both the 0.1.125 and 0.1.126
readers accepted both SuperMini versions for C3 and C6. Compared with
0.1.125 the application shrank by 6,080 bytes on C3 SuperMini and
5,168 bytes on C6 SuperMini. These figures measure flash space.

| Profile | App bytes | Free bytes per slot |
| --- | ---: | ---: |
| esp32 | 1540960 | 425120 |
| esp32-key | 1540688 | 425392 |
| weact-c3 | 1534528 | 431552 |
| c3-supermini | 1534560 | 431520 |
| s3-supermini | 1548528 | 417552 |
| xiao-c3 | 1534544 | 431536 |
| xiao-s3 | 1548544 | 417536 |
| c3-zero | 1534528 | 431552 |
| s3-zero | 1548544 | 417536 |
| c6-devkitc-1 | 1681392 | 284688 |
| xiao-c6 | 1681760 | 284320 |
| c6-zero | 1681360 | 284720 |
| waveshare-c6-dev-kit | 1681408 | 284672 |
| c6-supermini | 1681392 | 284688 |

The approved C3 SuperMini WLAN upload from 0.1.125 completed in
43.2 seconds. The previous slot offered 0.1.125. The bridge rejoined
home Wi-Fi, accepted the existing login and served the expected dashboard.
At 13.1 seconds uptime four of 16 entries were reachable and Matter
reported ready and paired. The backup dry run passed with confirm=false.
The final export digest matched the pre-update digest. At 24.3 seconds
uptime the allocation failure count was zero. This short check did
not exercise physical switching, forced rollback or C6 hardware.

## Backup import (0.1.125)

Rust now validates room and device names and resolves raw MAC and BSID
values against the local station table. The adapter checks JSON types,
discards imported IDs and retains the existing commit path. Host checks
compared 35 label combinations and 105 station combinations with the
previous rules. Both SuperMini versions 0.1.124 and 0.1.125 passed local
OTA replay, slot, corruption and truncation checks with both readers.
C3 uses 1,540,640 bytes (+160), C6 uses 1,686,560 (+144).
The approved C3 SuperMini WLAN upload through the 0.1.124 receiver
took 45.7 seconds. After restart the slot API offered 0.1.124. Login
and exact dashboard bytes passed. At 16.7 seconds uptime four of 16
entries were reachable and Matter was ready and paired. The backup
dry run returned valid with confirm=false and the final export digest
matched the pre-update digest. No import was committed.

## Web sessions and account preferences (0.1.124)

The native trial includes the OTA changes from 0.1.122 and 0.1.123.
Rust selects a free or oldest slot and the first fresh matching session
using one timestamp per decision. C++ compares tokens and retains the
existing cookie, remembered digest and NVS format. Missing remember_session
retains the current setting. Invalid names retain error precedence.
The host suite compared 12,288 session combinations and 504 account
inputs including timer wrap, ties, omitted fields and wrong JSON types.

Both native SuperMini images grew by 272 bytes over 0.1.123. C3 uses
1,540,480 bytes and C6 uses 1,686,416. Both receivers recognized the
0.1.121 and 0.1.124 packages for both boards. Replay, corruption,
truncation and slot checks passed. The new reader also passed replay
of all 14 native 0.1.120 packages.

The approved C3 SuperMini WLAN upload from 0.1.121 took 53.7 seconds.
The slot API retained 0.1.121. Dashboard bytes, login, configuration
digest and backup validation passed. Four stations among 16 entries
were reachable at 13.7 seconds and Matter remained ready and paired.
After logout the first session cookie returned HTTP 401 while the
second session still read the same configuration. Both test sessions
were logged out. No account preferences were changed. Remembered login
across a reboot remains untested. See 0.1.125 for the subsequent upload.

## Rust OTA reservation and switch checks (0.1.123)

The native trial includes the 0.1.122 streaming changes. Rust evaluates
a snapshot of reservation, upload, completion and candidate flags. HTTP
authentication and ownership, BLE pause, image verification and boot slot
selection remain in the adapter. The host suite checked 2,048 combinations
including commissioning, restart, portal and BLE activity. Expiry was
checked at 0, 59,999, 60,000 and 60,001 ms with and without timer wrap.

Local replay accepted all 14 native 0.1.120 packages. Both 0.1.121 and
0.1.123 readers recognized the C3 and C6 SuperMini packages from both
versions. SHA-256, corruption and truncation tests passed. Compared with
0.1.121, C3 grew by 224 bytes to 1,540,208 and C6 by 256 to 1,686,144.
No hardware update was performed. To exercise the new receiver on hardware,
an upload must originate from a running 0.1.123 bridge.

## Rust OTA payload checks (0.1.122)

Rust validates chunk lengths before scanning for the product marker.
After the first match, length checks and hashing continue through the
last byte. Both receiver paths passed test/check_rs_config.sh including
a missing marker with a matching digest, a marker at image end, trailing
data and receiver reuse. A local seeded comparison against the previous
matcher agreed on all 20,000 streams. The new reader accepted all 14
0.1.120 packages. Both readers passed SHA-256, corruption, truncation
and slot tests on the 0.1.121 and 0.1.122 C3 and C6 SuperMini packages.

The C3 image grew by 32 bytes to 1,540,016, leaving 426,064 per slot.
The C6 image grew by 80 bytes to 1,685,968, leaving 280,112 per slot.
No hardware update or automatic rollback test was performed. A hardware
test of the new receiver needs an upload from a running 0.1.122 build.

## Rust slot reader (0.1.121)

Rust scans product and version markers and legacy dashboard ETags.
The adapter supplies 1,024-byte blocks with up to 96 bytes of lookahead
and retains chip, partition and image verification. Both readers passed
the host cases for block boundaries, duplicate markers, legacy precedence,
maximum version length and failed reads. The Rust reader recognized all
14 native 0.1.120 images. Both readers recognized the local 0.1.121 C3 and
C6 SuperMini packages. OTA replay in 512-byte chunks passed, including
rejection of corrupted and truncated packages.

| SuperMini | App bytes | Change from 0.1.120 | Free per slot |
| --- | ---: | ---: | ---: |
| C3 | 1,539,984 | +192 | 426,096 |
| C6 | 1,685,888 | +208 | 280,192 |

The approved C3 SuperMini WLAN upload from 0.1.120 took 43.1 s.
Manual switches to 0.1.120 and back to 0.1.121 passed. After all three
boots the other slot was recognized, fresh login and dashboard bytes
matched, the export digest was unchanged and Matter remained paired.
Four of 16 entries were reachable at 13.6, 11.4 and 12.0 s uptime.
No automatic rollback was triggered. C6 checks were local only.

## Native ESP-IDF follow-up (0.1.118–0.1.120)

The isolated builder now uses all 14 entries in tools/rs_boards.py.
Pass the original board macro to both C++ translation units. Set GPIO3
and GPIO14 low for the Seeed XIAO C6 onboard antenna. XIAO S3 uses an
8 MiB header and octal PSRAM. S3 SuperMini and Zero use 4 MiB headers
and quad PSRAM. Use a fresh build directory for each board when moving
from the older defaults. Keep both existing app partitions.

The approved C3 SuperMini home WLAN upload from 0.1.117 to 0.1.118
took 43.0 s. The USB Serial/JTAG driver restored diagnostic replies.
The previous version was absent from the slot response even though
the local slot reader recognized the original 0.1.117 image. The
Arduino SDK enabled bootloader rollback, while the initial native app
did not confirm pending images. The old slot state was not read
directly. Keep the existing rejection of invalid or aborted images.
0.1.119 enables rollback and confirms a pending image after the
HTTP listener starts and the foreground loop has run.

The next WLAN upload took 44.1 s. The 0.1.119 slot API offered 0.1.118.
Both trials passed 12 exact dashboard reads each with alternating full
and compact status, unchanged configuration exports, backup validation,
16 assignments, four reachable stations and paired Matter. The first
0.1.118 scan saw three assigned peers, the second saw all four. The
0.1.119 scan matched the earlier four-device set. All eight station 1
information fields matched the reference on both builds. At 94.9 s
0.1.119 reported 51,308 free heap bytes, 32,152 minimum free and 40,960
largest DMA block. No failed allocations or BLE memory refusals were
counted. No power commands were sent.

The first USB access response after reboot did not pass the live home
network assertion. Subsequent requests passed. The WebFlasher repeats
its queries every two seconds. A separate capture on 0.1.119 found
90 bytes of a partial log before an otherwise valid LH_INFO reply.
0.1.120 starts native USB JSON replies on a new line. Keep the WebFlasher
parser strict about protocol markers at the beginning of a line.

The C3 SuperMini WLAN upload from 0.1.119 to 0.1.120 took 41.8 s.
The slot API offered 0.1.119 after the restart. No slot switch, forced
rollback or further reboot was performed. Password login, full export
digest, backup dry run, 12 byte-exact dashboard downloads with alternating
status queries, all 16 entries, four reachable stations and paired Matter
passed. The scan found the four assigned peers. Station 1 returned all
eight information fields unchanged. At 93.2 s uptime the bridge reported
51,328 free heap bytes, 33,300 minimum free, 38,912 largest DMA block,
10,692 foreground and 2,624 BLE stack headroom. There were no reported
failed allocations or BLE memory refusals. This is a short test.

Three USB sessions each sent three pairs of WebFlasher queries at two
second intervals. The actual site parsers accepted nine live device and
nine paired Matter responses. An additional incomplete 49-character
device record was discarded at startup. Three separate rounds of device,
Wi-Fi and Matter commands passed. No raw USB responses are stored here.

The owner-approved C3 SuperMini manual slot test used the dashboard API
to switch from 0.1.120 to 0.1.119 and back. Both boots passed fresh login,
exact dashboard and configuration digest checks. At 10.3 and 12.4 s uptime
respectively, four of 16 entries were reachable and Matter was ready and
paired. Both reported the opposite slot correctly. No automatic rollback
or station switching was triggered.

All 14 local native 0.1.120 images passed the ELF, partition, chip,
capacity and slot identity checks, 512-byte receiver replay, SHA-256,
corruption and truncation tests. Only C3 SuperMini ran on hardware.
The host suite and WebFlasher serial tests passed. All 31 Python tests
passed using the matching 0.1.85 fixture for the legacy release assets.
The workspace dist still contains 0.1.75. No release files were replaced.

| Profile | App bytes | Free bytes per slot |
| --- | ---: | ---: |
| esp32 | 1543520 | 422560 |
| esp32-key | 1543216 | 422864 |
| weact-c3 | 1539760 | 426320 |
| c3-supermini | 1539792 | 426288 |
| s3-supermini | 1550944 | 415136 |
| xiao-c3 | 1539760 | 426320 |
| xiao-s3 | 1550944 | 415136 |
| c3-zero | 1539744 | 426336 |
| s3-zero | 1550960 | 415120 |
| c6-devkitc-1 | 1685680 | 280400 |
| xiao-c6 | 1686048 | 280032 |
| c6-zero | 1685648 | 280432 |
| waveshare-c6-dev-kit | 1685696 | 280384 |
| c6-supermini | 1685680 | 280400 |

## Native ESP-IDF trial (0.1.117)

The isolated target uses the ESP-IDF 5.5.5 revision pinned in
tools/prepare_c6_sdk.py. It starts the existing bridge in app_main on
an 18,432-byte main task. C++ adapters use ESP-IDF GPIO, Wi-Fi, netif,
lwIP sockets, serial console and FreeRTOS. ArduinoJson 6.21.5 remains
a standalone header dependency. Rust controls the connection guard,
security retry, encryption deadline and disconnect wait. The SDK owns
the GAP events, link handle, host task, ATT callbacks and mbufs.

Activate the pinned IDF Python environment with zopfli, GCC 14.2.0 and
the project Espressif Rust toolchain on PATH. Set IDF_PATH to the pinned
checkout with submodules initialized. The old --json-src option was removed in 0.1.126. The reference
tests still use ~/Arduino/libraries/ArduinoJson/src.
Run from the repository root.

```sh
bash test/check_rs_config.sh
python tools/build_native_idf.py --board c3-supermini
```

The build stages a versioned Rust manifest and dashboard under the build
directory. Use a separate directory per profile. Output is an OTA trial
under .pio/idf-<profile>. Never replace an installed bootloader, partition
table or OTA data with CMake outputs during an OTA test.

| Profile | Native app bytes | Free per slot | Saved vs 0.1.115 |
| --- | ---: | ---: | ---: |
| esp32 | 1542640 | 423440 | 303872 |
| c3-supermini | 1533120 | 432960 | 306144 |
| s3-supermini | 1544864 | 421216 | 241280 |
| c6-supermini | 1679248 | 286832 | 189808 |

All four locally built images passed the ELF guards and OTA packaging.
The link maps use the ESP-IDF libbt GAP implementation. Each partition
table matched the 0.1.115 baseline byte for byte. A local replay harness
used the previous Rust header and chip checks, verified SHA-256 and
rejected corrupt and truncated packages on all four targets. Its old
1,700,000-byte fixture lower bound was replaced by the actual OTA header
plus ESP image prefix length. No firmware check was relaxed. Host tests
covered delayed cleanup across timer wrap and the new text buffer under
ASan and UBSan. The approved C3 SuperMini WLAN upload from 0.1.115
took 34 seconds and retained that slot. Home Wi-Fi, password login,
dashboard bytes, full export digest, backup dry run, 16 entries and
paired Matter passed. Four stations were reachable at 12.2 s uptime.
Free heap was 31,084 bytes before OTA (5.4 h uptime) and 56,416 at
75.6 s after restart. Largest DMA blocks were 19,444 and 45,056 bytes.
No allocation failures were counted. Different uptimes limit comparison.
USB diagnostics passed before OTA. After OTA LH_INFO failed repeatedly
on the same VM port, including a host tty drain stall. Cause unknown.
The owner confirmed that Alexa switching worked through the existing
Matter pairing on the C3 SuperMini after the 0.1.117 update.
Pending checks include USB recovery, remembered sessions, direct BLE
commands, setup DNS, GPIO, remote wake and an outgoing OTA.
No release deployment.
Other WebFlasher profiles still use the existing release path.

## SDK BLE host with Arduino runtime (0.1.116)

The intermediate --sdk-ble variant retained the Arduino runtime on C3,
S3 and C6. Classic used the existing NimBLE-Arduino host. The default
Arduino build retains its previous host and C6 staging. Four packages,
19 Rust tests, 29 Python tests and the native suite passed locally.
C3 SuperMini used 1,866,720 app bytes and 46,984 static RAM bytes.
The SDK host has different heap allocations at startup. No physical
memory comparison was made.

## Configuration, USB diagnostics and maintenance (0.1.115)

Rust derives device names, validates bundled room and device labels and
classifies stored web credentials by their existing lengths. The C++
adapter still decodes ArduinoJson, reads and writes NVS and performs the
physical restart. Rust interprets maintenance requests, enforces preview
and restart timing and sequences boot reset operations. The native fake
storage tests cover invalid confirmations and failure ordering. The
HTTP adapter now borrows headers, paths and labels where their lifetime
allows it and shares the Origin check across setup, dashboard and OTA.

The serial parser rejects overlong and embedded-NUL commands. Rust
serializes LH_INFO, LH_WIFI_INFO and LH_MATTER_INFO through a buffered
sink. The 32-bit Matter snapshot uses 1,000 bytes of stack during the
query instead of a dynamically allocated JSON document. The C++ adapter
releases the station lock before writing. Native tests verify command
framing, escaped names, 16 stations, empty lists, all 32 pairing-state
combinations and short writes. No live password or factory reset test.

The native suite, 19 Rust and 29 isolated Python tests passed. Chromium
owner/maintenance and account tests passed in English and German after
matching the mock firmware version to the isolated build. Checksums,
ELF symbols, OTA replay and unchanged pre-app binary checks passed.

| Profile | App bytes | Flash change vs 0.1.114 | Free per slot | Static RAM | RAM change |
| --- | ---: | ---: | ---: | ---: | ---: |
| ESP32 | 1846512 | +896 | 119568 | 64060 | -64 |
| C3 SuperMini | 1839264 | +816 | 126816 | 51576 | -64 |
| S3 SuperMini | 1786144 | +1072 | 179936 | 60132 | -64 |
| C6 SuperMini | 1869056 | +848 | 97024 | 52940 | -72 |

The owner-approved C3 SuperMini OTA from 0.1.114 took 39.8 seconds.
Home Wi-Fi, login, dashboard bytes and all 16 assignments matched.
Four stations were reachable at 13.3 seconds uptime. USB returned all
three diagnostic responses, 16 entries, four reachable and paired Matter
with a null pairing code. A second dashboard check at 34.9 seconds showed
9,760 bytes loop and 2,940 bytes worker minimum stack reserve with zero
recorded allocation failures. This short check does not measure long-term
heap behavior. No Alexa command, live reset or other board was tested.

## Setup DNS, radio sequence and HTTP routes (0.1.114)

AsyncUDP delivers setup packets to Rust with a 320-byte reply buffer.
A and ANY return 192.168.4.1. Other IN types receive a negative SOA
with a five-second minimum. The handler ignores malformed names and
does not echo additional records. Matter mDNS is unchanged. A local
UDP loopback harness verified 16 replies including EDNS, maximum length
names, AAAA and HTTPS queries. Hardware captive portal testing is open.

Rust orders saved, local, setup and join operations. The C++ adapter
retains radio calls and credential erasure. Portal Origin checks avoid
an intermediate String. Rust selects the first exact method and path
match in the current route table. The adapter retains dispatch and
upload callbacks. Native socket tests included both upload formats.

19 Rust and 29 isolated Python tests passed, along with native tests,
EN/DE synthetic browser checks, ELF guards, package checksums, OTA
replay and unchanged pre-app binary checks. Static RAM was unchanged
on all four builds. Flash comparisons use 0.1.113 on the same board.

| Profile | App bytes | Saved | Free per slot | Static RAM |
| --- | ---: | ---: | ---: | ---: |
| ESP32 | 1845616 | 992 | 120464 | 64124 |
| C3 SuperMini | 1838448 | 1808 | 127632 | 51640 |
| S3 SuperMini | 1785072 | 1472 | 181008 | 60196 |
| C6 SuperMini | 1868208 | 1584 | 97872 | 53012 |

The approved C3 SuperMini home OTA took 38.7 seconds and retained
0.1.113 in the inactive slot. Login, dashboard bytes, all 16 assignments
and paired Matter status matched. All four real stations were reachable
by 13.9 seconds uptime. No physical switching or mode change was tested.

## Rust setup page rendering and redirects (0.1.113)

Rust measures the manual form before the C++ adapter reserves its page
buffer. The second pass may include scan options. If the remaining HTML
does not fit, reuse the buffer without scanning again. No temporary copy
of the escaped AP name or page-wide string replacement is required.
Dynamic heap savings on a physical AP have not been measured.

The native suite checked root host decisions, literal substitutions,
HTML output and fallback. An ASan/UBSan adapter harness tested 500
capacity limits, failed joins, joining refresh and HTTP 503. Chromium
passed EN/DE checks at 320, 390 and 1280 px. All 16 Rust tests passed.
The root dist folder contains older 0.1.75 assets and lacks the expected
0.1.85 ZIP. All 29 Python tests passed on isolated 0.1.113 assets.
Checksums, unchanged pre-app binaries, OTA replay and ELF checks passed
on four profiles. Static RAM was unchanged compared with 0.1.112.

| Profile | App bytes | Change | Free per slot |
| --- | ---: | ---: | ---: |
| ESP32 | 1846608 | +912 | 119472 |
| C3 SuperMini | 1840256 | +672 | 125824 |
| S3 SuperMini | 1786544 | +880 | 179536 |
| C6 SuperMini | 1869792 | +720 | 96288 |

The approved C3 SuperMini OTA from 0.1.111 completed in 38.7 seconds.
The other slot retained 0.1.111. Home Wi-Fi, login, dashboard bytes and
16 assignments matched. Matter was ready and paired. Four stations were
reachable at 13.6 seconds uptime. No live setup, mode change or Matter
switching was performed.

## Rust setup Wi-Fi scan (0.1.112, local only)

Rust handles scan status and bounded HTML option rendering. C++ reads
the radio results, releases completed scans and starts the next scan.
Native tests covered pending, failed and empty scans, escaped names,
duplicates, the 24-result limit and append failure. A temporary host
harness with ASan and UBSan exercised the form at 500 capacity limits
and checked HTTP 503 when even the manual form could not fit. Chromium
passed synthetic EN/DE portal checks at 320, 390 and 1280 px.

All 16 Rust and 29 Python tests and four local package checks passed.
Static RAM was unchanged from 0.1.111. Runtime heap usage and actual
radio behavior remain unmeasured. No device update was performed.

| Profile | App bytes | Change | Free per slot |
| --- | ---: | ---: | ---: |
| ESP32 | 1845696 | +544 | 120384 |
| C3 SuperMini | 1839584 | +608 | 126496 |
| S3 SuperMini | 1785664 | +512 | 180416 |
| C6 SuperMini | 1869072 | +640 | 97008 |

## Rust Wi-Fi startup and portal state (0.1.111)

Rust owns the boot result, portal phases, join deadline, setup timeout
and persistence order. The C++ adapter performs radio and storage calls
and dispatches HTTP after the mutable state borrow ends. Tests include
timer wrap, failed saves, recovery after local AP startup failure and
an active join across the manual portal deadline.

The native suite, 16 Rust tests, 29 Python tests and four package checks
passed. A local C++ ABI harness compared 3,840 transitions and callback
sequences. Chromium checked EN/DE setup layouts at 320, 390 and 1280 px
with synthetic scan data. Static RAM increased by 8 bytes per profile.
Free flash per slot was 120,928 bytes on classic ESP32, 127,104 on C3,
180,928 on S3 and 97,648 on C6 using SuperMini variants.

Approved C3 SuperMini home WLAN OTA took 38.5 seconds and retained
0.1.110. Login, dashboard, unchanged settings, backup validation, 16
entries and paired Matter passed. All four real stations were reachable
by 14.8 seconds uptime. No physical portal, local AP, failed join,
controller or other board test was performed on this build.

## Rust link and GATT adapter (0.1.110)

Rust parses the address, controls the connection deadline, waits seven
connection intervals and retries HCI 0x3e once. It also tracks the service
and characteristic selection, read fallback and security retry. Native
glue owns GAP events, disconnect cleanup, the ATT callbacks and mbuf copies.
No NimBLEClient is created. Keep the existing memory threshold and host.
The native suite including the Rust/C++ mock, ASan/UBSan mock run, 16 Rust
tests, 29 Python tests, classic/S3 Pages assembly and four package checks
passed. The SDK-only variants also passed package checks. Their maps
resolve GAP from libbt and contain no NimBLE-Arduino path.

| Profile | App bytes | Free per slot | Static RAM | SDK-only app | SDK-only static RAM |
|---|---:|---:|---:|---:|---:|
| ESP32 | 1,845,328 | 120,752 | 64,116 | unavailable | unavailable |
| C3 SuperMini | 1,838,848 | 127,232 | 51,632 | 1,866,288 | 47,048 |
| S3 SuperMini | 1,785,280 | 180,800 | 60,188 | 1,806,912 | 55,568 |
| C6 SuperMini | 1,868,384 | 97,696 | 53,004 | 1,887,232 | 48,948 |

Only the first variant is selected. The SDK-only experiment used the
bundled host, SDK pool/role defaults and a 512-byte contiguous memory
threshold. All three images grew. Static RAM does not account for heap
allocated at host startup. The C3 and S3 SDKs enable three links, the
rebuilt C6 SDK enables one and all three include peripheral and broadcast
roles. The classic SDK uses Bluedroid. The SDK-only builds were not flashed.

The approved C3 SuperMini WLAN upload from 0.1.109 took 38.0 seconds.
Login, dashboard, backup, 16 assignments, paired Matter and the eight
station 1 fields matched. All four real stations were reachable at
7.4 seconds uptime. Dashboard polling confirmed On at 16.4 seconds and
Sleep at 3.3 seconds after their respective commands. Station 1 started
and ended asleep. At 65.6 seconds uptime the worker minimum was 2,860
bytes with no recorded failed allocations or BLE refusals. This short
run does not establish a latency or stack regression. No new commissioning,
controller, Identify, V1, remote wake or other board test was performed.

## Direct NimBLE GATT operations (0.1.109)

The worker uses the pinned host C API for service and characteristic
discovery, long reads, short fallback and both write modes. A sequence
token protects the 512-byte worker stack buffer from delayed callbacks
after a 30-second procedure timeout. NimBLE-Arduino still owns host
startup, shutdown, connections, security and disconnect. The linked
NimBLEClient::getService symbol disappeared on all four targets.

Compared to 0.1.108 the app saved 2,976 bytes on classic ESP32, 3,536 on
C3, 2,944 on S3 and 3,440 on C6 (SuperMini variants). Static RAM grew
by 8 bytes on each. All four package checks, local classic/S3 Pages
assembly, 29 Python tests, 15 Rust tests and native checks passed.
Mock GATT callbacks passed ASan/UBSan including late delivery, wrap,
oversized data, secure retry and multipart reads. Approved C3 SuperMini WLAN
OTA from 0.1.108 took 39.9 seconds. Login, dashboard, backup, 16 entries,
four reachable stations and paired Matter passed. All eight station 1
fields matched before and after OTA. At 76 seconds uptime the minimum
worker stack reserve was 2,896 bytes versus 3,228 before OTA at a longer
uptime. No failed allocations or BLE memory refusals were recorded.
The approved station 1 test started and ended in Sleep. Identify
completed without a reported error. The LED was not observed. Polling
showed Booting at 3.3 seconds, confirmed On at 13.2 seconds and confirmed
Sleep 3.3 seconds after the sleep request. Worker minimum remained at
2,880 bytes across the cycle with zero allocation failures and BLE
memory refusals. V1, standby and other boards remain unverified.

## Ordinary read rotation (0.1.108)

On 0.1.107 the first recorded attempts of test slots 14–16 eventually
completed at 302.0, 305.2 and 308.3 seconds uptime. A priority read of
station 4 can repeatedly move the shared cursor back to station 5.
Track ordinary reads separately and pass a copy during recovery probes.

In a ten-minute simulation with four reachable peers (1,600 ms reads)
and twelve absent peers (3,150 ms attempts, 500 ms retry delay), the
first complete round fell from 227.6 to 101.2 seconds. Maximum age
for the four reachable stations stayed at 31.6 seconds in both runs.
The timer-wrap case matched. 50,000 generated queues checked the
shared-cursor baseline and priority invariants for an offset cursor.

All four local packages, 15 Rust tests, 29 Python tests and staged
classic/S3 Pages assembly passed. C3 static RAM stayed at 51,624 bytes.
The app grew by 80 bytes to 1,847,104. Approved C3 SuperMini WLAN OTA
took 38.9 seconds and retained 0.1.107. Login, dashboard, configuration,
backup validation and paired Matter passed. One manual refresh started
at 25.585 seconds uptime. Relative to that sample, slots 1–4 reported
fresh values within 16.243 seconds. Slots 14–16 recorded failed attempts
at 74.045, 77.199 and 80.353 seconds. Maximum observed gap between
successful updates for physical peers was 35.801 seconds. All 16 slots
completed versus about 278 seconds on 0.1.107. These are single runs
with different starting uptimes and ongoing background polling.

## BLE worker scheduling (0.1.107)

The Rust scheduler borrows one row at a time under the worker lock.
The task retains radio ownership, generation checks, queue mutation
and memory deferral. The reference test compares 50,000 generated
queues with the 0.1.106 selection rules, including timer wrap, read
interval boundaries, group confirmation, recovery scan rechecks,
manual reads, quiet mode and retry jitter.

All comparisons, 15 Rust tests, 29 staged Python tests, local classic
and S3 Pages assembly and four package checks passed. Static RAM was
unchanged. Free bytes per slot were 114,064 on classic ESP32, 119,056
on C3, 174,496 on S3 and 89,808 on C6 (SuperMini variants).

Approved C3 SuperMini WLAN OTA took 39.1 seconds and retained 0.1.106.
Login, dashboard, unchanged backup, 16 entries and paired Matter passed.
One refresh at 30.8 seconds uptime produced fresh measurements for all
four physical stations by 46.5 seconds uptime. Three manual reads were
still queued after 94 seconds. The queue emptied by 164.4 seconds uptime,
but slots 14–16 still had zero last_read_attempt_ms at 269.3 seconds
uptime while 5–12 repeatedly recorded connection failures. Investigate
retry fairness when freshness reads reset the cursor. A zero timestamp
does not exclude an initial attempt. No switching or reset was observed.

## Power and Identify transactions (0.1.106)

Rust chooses the characteristic, command bytes, response flag and timing.
The NimBLE adapter holds the client and selected characteristic for one
synchronous transaction. V1 waits 1,000 ms even without read capability.
V2 waits 250 ms only for readable power characteristics. Identify prefers
an acknowledged write and skips readback. The worker retains retry policy.

The 15 Rust tests include mock checks of V1 packets, V2 power and Identify
capabilities, rejected writes and unavailable readback. The native suite,
29 staged Python tests, local Pages assembly for classic and S3, and four
package checks passed. The local ELF check now expects lh_gatt_write.
The V1 encoder is called directly from Rust and no longer appears as a
separate C3 ELF symbol. Free flash per slot was 114,464 bytes on classic
ESP32, 119,264 on C3, 174,912 on S3 and 90,144 on C6 (SuperMini variants).
The approved C3 SuperMini WLAN upload took 38.3 seconds and retained
0.1.105. Login, dashboard, backup validation, 16 assignments, four
reachable stations and paired Matter passed. Station 1 started asleep.
Identify completed without a reported error (LED not observed). The
dashboard API test sampled booting at 9.0 seconds, confirmed On at
13.6 seconds and confirmed Sleep 6.6 seconds after the sleep request.
These are polling times. V1, standby, controller commands and other
boards remain untested on hardware for this trial.

## Read-only BLE transactions (0.1.105)

Rust orchestrates the synchronous connection with a 3,000 ms timeout
and one host retry, selects the V1 or V2 read, and decodes optional
device information. NimBLE-Arduino retains client ownership, service
lookup, ATT reads and disconnect. The worker keeps the memory guard,
cleanup barrier and outer retry. Write, Identify and post-write
readback operations still use their previous implementation.

The native comparison suite, 12 Rust tests, 29 staged Python tests
and four package checks including ELF, checksums and OTA replay passed.
Free bytes per slot were 114,096 on classic ESP32, 118,784 on C3,
174,624 on S3 and 89,664 on C6 using SuperMini profiles for the last
three. Static RAM was unchanged versus 0.1.104. The approved C3 SuperMini
WLAN upload took 38.3 seconds and retained 0.1.104. Login, dashboard,
backup validation and all 16 assignments passed after restart. At
13.8 seconds uptime four stations were reachable and Matter was ready
and paired. All eight station 1 information fields matched the baseline.
No switching, Identify or controller commands were tested. Other boards
remain unverified on hardware for this trial.

## BLE discovery and retry reports (0.1.104)

The existing worker already invoked ble_gap_disc directly. The four
baseline link maps resolve ble_gap.c from NimBLE-Arduino. This trial
moves legacy name decoding, address formatting, deduplication, capacity
handling and retry advertisement selection to Rust. The GAP callback
borrows reports synchronously. The worker still owns completion, fixed
buffers and scan timing. Connection establishment and GATT are unchanged.

The native and Rust callback tests passed the report flood, recovery,
startup failure, interrupted scan and 8,192 generated payload comparisons.
The adapter also compiled separately with the ESP-IDF GAP headers for
C3, S3 and the rebuilt C6 SDK. These header checks do not replace the
linked host. The classic ESP32 SDK selects Bluedroid and disables NimBLE.

All four packages passed ELF, layout, checksum, socket and OTA replay
checks. The ten Rust tests and 29 staged Python tests passed. Free
bytes per app slot were 114,592 on classic ESP32, 119,568 on C3,
175,072 on S3 and 90,512 on C6 using the SuperMini profiles for the
last three. The C3 app grew by 352 bytes versus 0.1.103, with static
RAM unchanged at 51,624 bytes. The owner-approved C3 SuperMini WLAN
upload took 42.1 seconds and retained 0.1.103. One active scan per
version found four distinct assigned devices with matching address-set
digests. Login, dashboard, full settings export, 16 assignments and
paired Matter status passed. At 40 seconds uptime the bridge reported
four reachable devices and zero allocation failures. No switching,
forced passive retry or physical testing on other chips took place.

## Local dashboard transfer trial (0.1.103)

During Local Mode on C3 SuperMini 0.1.102 the USB trace showed an
incomplete dashboard response with zero allocation failures and at least
49,140 bytes of contiguous DMA memory sampled. The following response
completed all 30,509 bytes in 502 ms and compact status succeeded.
Uptime continued increasing. The original trace lacked the socket error
and deadline reason, so the cause remains unconfirmed.

Only full dashboard responses on the local AP have a longer retry window.
A simulated three-second pause succeeds under the new limits. Tests cover
five seconds without progress, ten seconds total, immediate peer closure,
a permanent socket error and a disconnected socket pair. The earlier
deadlines still apply to the API, setup and home network.

The C3 SuperMini package passed replay and layout checks with 119,920
bytes free per slot. The approved WLAN transfer took 44.5 seconds and
retained 0.1.102. Login and configuration export matched. Five repeated
home-network GETs and subsequent status requests passed on both versions.
Some 0.1.103 responses took over nine seconds to return headers. All
five status samples showed four reachable stations among 16, paired
Matter and no reported allocation failures. The device stayed on home
Wi-Fi during the automated checks. The owner subsequently confirmed
that the Local Mode dashboard, Wi-Fi scan and reconnection worked on
the C3 SuperMini running 0.1.103. The original interruption did not
recur during that retest. Its cause remains unconfirmed.

## Rust OTA receiver and setup trials (0.1.101–0.1.102)

The approved 0.1.101 C3 SuperMini update isolated the version change.
The Rust receiver on 0.1.100 accepted 1,907,008 package bytes in 42.1 s.
The inactive slot reported 0.1.100. Password login, exact dashboard,
unchanged settings export, restore validation without applying it,
16 assignments, four reachable stations and paired Matter passed.
After 25 seconds the minimum loop and BLE stack reserves were 9,880
and 3,336 bytes. The sample reported zero failed allocations.

0.1.102 removes WiFiManager and Arduino WebServer. The Rust HTTP
receiver handles setup and normal requests with separate boot-time
route sets. Rust validates form fields and decides the next action
for connection, retry, save and timeout. The C++ adapter owns the
Wi-Fi driver, captive DNS, HTML, scanning and persistence.

| Profile | App bytes | Slot free | Flash saved vs 0.1.100 | Static RAM | Static RAM saved |
| --- | ---: | ---: | ---: | ---: | ---: |
| Classic ESP32 | 1,850,960 | 115,120 | 53,280 | 64,100 | 1,056 |
| C3 SuperMini | 1,845,824 | 120,256 | 61,120 | 51,624 | 1,072 |
| S3 SuperMini | 1,790,496 | 175,584 | 54,272 | 60,172 | 1,088 |
| C6 SuperMini | 1,874,832 | 91,248 | 57,984 | 52,996 | 1,072 |

All four packages passed ELF, socket, OTA replay, checksum and layout
checks. The complete native suite, ten Rust tests and 29 Python tests
passed with isolated trial artifacts. Chromium passed synthetic EN/DE
portal checks at 320, 390 and 1280 px on retry after a screenshot error.
The real setup AP, captive redirect, credential changes, Local Mode and
fallback after a failed home connection still require hardware tests.

The approved C3 SuperMini 0.1.102 OTA took 38.6 seconds. The previous
slot reported 0.1.101. Home Wi-Fi reconnected and the same login, export,
backup dry run and dashboard checks passed. All 16 assignments persisted,
four were reachable at 14 seconds and Matter remained ready and paired.
No controller commands or manual network changes were made.

Six status reads three seconds apart on each version reported median
free heap of 29,584 bytes on 0.1.101 and 28,608 bytes on 0.1.102.
The corresponding median largest DMA blocks were 14,324 and 18,420
bytes. Neither interval showed allocation failures. Different uptimes
and BLE activity limit comparisons. Static RAM savings do not establish
a runtime heap gain.

## Isolated storage, OTA and dashboard trial (0.1.100)

The Rust NVS adapter preserves the typed U8, U16, U32 and string records
used by the application and endpoint registry. The original factory-reset
sequence, station configuration writer with phase diagnostics, and Matter
fabric blob operations continue to use ESP-IDF directly. The OTA receiver
uses sequential ESP-IDF writes on every target. Boot selection still
requires a complete authenticated request, package checks and SDK image
validation. Setup remains on WiFiManager with its updater disabled.

The dashboard accepts one HTTP/1.x request per socket. Rust parses the
request and selected headers, controls GET and POST framing and streams
the body in fragments of up to 512 bytes. C++ owns TCP, route bindings,
authorization, response headers, BLE scheduling and the Matter pump.
Header sections are limited to 8192 bytes and lines to 1023 bytes.
Ordinary bodies are limited to 8192 bytes. Firmware uploads need a
Content-Length and either the C3 raw format or a single multipart
firmware field. Chunked request encoding is rejected.

Host tests cover typed reads, failed writes and commits, HTTP framing,
credential clearing between connections, both upload formats, short
reads, invalid delimiters and truncation. The native socket test also
accepts a package path to compare each received file byte for byte.

| Profile | App bytes | Free per slot | Static RAM bytes |
| --- | ---: | ---: | ---: |
| Classic ESP32 | 1,904,240 | 61,840 | 65,156 |
| C3 SuperMini | 1,906,944 | 59,136 | 52,696 |
| S3 SuperMini | 1,844,768 | 121,312 | 61,260 |
| C6 SuperMini | 1,932,816 | 33,264 | 54,068 |

All four packages passed checksum, pre-app layout, linked symbol,
socket and OTA replay checks. The eight Rust release tests and integrated
host tests passed. The root artifact tests initially picked up stale
0.1.75 packages. All 29 Python tests passed in isolated staging with
the trial version expectation and a two-profile local Pages assembly.

The first C3 SuperMini upload disconnected after at least 1,573,120
bytes. The running 0.1.99 retained its uptime and configuration. A retry
at 5 ms per 256 bytes succeeded in 39.7 seconds. After OTA and again
after one unchanged save, the dashboard matched the build, password login
worked, the exported settings digest matched and import validation passed
without applying a backup. The previous slot reported 0.1.99. Four stations
were reachable by 14.6 and 13.6 seconds uptime respectively. Matter was
ready and paired. At 27.9 seconds after the save, stack minima were
9,880 and 3,464 bytes and allocation failure and BLE refusal counts were
zero. These are short samples. No physical commands, remembered-session
test or second OTA through the new receiver were performed. Other boards
still require hardware verification.

## Rust migration boundaries and C3 verification (0.1.99)

The local trial covers the following portions of steps 12 through 18.

| Area | Rust now handles | Remaining adapter and hardware work |
| --- | --- | --- |
| Backup | Complete JSON output and local ID matching by MAC, BSID and unassigned name | ArduinoJson input, confirmation, registry and NVS commit |
| Web login | Username validation, cookie scanning, session expiry and attempt limit | Password hashing, comparison, token storage, cookies and revocation |
| Wi-Fi | Stored mode decoding and precedence of one-shot setup over local and home | WiFiManager, credentials, AP, STA and event callbacks |
| OTA | Package header, image signature bytes, chip and flash checks, slot version syntax | Digest, SDK image verification, board marker matching, partition writes and boot selection |
| HTTP | Bounded response write loop, deadlines, retry and disconnect decisions | WebServer request parsing, routes, sockets, DMA guard and Matter pump |
| BLE | V1 command bytes and echo decoding, V2 measured power and target confirmation | NimBLE scan, connection, GATT, worker and scheduling |
| Arduino removal | The new runtime logic uses core and builds independently on the host | The actual application still requires Arduino and its libraries |

Run `bash test/check_rs_config.sh` for the integrated host suites. Tests
include rollover of the login limit and session TTL, multiple cookies,
backup identity and rendering, failed writes, mode precedence and
OTA target mismatches including both S3 flash sizes. Eight Rust release
tests passed. All four packages passed native and Rust-backed
OTA replay with SHA-256, corruption and truncation checks.

| Target | App bytes | Free per slot | Static RAM bytes |
| --- | ---: | ---: | ---: |
| ESP32 | 1,903,152 | 62,928 | 64,708 |
| C3 SuperMini | 1,906,064 | 60,016 | 52,264 |
| S3 SuperMini | 1,843,040 | 123,040 | 60,812 |
| C6 SuperMini | 1,930,656 | 35,424 | 53,612 |

The approved C3 SuperMini WLAN upload from 0.1.98 took 54.4 seconds.
The inactive slot identified 0.1.98. Login, dashboard and configuration
matched. The backup passed import validation with confirm=false and the
subsequent export matched. At 25.1 seconds uptime all 16 entries were
present, four stations were reachable and Matter reported ready and
paired. There were zero reported allocation failures in the short check.
A follow-up at 171 seconds confirmed the same status, dashboard
and configuration with zero failed allocations.
No live restore, credential changes, controller commands, physical GPIO,
mode change or second OTA using the new receiver was performed.

Before removing Arduino, a separate ESP-IDF boot target must supply the
entry point, task and watchdog setup, USB serial and board initialization.
The current build still stages NimBLE-Arduino and WiFiManager and uses
Arduino WebServer, Preferences and Update. Retain the current image until
the replacement boots and verifies both OTA directions, setup and recovery,
BLE control and existing Matter fabrics on hardware.

## GPIO and Remote Mode trial (0.1.98)

Rust parses button actions, validates bindings against board-specific
pin masks, debounces normal inputs and interprets wake gestures. C++
still samples pins, sets up wake sources, handles deep sleep, dispatches
BLE commands and persists settings. The native reference remains available
without LH_RUST_CONFIG.

Run `bash test/check_rs_config.sh` to compare 40,000 binding combinations
and 40,960 five-sample sequences per pin policy. All eleven variants
matched the C++ reference, including counter rollover. The GPIO tests
also check startup holds, bounce, aborted chords and five-second exit.
Eight Rust release tests passed. These simulations do not verify electrical
behavior, hardware wake sources or physical button commands.

The C3 and C6 SuperMini packages grew 256 and 320 bytes respectively
with unchanged static RAM. The first C3 WLAN upload disconnected.
The approved retry at 7 ms per 256 bytes took 54.5 s and retained
0.1.97. Login, dashboard and the full parsed backup including buttons
matched. At 13.3 s uptime four of 16 stations were reachable and Matter
was ready and paired. No station was switched or Remote Mode activated.

## Station persistence and save responses (0.1.97)

Rust serializes the standard station record, save response and station
arrays appended to bundled settings. C++ retains the bundled header,
endpoint registry, buffer allocation, NVS writes and commit. Run
`bash test/check_rs_config.sh` to compare all 68 records (0–16 entries
in four modes), count and output lengths, and exercise short writes.
These checks and eight Rust tests passed. C3 and C6 SuperMini packages
have 61,600 and 37,200 free bytes per slot, respectively. Relative to
0.1.96 the C3 app size was unchanged and C6 grew 32 bytes. Static RAM
was unchanged on both.

The approved C3 WLAN upload took 45.1 s and retained 0.1.96. One
2,312-byte allocation failure was observed before the save. The single
approved unchanged save returned all 16 submitted rows and restarted
the bridge. The full parsed backup matched the pre-update snapshot
before and after that save. Login and dashboard checks passed after
both restarts. At 13.4 s after the second restart four stations were
reachable, Matter was ready and paired and allocation failures were
zero. No controller commands or C6 hardware tests were performed.

## Station fields and duplicates (0.1.96)

Rust fills staged station records and checks input IDs, persistent IDs,
normalized MACs, V1 BSIDs and names in the prior order. C++ decodes
ArduinoJson types and retains storage and endpoint ownership. The native
and Rust routes agreed across 1,920 combinations of stored fields,
validation failures and counters. Eight Rust tests passed. Both SuperMini
packages grew by 384 bytes, leaving 61,600 bytes per C3 slot and 37,232
per C6 slot. Static RAM was unchanged.

The approved C3 OTA took 48.2 s and retained 0.1.95. Login, configuration
digest and dashboard bytes matched. At 13.5 s uptime the bridge reported
16 entries, four reachable, paired Matter and one failed 2,312-byte
allocation. Before OTA, 0.1.95 had recorded 38 failed allocations over
36.8 hours. These samples do not establish a change in failure rate.
No live station edits, controller commands or C6 hardware tests ran.

## Station slot and identity allocation (0.1.95)

Rust reserves retained slots and selects the lowest free slot using a
16-bit mask. It validates persistent IDs, skips retired group ID 5 and
advances the staging counter during creation and restore. C++ retains
JSON decoding, lookup of existing identities, duplicate checks, endpoint
registration and persistence. The native C++ implementation remains
available without LH_RUST_CONFIG.

The host suite covered all 65,536 occupancy masks, 300 counter and
identity combinations, legacy restore and endpoint regression cases.
Eight Rust tests and both SuperMini package checks passed. C3 gained
144 app bytes (61,984 free) and C6 gained 176 (37,616 free) relative
to 0.1.94. Static RAM was unchanged. The smaller local occupancy mask
does not establish a reduction in peak stack use.

The approved C3 upload disconnected at 8 ms per 256-byte block. A retry
at 5 ms succeeded in 39.4 s, retaining 0.1.94. Password login, dashboard
bytes and the assignment digest matched. At 12.1 s uptime the bridge
reported 16 entries, four reachable and Matter ready and paired.
No live assignment edits, controller commands or C6 hardware tests ran.

## Power parser size trial (0.1.94)

The ArduinoJson fallback now takes the existing String by reference.
The Rust parser bounds decimal accumulation and checks the closing quote
at the exact string boundary. Previously a raw tab, LF or CR before the
quote could be skipped, allowing malformed group requests. Native tests
reject all three cases without queueing, plus an 8,160-digit station ID.
In 30,687 host comparisons against 0.1.93, 12 malformed inputs took the
compatibility path instead of returning a field error directly. A separate
group request with a trailing raw tab was accepted by the old Rust parser
and rejected by the new integrated route. Eight Rust tests passed.

Both SuperMini packages passed. C3 saved 1,504 bytes (62,128 free per
slot) and C6 saved 1,408 (37,792 free) relative to 0.1.93. Static RAM
remained 52,272 and 53,620 bytes respectively.

The approved C3 upload disconnected with 512-byte writes. The retry
with 256-byte writes at 8 ms intervals succeeded in 61.9 s. The previous
slot reported 0.1.93. Login, dashboard, configuration and both HTTP 400
responses matched. At 27.9 s uptime four of 16 entries were reachable,
Matter reported ready and paired and allocation failures were zero.
No actual switching, controller command or C6 hardware test was performed.

## Rust power request parsing (0.1.93)

Rust reads ordinary dashboard power requests directly from the HTTP body.
Extended objects, escaped strings and unsupported value types can still
enter ArduinoJson. The direct path rejects duplicate command fields and
trailing data. The adapter rejects raw NUL and the fallback rejects the
literal backslash-u0000 sequence. The fallback retains ArduinoJson's
other parsing rules. No other request parser changed.

Native tests cover both key orders, group and single-station plans,
oversize requests, malformed input, the compatibility path and the
existing 144 state/station combinations. Eight Rust tests passed.
Compared with 0.1.92 the C3 SuperMini app grew 2,656 bytes (60,624 free)
and C6 SuperMini grew 2,544 bytes (36,384 free). Static RAM was unchanged
at 52,272 and 53,620 bytes respectively. Neither number measures peak
stack use. Both packages passed local verification.

The approved C3 SuperMini WLAN upload took 54 s and retained 0.1.92.
Login, dashboard bytes and the configuration digest matched. Four of
16 entries were reachable by 12.1 s uptime. Invalid state and station 17
returned the expected HTTP 400 bodies and lengths. At 28.8 s uptime
Matter was ready and paired, with zero allocation failures and BLE
memory refusals. No physical switching or C6 hardware test was performed.

## Rust API replies (0.1.92)

The shared error and simple acceptance paths serialize into a 128-byte
buffer before committing the response. Larger replies use HTTP 500 and
OUT_OF_MEMORY. Native tests compare ArduinoJson escaping, exact fit,
overflow and a short socket write. Eight Rust tests passed. Both SuperMini
packages grew by 384 bytes with unchanged static RAM, leaving 63,280
bytes per C3 slot and 38,928 per C6 slot.

The approved C3 OTA took 53.7 s and retained 0.1.91. Login, dashboard and
configuration matched. The device returned the expected HTTP 400 bodies
for invalid state and station 17 and HTTP 202 for refresh. Lengths were
25, 27 and 17 bytes respectively with no-store and UTF-8 JSON headers.
At 29.3 s uptime all 16 entries persisted, four stations were reachable,
Matter reported ready and paired and allocation failures were zero.
No switching, commissioning, long-term or C6 hardware test was performed.

## Rust command planning trial (0.1.91)

Run `bash test/check_rs_config.sh` to compare power parsing, scan scheduling
and refresh flags against the previous behavior. The native tests exercise
all 65,536 station occupancy masks and all 16 scan flag combinations.
Only the explicit string `all` selects a group. Invalid power requests must
fail before queueing. The C++ adapter retains authentication, JSON parsing,
locking, BLE dispatch and response delivery.

Eight Rust release tests and both SuperMini package checks passed.
Compared with the local status API build without timing probes, app and
static RAM sizes stayed unchanged.

| SuperMini | App bytes | Free per slot | Static RAM bytes |
| --- | ---: | ---: | ---: |
| C3 | 1,902,416 | 63,664 | 52,272 |
| C6 | 1,926,768 | 39,312 | 53,620 |

The approved C3 WLAN upload took 53.4 s and retained 0.1.89 in the other
slot. Password login, dashboard bytes and the configuration digest matched.
All 16 entries persisted. Four stations were reachable at 15.8 s uptime.
Invalid state and station 17 returned HTTP 400 with the expected errors.
Refresh and scan each returned HTTP 202. The scan completed with four
discoveries. At 50.9 s uptime four stations were reachable, Matter was
ready and paired, and allocation failures and BLE memory refusals were
zero. Loop and BLE stack minima were 9,468 and 3,384 bytes. This short
check does not establish long-term HTTP reliability. Physical switching,
controller operation and C6 hardware validation remain open.

## GET /api/status Rust trial

The isolated C3 SuperMini 0.1.90 trial allowed one early 12 ms pause
per large paced status write below 4,608 DMA bytes, at most four per
response. The 2,048-byte guard stayed active. Native timing, deadline
and sanitizer checks passed. The first WLAN upload disconnected. A
retry at 14 ms per 512 bytes succeeded in 53.6 s. Both 43-request
runs retained four reachable stations and paired Matter. From 0.1.89
to 0.1.90 the 21 full responses went from 282 to 637 ms median and
6 to 11 gaps over 175 ms. The latter run had 54 early waits and 183
guard waits in traced chunks versus 116 guard waits previously. Failed
2,312-byte attempts rose from 12 to 83, loop minimum fell from 7,016 to
2,584 bytes. Compact responses also slowed despite no direct early waits.
The comparison does not isolate radio conditions. Do not adopt this trial.

The approved slot switch back to 0.1.89 preserved login, configuration
digest and dashboard. One compact response ended after 2,816 of 4,551
bytes. Three subsequent reads returned all 16 entries, four reachable
and ready, paired Matter. The final sample had 23 allocation failures.

The 0.1.88 client TCP follow-up saw a 296 ms gap after 6,144 bytes
without out-of-order TCP segments. The owner-approved isolated 0.1.89
C3 SuperMini WLAN OTA took 30.7 s and retained 0.1.88. Password login,
dashboard and configuration digest matched. The diagnostic added 96
bytes static RAM. Compact authenticated memory responses carried timing
data from the preceding full response in headers. The production tree
does not include these probes.

All 43 requests at three-second intervals passed with 16 entries,
four reachable and paired Matter. Of 21 full responses, four paused
296–298 ms before chunk nine. At that chunk the largest contiguous DMA
block fell to 980–1,332 bytes. The 2,048-byte guard deferred each write
23 times with 12 ms pauses. The write phase took 283–286 ms including
these waits. No send errors or partial writes occurred there. Initial
Matter polling took 1–2 ms. In all four cases one 2,312-byte allocation
failure was counted before chunk seven. The cause of the memory pressure
is unresolved. One more stall before chunk eight had the same guard
pattern. A sixth before chunk twelve lay outside the four traced chunks.
The run ended with 12 failed 2,312-byte attempts and six DMA failures.
Do not infer a fixed chunk boundary or lower the guard from these results.

Read-only C3 SuperMini 0.1.88 follow-up. At three-second intervals,
time TCP connect, HTTP headers and body separately. Alternate compact
and detailed authenticated GETs with discovery off. All 42 returned
16 entries and paired, ready Matter. Seven of 20 detailed bodies paused
for 296–302 ms after 6,144 bytes (eight 768-byte chunks). The other
13 detailed bodies took about 180 ms total for the body alone. In the
first series the four stalled transfers each preceded an increase of
one in both the 2,312-byte and during-HTTP failure counters. The second
series included one stall in four detailed requests without diagnostics
and two in four with diagnostics. Its counters span adjacent requests
when memory fields are omitted. No DMA failures or BLE refusals appeared.
Client receive gaps do not identify the allocating task or distinguish
device-side retries from TCP loss. Next compare send timing, short
writes, retry reasons and DMA guard waits around chunks eight and nine.

The local builds retain the comparison version label. The production
handler was exercised with deterministic host doubles for HTTP, board
state and counters. All 81 combinations per target (C3 and C6) matched
the preceding row-only handler byte for byte. The host test also checks
authentication gating, response length, cache policy, optional diagnostics
and connection close on write failure. The 64-bit host snapshot needs
2,048 bytes due to pointer alignment. C3 retains its 1,920-byte bound.

Both packages passed checksum, ELF symbol, pre-app segment, USB/OTA
payload and receiver checks. Eight Rust tests passed. Compared with
the row-only builds, the C3 SuperMini app shrank by 848 bytes to
1,902,416. The C6 SuperMini app grew by 992 bytes to 1,926,768.
Static RAM stayed at 52,272 and 53,620 bytes respectively. The C3
handler prologue reserved 3,456 bytes instead of 4,208. The C6 local
frame decreased from 1,504 to 864 bytes with the same register helper.
These differences exclude nested calls. Measure the stack low-water
mark on hardware before inferring runtime headroom.

The owner-approved C3 SuperMini 0.1.88 WLAN OTA took 34 s, preserving
0.1.87 as the previous slot. The versioned app leaves 63,648 bytes.
Password login, dashboard bytes and the configuration digest matched.
Compare the 13-request runs at 17–53 s uptime on both versions. From
0.1.87 to 0.1.88 the loop minimum rose from 8,548 to 9,464 bytes and
worker minimum from 3,384 to 3,464. Median compact/full HTTP times
went from 310/252.5 to 367/437 ms. The latter run had one failed
2,312-byte allocation. A separate 0.1.87 run at 634–670 s uptime
had five such failures and a 7,016-byte loop minimum. All requests
returned 16 entries, four reachable stations and ready, paired Matter.
A second 0.1.88 run at 57–93 s uptime completed all 13 requests
with four reachable stations and paired Matter. Compact/full medians
were 363/567 ms, loop minimum fell to 7,016 bytes and nine more
2,312-byte allocations failed. No DMA failures or BLE refusals were
reported. Investigate latency before adoption.

## Rust status row trial

Compare against the configuration-only builds with the same version
label and mDNS settings. C3 SuperMini grew from 1,902,032 to 1,903,264
app bytes and C6 SuperMini from 1,924,352 to 1,925,776. Static RAM
remained 52,272 and 53,620 bytes respectively. Both linked the two
Rust status entry points, matched pre-app segments and passed checksums,
USB/OTA equality and receiver replay.

Run `bash test/check_rs_config.sh` to compare 144 responses with the
ArduinoJson reference at 1, 256 and 768-byte chunk sizes. Include V1
BSIDs, V2 state labels, pending requests, empty/sparse/full snapshots,
discovery, escaped strings, signed limits and timer wrap. All matched.
360 short writes stopped at the failing call. The native C++ vector
harness passed ASan/UBSan with a normal Rust archive. Eight Rust tests
passed. This does not measure stack use across the Rust-to-C++ write
callback when a real socket stalls and the Matter runtime runs.

The isolated C3 SuperMini 0.1.87 package passed the same checks with
1,903,264 app bytes. The device baseline on 0.1.86 used 13 authenticated
status requests three seconds apart, alternating compact and detailed
responses starting with compact, with discovery omitted. All 16 entries,
four reachable stations and paired Matter persisted throughout. At 543–579
seconds uptime the loop stack low-water mark fell from 6,968 to 6,276
bytes. Worker minimum was 3,336 bytes. Allocation and BLE refusal counters
remained zero. Stack low-water marks include activity since boot.

The owner-approved 0.1.87 C3 SuperMini WLAN OTA succeeded in 31.5 s
and retained 0.1.86 in the previous slot. Password login, dashboard
bytes and configuration digest matched. Four stations were reachable
at 15.845 s uptime. The same 13 requests at 17–53 s uptime returned
matching station keys and 16 entries, four reachable and Matter paired
and ready throughout. Loop and worker minima were 8,548 and 3,384 bytes.
Allocation and BLE refusal counters stayed zero. Median compact/full
latency was 310/252.5 ms versus 358/274 ms on 0.1.86. Different uptimes
and short samples preclude attributing the differences to Rust alone.

## Rust configuration trial after 0.1.85

The local trial retains the 0.1.85 label. Compare against the same source
with unified mDNS and C++ validators. The C6 SuperMini app stayed at
1,924,352 bytes and static RAM at 53,620 bytes. The C3 SuperMini app went
from 1,902,096 to 1,902,032 bytes with static RAM unchanged at 52,272.
Both ELFs contain all five Rust validators. Pre-app segments matched and
checksums, USB/OTA payload equality and OTA receiver replay passed.

Run `bash test/check_rs_config.sh` with the ESP Rust toolchain installed.
Compare hostname, room and station labels, MAC normalization and V1 BSID
parsing against C++ on byte pairs, boundary lengths, byte substitutions
and UTF-8 cases. Check successful MAC output including in-place conversion,
and BSID output on success and failure. Invalid MAC output is unspecified.
The comparison, four native integration suites and eight Rust tests passed.

The isolated C3 SuperMini 0.1.86 WLAN update from 0.1.84 passed. The
1,902,032-byte app leaves 64,048 bytes per slot. Password login, exact
dashboard and the digest of station fields, hostname and room matched.
At 9.8 seconds uptime four stations were reachable and Matter reported
ready and paired. Remembered login and controller commands remain untested.

C6 hardware pending. Before release, use a distinct trial version and obtain
approval for a C6 WLAN OTA. Verify saved Wi-Fi, remembered browser session,
password login, station identities and control via the existing Matter
fabric. Avoid rewriting the configuration during the persistence check.

## C3 mDNS hardware checklist after 0.1.85

The 0.1.84 home-network check covered running Matter only. The 0.1.85
release source still uses Espressif recovery on C3. Record board, build,
uptime, network mode and Matter error for each run. Obtain approval before
device changes. Preserve the saved network, credentials and pairing.

- [ ] Local Mode. Join the bridge AP. Check HTTP by IP at 192.168.4.1,
  then query the current hostname via multicast DNS on the AP interface.
  Expect that address, an HTTP service on port 80 and a usable dashboard
  via the real .local URL. Repeat after reconnecting.
- [ ] Matter startup failure. Use a separate diagnostic build that fails
  after opening Matter sockets. Confirm the startup error, then check
  HTTP by LAN IP and hostname. Verify that recovery advertises _http._tcp
  without any Matter services. Restore normal startup and verify the
  saved pairing and operational Matter discovery.

If HTTP by IP works, compare direct multicast responses on the active
interface with the client resolver. A valid reply with a failed browser
lookup suggests a client or network issue. If there is no reply, inspect
socket cleanup, multicast membership and the largest free heap block
around recovery startup (3,040 bytes requested in the C3 trial).
Do not count a forced DNS override as a successful hostname test.

## LH-Bridge 0.1.52: dashboard, group commands and WebFlasher

The owner-authorized WLAN OTA installed 0.1.52 on the C3 SuperMini
from the local 0.1.51 trial in one upload. The app used 1,947,360 bytes
of each 1,966,080-byte slot. The partition table, bootloader and
boot-app0 matched the previous trial. All 16 station assignments and the
Matter fabric persisted, and all four real stations reported reachable
after startup. The full dashboard and compact status request succeeded.
Live Chromium at 390 px verified the ➜ sign-in button, arrowless
language picker, hover treatment and board/version footer.

Local scheduler, configuration, status and Matter tests passed.
Simulated account, dashboard, GPIO and device-maintenance browser tests
passed. The WebFlasher checks covered six board profiles, consent, both
languages and the layout at 1040, 390 and 320 px.

GitHub Actions run 46620704949 deployed commit `f9f57af` to the root
WebFlasher. All six public manifests, chip headers, partition tables,
USB segments, OTA payloads, checksums and source ZIPs passed verification.
Live Chromium in English and German verified the version badge, C3 download
link, consent gate and trademark notice at 1040, 390 and 320 px. The C3 OTA
used a local build from the release source. The public packages were built
on the GitHub runner.

## LH-Bridge 0.1.46: BLE scheduling and configuration diagnostics

A due measurement gains priority as its age approaches the 60-second
limit. Failed read retries return to the worker queue between attempts.
The native core test simulates four real stations and twelve absent
peers for five minutes and checks that all stations are serviced and
real readings stay fresh. It also covers generation and timer wrap,
command verification priority, and quiet-mode scheduling.

Failed configuration writes now log their NVS stage, ESP-IDF error
code and value length. The station and endpoint payloads stay private.
All six local builds passed package validation and matched 0.1.45's
bootloader, partition table and boot-app0 per board. Native regression
checks, 28 Python checks and the browser suite passed. The owner's
C3 still reported 0.1.45 after local validation.

The subsequent owner-authorized C3 SuperMini WLAN OTA from 0.1.45
installed 0.1.46 on the first upload. The bridge retained all 16
assignments and the same Matter pairing. A complete dashboard GET
passed after startup and again after the test. For the four real
stations, the first gaps between successful BLE reads were 31.4–32.3
seconds, versus 88–90 on 0.1.45. The largest observed gap was 36.3
seconds. All 28 full or compact status samples returned HTTP 200 and
showed all four real stations reachable. All twelve test addresses
logged both expected BLE timeout attempts within four minutes of
boot. The smallest sampled largest free DMA block was 3,316 bytes.
No unexpected restart appeared in the captured log. The test did not
attempt configuration saves or verify long-run stability.

GitHub Actions run 46266687533 published commit eab399e. All six live
board manifests, chips, partition tables, USB parts, OTA payloads,
checksums and source ZIPs passed. The public WebFlasher passed English
and German board selection and consent checks at 1040, 390 and 320 px.

### Dashboard inactivity on the physical C3

With 16 configured addresses on 0.1.46, the live dashboard received all
72 expected status replies during three minutes without interaction.
Chromium kept the page visible in this environment. A separate debugger
pause stopped polling for 75 seconds. The first status response after
resume returned HTTP 200 in 336 ms, with all four real stations reachable
and no warning. The USB log showed continued BLE reads and no restart.

In a controlled browser-only test, one status request was aborted with a
connection reset. The dashboard displayed “The Bridge could not be
reached.” The next live status reply returned HTTP 200 and the online
indicator recovered, but the warning remained visible. The actual
inactivity run did not reproduce an unsolicited request failure.

## LH-Bridge 0.1.45: smaller firmware images

The release builder stages the pinned WiFiManager library and omits the
two upload registrations already blocked by the bridge during setup. The
final ELF check requires the Wi-Fi setup handlers and the normal OTA
writer and rejects WiFiManager upload handlers. Shipping packages retain
the existing USB layout and both OTA app slots.

All six local packages passed the ELF, partition, app slot, USB segment,
OTA payload and checksum checks. The bootloader, partition table and
boot-app0 match the 0.1.44 package byte for byte for every board.

| Profile | 0.1.45 app bytes | Bytes saved from 0.1.44 |
| --- | ---: | ---: |
| Classic ESP32 | 1,961,696 | 2,832 |
| WeAct C3 and C3 SuperMini | 1,945,040 | 5,520 |
| XIAO C3 | 1,927,008 | 5,520 |
| S3 SuperMini | 1,887,952 | 2,704 |
| XIAO S3 | 1,868,592 | 2,608 |

The native OTA and HTTP tests passed, including the 16-station status
response. GitHub Actions run 46150204353 published commit 4211b0b,
including successful host Rust tests in debug and release profiles.
All six live manifests, chip and USB layouts, partition tables,
checksums, OTA payloads and source ZIPs were verified. The published
app sizes are 1,961,456 bytes for classic ESP32, 1,944,880 for WeAct C3
and C3 SuperMini, 1,926,864 for XIAO C3, 1,887,728 for S3 SuperMini,
and 1,868,368 for XIAO S3. Live EN/DE selection and consent passed at
1040, 390 and 320 px. No device was updated in this release check.

### C3 test with fictional Bluetooth addresses

On November 29 the owner's physical C3 SuperMini reported 0.1.45,
four reachable stations, twelve unassigned rows and a paired Matter
fabric. Two approved saves with twelve fictional static random Bluetooth
addresses were rejected during persistence. The second response exposed
HTTP 503 `SAVE_FAILED`. The firmware reaches this error when the
`stations` NVS write returns fewer bytes than requested. The exact NVS
error is unavailable in this firmware. The dashboard still replied and
all four existing assignments and uptime were verified afterward.

Saving one test address in row 5 succeeded. The expected software reset
appeared on USB, and the test address persisted. All four real stations
were read again, and the Matter fabric was retained. Both initial BLE
attempts for the fictional address timed out with code 13. All seven
post-restart status requests completed. The approved follow-up save
for rows 6–16 again returned HTTP 503 `SAVE_FAILED`, without a restart.
The four real assignments and row 5 remained saved, and rows 6–16
remained empty. The C3 still served a complete dashboard over HTTP.

In the follow-up, the C3 had 16 rows with nine addresses assigned at
baseline. The owner approved removing rows 5–16 and recreating them.
The first save left only the four verified original assignments. After
the restart, the second save submitted all twelve new rows with unique
fictional addresses already filled. Both saves returned HTTP 200. After
the second software restart the C3 reported 16 saved addresses, the
same four original assignments and the same Matter pairing.

All 24 status requests passed during about two minutes of observation,
and a full dashboard GET passed afterward. The USB log recorded BLE
connection timeout code 13 for every test address. While the single
worker processed those timeouts, the first two successful reads for
each real station were 88–90 seconds apart. The four measurements
expired and the stations briefly appeared unavailable before successful
reads restored reachability. The smallest sampled largest free DMA
block was 1,076 bytes. The twelve test addresses remain configured.

### Local flash-size trial on 0.1.44

Both variants used the unchanged 0.1.44 project sources. For the trial
only, a separate copy of WiFiManager 2.0.17 omitted registration of its
two built-in upload routes, which the bridge already denies. Application
size fell from 1,964,528 to 1,961,696 bytes on classic ESP32 and from
1,950,560 to 1,945,056 bytes on C3 SuperMini. The final ELFs retained
Wi-Fi setup handlers and the regular OTA writer for each target, and
contained none of the three WiFiManager upload handlers. The C3 also
lost Arduino Update's flash-buffer writer. The USB bootloader, partition
table and boot-app0 bytes matched within each pair. Native OTA/HTTP
checks and simulated portal and dashboard OTA flows passed. The trial
did not alter the production build, public release or device.

## LH-Bridge 0.1.44: smaller normal dashboard status responses

The owner reported losing the dashboard after trying to remove entries
5 through 16. Live 0.1.43 served the complete HTML twice, then an
authenticated status reply timed out while BLE reads continued. The
largest free internal DMA block measured 1,652 bytes. An owner-approved
USB restart restored HTTP. An authenticated check still found all 16
saved entries, including the four assigned and reachable stations.
With the owner's approval, the four assigned rows were verified as
IDs 1–4 and rows 5–16 were verified to have empty Bluetooth addresses.
The API accepted saving the four original rows. A later authenticated
check verified a new uptime, four reachable stations with their
original fields and the retained Matter pairing on 0.1.43.

The new dashboard requests `details=0` outside Debug mode. With 16
synthetic entries, the compact response saves over 3,000 wire bytes and
retains control state, names, assignments and error text. Debug mode and
existing API callers get all fields. C3 responses are paced between
status blocks with the existing DMA guard. All six release packages fit
their existing slots, and native tests verify the compact and full
status shapes. A later read-only check of the owner's 0.1.43 C3 found
about 91 hours of uptime, four saved and reachable stations, and an
active Matter pairing. The owner-authorized OTA to 0.1.44 succeeded in
one upload. The USB log showed the new firmware, the existing Wi-Fi
buffer limits, and a complete dashboard transfer. The same four
stations and Matter pairing were retained. Eight live compact status
replies were 1,586 bytes each; the full reply was 2,736 bytes and included
diagnostics.

On November 28, the owner approved adding unassigned entries 5–16
for a physical comparison. The configuration reply completed and the
intended software reboot preserved the original four assignments and
the Matter fabric. Twelve sequential compact requests and eight
sequential full requests passed with 16 saved rows. Steady response
sizes were about 4,190 and 8,702 bytes. A live browser rendered all 16
cards in normal, setup and Debug views and after a reload. A 35-second
two-tab test delivered 14 normal and 15 Debug status replies, with the
public login API still returning HTTP 200. The smallest sampled largest
free internal DMA block was 2,548 bytes after the reboot. Allocations
still occasionally failed, but this trial did not reproduce the earlier
HTTP loss. Entries 5–16 remain unassigned. Sixteen physical BLE devices
and extended uptime are unverified.

## LH-Bridge 0.1.43: smaller station status snapshots

The owner reported that the dashboard fails with 16 saved entries.
The C3 initially timed out and its USB port was unavailable. One
authenticated 0.1.42 request later returned all 16 entries, including
four assigned and reachable stations, in 8,711 bytes.
The status snapshot now copies only the actual station error text in
the same allocation as its station record. The C3 compiler reports a
116-byte fixed record. With 16 entries and empty error strings, the
station allocations total 1,872 bytes instead of 3,392, excluding
allocator and transport overhead. Full error text and the status API
fields are preserved. Native tests cover 16 entries, error ownership,
allocation failure cleanup and repeat serialization.

The owner-approved WLAN upload from 0.1.42 aborted after more than 1.3 MB.
The approved USB fallback verified all four parts and booted 0.1.43.
A repeated 16-entry status test timed out reading a response body; the
public login endpoint then also timed out. The largest free DMA block
was 2,036 bytes while BLE reads continued and the BLE stack still had
3,784 bytes of headroom. The approved recovery restart restored HTTP.
A single authenticated status reply then returned 8,700 bytes with all
16 entries, the four assigned stations reachable and Matter paired.

## LH-Bridge 0.1.42: C3 receive buffer trial

After the successful 0.1.41 OTA test, the owner reported another dashboard
failure. The root and public login API timed out while BLE reads continued.
The largest free DMA block measured 1,460 bytes, and allocations of
2,312 bytes repeatedly failed. This evidence shows persistent heap pressure
but does not identify the individual allocation caller.

The C3 trial reduces the dynamic Wi-Fi RX limit from eight to six, respecting
the static RX and block-ack window floors. TX limits, aggregation, stack
sizes and other board targets retain the prior configuration. This is
intended to limit receive-side peak memory.

The owner-approved restart restored the 0.1.41 dashboard. The subsequent
authorized OTA to 0.1.42 passed in one upload with all four reachable
stations and the Matter pairing retained. Five full dashboard responses
and 20 conditional GETs completed on the physical C3. Seven login probes
over 90 seconds and another full dashboard response also passed. The USB
serial port was unavailable after the update, so post-update DMA
measurements remain pending.

### C3 capacity check with 16 station entries

The C3 compiler reports 212 bytes per temporary station status record
and 72 bytes per discovery record. With discovery excluded, a status
snapshot holds 848 bytes of station records for four entries and
3,392 bytes for 16, before allocator and network overhead. The worker
handles one station at a time, and its scan array is fixed at 16 slots.
Native status serialization and model startup passed with 16 entries.
The bridge was unreachable for a physical 16-entry measurement.

## LH-Bridge 0.1.41: C3 BLE stack trial

The C3 BLE task in Wi-Fi modes reserves 7,168 bytes, down from 8,192.
Remote Mode and other chips retain 8,192 bytes. The foreground task
and Rust arena retain their previous sizes. The diagnostics report both
stack low-water marks and the largest free DMA block.

All six local packages fit the existing slots. The owner-approved OTA
test from 0.1.40 required a separate USB restart for HTTP recovery.
Both binary uploads then lost the WLAN connection, including a paced
retry that sent more than 1 MiB. The device still reported 0.1.40 with
all four stations reachable and its Matter pairing active.

The owner-approved USB fallback verified all four flash parts and booted
0.1.41. The bridge rejoined the home Wi-Fi with the same four reachable
stations and the existing Matter pairing. Normal reads, a discovery scan
and a complete dashboard response passed. The BLE stack watermark was
3,856 bytes during this short test. Reducing the reservation frees 1,024
bytes of internal RAM when this worker is allocated. DMA block size
continues to vary by workload.

A follow-up passive sample after about three minutes of uptime still
showed all four station reads and a reachable dashboard. The foreground
and BLE stack low-water marks were 6,936 and 3,728 bytes. Sampled largest
DMA blocks ranged from 9,716 to 12,276 bytes, while the allocation-failure
counter increased from 6 to 325 during the observation. This run did not
repeat the firmware upload or pairing.

The owner-authorized 0.1.41 to 0.1.41 OTA comparison passed in a single
attempt with the same 512-byte/16 ms sender pacing used for the failed
0.1.40 retry. A new uptime and session verified the reboot, the boot
log confirmed the 7,168-byte BLE stack reservation, and the same four
stations and Matter fabric were present afterward. Immediately before
restart, the foreground and BLE watermarks were 6,936 and 3,728 bytes
and the largest internal DMA block was 9,204 bytes. The older successful
diagnostic 0.1.40 reinstall sampled 2,292 bytes at that point under
different runtime conditions. These are point samples.

## LH-Bridge 0.1.40: on-demand Bluetooth discovery results

The closed station setup panel requests `/api/status?discovery=0` so normal
status polls skip copying and serializing the stored discovery results.
The response still contains current station measurements, scan state and an
empty discovery array. The open panel and existing callers use the full
status response. Opening the panel reads saved results without starting a scan.

All six local packages fit the existing flash slots. On the owner's C3
SuperMini, sustained heap pressure made 0.1.39 unreachable over HTTP while
BLE reads continued. An explicitly approved USB restart restored HTTP.
The owner-authorized raw OTA upload from 0.1.39 to 0.1.40 succeeded in one
attempt. The bridge booted 0.1.40 and reported the retained Matter fabric
and the same four reachable stations.

After a read-only BLE scan, live status measured 3,049 bytes with four
discovery rows and 2,738 bytes with discovery disabled. Both responses
reported the same scan timestamp and station IDs. The mobile browser test
also checks that opening setup requests saved results without starting a scan.

### C3 stack headroom measurement

Six complete passive USB samples on the running 0.1.40 C3 SuperMini
reported a 7,020-byte foreground task watermark and a largest free
internal data block of 7,924 to 8,180 bytes. The allocation failure
counter increased from 179 to 248. All four stations were read, and
the Matter window was closed. The current firmware does not report the
BLE worker watermark or DMA block during ordinary operation.

The isolated C3 diagnostics build adds that data every 15 seconds while
Matter is ready and before reboot after a successful OTA write. It
measures the BLE worker after completed jobs while keeping the same
task stacks, Rust arena and partition layout. The owner-approved USB
installation verified all four writes. A follow-up confirmed the same
four reachable stations, retained Matter pairing and HTTP dashboard
access. After the USB port reappeared, three complete samples covered
background station reads, a read-only Bluetooth scan and a full
24,076-byte dashboard transfer. The minimum foreground and BLE stack
headroom were 10,360 and 4,808 bytes. The largest free DMA blocks measured
10,228 to 14,324 bytes at the sample times. The allocation-failure count
increased from zero to two. The Matter window was closed throughout.
The owner-approved OTA reinstallation of the diagnostic build succeeded in
one binary upload. A new uptime and session verified the reboot, and all
four stations were reachable. At the end of flash validation, immediately
before restart, the foreground and BLE task low-water marks were 6,936
and 4,808 bytes. The largest free internal DMA block sampled at that point
was 2,292 bytes.

After the owner removed the previous Alexa pairing, a fresh commissioning
attempt reached PASE and armed the fail-safe. The foreground watermark was
7,464 bytes, the BLE watermark was 4,804 bytes, and the smallest sampled
DMA block during the still-open window was 2,036 bytes. The app reported
failure with zero retained fabrics at the end of the attempt. Those stack
watermarks cover the failed attempt only.

The next attempt completed PASE and CASE, committed one fabric, closed
the window and disarmed the fail-safe. The owner confirmed all four
stations appeared in Alexa. The foreground stack had 5,228 bytes free
at commissioning completion and reached a 4,716-byte low-water mark
shortly afterward. The BLE worker low-water mark was 4,756 bytes.
The largest free internal DMA block sampled shortly after pairing was
2,036 bytes and later recovered to 9,204 bytes. Stack reservations
were unchanged throughout these measurements.

## LH-Bridge 0.1.39: lower-memory OTA upload

The C3 dashboard sends the existing OTA package directly as a binary body.
The Arduino WebServer reads it in blocks of up to 768 bytes, while the
ESP-IDF OTA API erases and writes the inactive partition sequentially.
This removes the separate Arduino flash-writer sector buffer and avoids
multipart parsing for the dashboard. Existing C3 multipart clients use
the same sequential writer. Classic ESP32 exceeded its app slot with
the new writer, so ESP32 and S3 retain the existing OTA path.
The package format, chip and flash checks, digest,
boot selection and session authorization still apply. Physical OTA testing
is pending.

All six local builds and package checks passed. The browser regression
exercises both supported upload types, checks the raw body against the
original file, and checks reconnect without a second upload.

[Actions run 45424333648](https://github.com/Traumlewis/Lighthouse-Bridge/actions/runs/45424333648)
published 0.1.39. All six live packages passed manifest, chip, partition,
USB, OTA, checksum and ZIP validation. The raw upload capability is present
in all three C3 apps.

The owner-approved USB upgrade from 0.1.38 used the published C3
SuperMini package and verified all four writes without erasing NVS.
The initial USB reset left the device in the bootloader. A bootloader
watchdog reset started 0.1.39, and the authenticated follow-up confirmed
the same four reachable stations and retained Matter pairing.

Five consecutive full dashboard responses each delivered all 24,000
bytes. Their largest free internal blocks at completion were 8,180 to
8,692 bytes. Twenty further conditional GETs returned HTTP 304 without
a body. The serial allocation-failure counter stayed at four across this
short test. The new receiver was subsequently verified on the live OTA
from 0.1.39 to 0.1.40.

## LH-Bridge 0.1.38: dashboard reloads

The 0.1.37 owner log shows full responses of 23,977 bytes and later
responses truncated at 3,840 and 18,544 bytes, even after a USB reset.
Both failures coincided with repeated 1,528-byte allocation failures
and a drop in the largest free internal block to 1,460 bytes.

The static gzip has a build-generated ETag. A matching conditional GET
returns 304 before reserving the BLE worker. Full responses on C3 send
up to 768 bytes per step, with 12 ms pauses and a 2 KiB minimum largest
internal DMA block before each write. The transport still bounds stalled
connections. The inherited path passed repeat-load verification on a
physical C3 with 0.1.39.

[Actions run 45416552562](https://github.com/Traumlewis/Lighthouse-Bridge/actions/runs/45416552562)
published 0.1.38. All six live board manifests, chip and flash geometry,
USB and OTA checksums, partition tables and source ZIPs passed verification.

Two authenticated, owner-approved C3 SuperMini OTA attempts from 0.1.37
lost the connection during upload, including the slower second attempt.
The verified package matched the C3 profile and OTA slot. After both
attempts the bridge still reported 0.1.37, all four stations reachable,
and an active Matter pairing.

A subsequent 0.1.37 serial log shows four complete dashboard transfers.
During the fourth, the largest free internal block fell from 7,668 to
1,076 bytes. The allocation failure counter reached 877 immediately
afterward and passed 1,000 during the recorded interval. BLE reads
continued and the saved Matter fabric remained present. The log does
not exercise the 0.1.38 changes.

Another excerpt shows four complete responses followed by a fifth that
stops at 10,496 of 23,977 bytes. The largest free internal block fell
from 7,668 to 1,460 bytes and allocation failures passed 5,000. The
excerpt starts after boot, but its response size matches the measured
0.1.37 dashboard. BLE reads continued after the failed response.

## LH-Bridge 0.1.37: C3 commissioning headroom

Compare largest free internal and DMA-capable blocks, heap minimum,
foreground stack watermark and failed allocations in the USB samples before,
during and after commissioning. On C3 an explicitly requested window
defers background reads and scans for up to 60 seconds. Power and verification
remain scheduled. PASE and the 15-minute window use the existing Matter
runtime. Physical OTA and stack minima under full sustained load are pending.

The owner's C3 SuperMini completed Alexa commissioning on 0.1.37. PASE and
CASE established, the commissioning window closed, and the single fabric
survived a subsequent USB restart. Matter ON and SLEEP commands for all
four stations were physically confirmed by BLE reads. The prior pairing
panic did not recur in this log.

The reported largest free internal block stayed at 7668 bytes in the
commissioning samples, compared with 2292 bytes in an earlier 0.1.35
attempt under different conditions. The DMA-capable block reached 2420
bytes in the samples, the foreground stack watermark reached 5212 bytes,
and failed allocations rose from 4 to 25 during commissioning. After
normal polling resumed, the largest internal block sometimes fell to
2036 bytes and further allocation failures occurred.

Independent C3 builds measured the same `MatterStack` with one setting
changed at a time. Reducing subscriptions from eight to six changed its
allocation from 52528 to 52416 bytes. Reducing the responder count from
two to one kept the allocation at 52528 bytes with the existing fixed
arena. The pinned dependency exposes four as the lowest interaction-model
buffer count. The release keeps the current limits and stack reservations.

[Actions run 45292614164](https://github.com/Traumlewis/Lighthouse-Bridge/actions/runs/45292614164)
published 0.1.37. All six live manifests, flash layouts, USB and OTA apps,
checksums and source ZIPs passed. The pairing heap diagnostics are present
in the three C3 apps. The simulated browser verifies automatic polling
pauses during the quiet period and explicit refresh is still available.

A subsequent 0.1.37 C3 log retained one Matter fabric and resumed CASE
sessions. Several full dashboard transfers completed. Two later transfers
sent only 3840 and 18544 of 23977 bytes, each ending with a largest free
internal block of 1460 bytes amid repeated 1528-byte allocation failures.
The first failed transfer was followed by continued BLE reads. The reset
shown later is a USB UART reset and the next dashboard transfer also
truncated. The commissioning window stayed closed in this excerpt.

### C3 memory optimization ideas for later

- Investigate reducing nested Matter polling during status writes. The
  0.1.74 C3-Zero diagnostic build measured 6,496 bytes of stack use
  relative to the main loop before a compact status write polled Matter.
  At that point the remaining stack reached 6,376 bytes. A separate
  0.1.73 run reached 712 bytes once. Its cause is still unknown.
  Compare the same 16 entries, four reachable stations, compact and full
  status responses and dashboard reloads. Check stack headroom, Matter
  responsiveness, BLE reads and HTTP deadlines before adopting a change.
  The 0.1.75 release keeps the existing polling schedule.
- Investigate the 72 failed allocation attempts on the C3 SuperMini in
  the 170-second 0.1.76 trial (31 requests for 2,312 bytes and 41 DMA
  requests). All 35 status requests and both dashboard reads succeeded.
  BLE recorded zero refusals. Compare at matching uptime and load.
  On the 0.1.79 C3 SuperMini, a 77-second read-only test alternated
  two idle intervals and two groups each of three compact, full and
  dashboard GETs. All 18 GETs and nine compact counter reads succeeded.
  The counters increased by 17 for 2,312 bytes, three for DMA and 19
  during HTTP out of 20 total. Each boundary read counts its own transfer
  in the next interval. One idle interval included a 2,312-byte failure.
  Do not attribute these deltas to individual routes.
  The isolated 0.1.80 SuperMini trial measured six successful GETs
  per route. Full status accumulated 2,703 ms of transfer time and
  nine failed 2,312-byte requests (eight in the first group, one in
  the second). Compact status accumulated 2,130 ms and two failures.
  Dashboard transfers took 3,393 ms with none. Eight measured probe
  transfers had none. One failure occurred outside these windows.
  Timing alone does not establish cause. With the same request sequence
  on 0.1.81, the 256-byte full writer took 5,761 ms for six responses
  and saw 12 failed 2,312-byte requests (two then ten). Compact status
  saw three and dashboard one. No DMA failures or BLE refusals occurred.
  All 18 GETs succeeded. This short comparison showed no benefit from
  smaller writes. Wi-Fi limits were unchanged.
  The isolated 0.1.82 SuperMini trial used 768-byte full status writes.
  Four 2,312-byte failures were recorded before the measurement window.
  Within the same sequence of 18 successful GETs, six full transfers
  took 1,213 ms (559 and 654 ms per group) with two further failures,
  both in group one. Other phases recorded none. No DMA failures or
  BLE refusals were observed. Repeating the sequence on 0.1.82 at
  182–257 s uptime completed all 18 GETs. Full transfers took 1,957 ms
  (326 ms mean) with seven failed allocations. Dashboard transfers saw
  two, and one occurred outside measured transfers. Eight failures were
  2,312 bytes and two required DMA. Loop reserve remained at 7,032 bytes
  with no BLE refusals. Both 768-byte runs beat the single 512-byte run
  on average full transfer time. Failure counts varied substantially.
  Adopt 768 for C3 full status without claiming a long-term fix.
- C3 SuperMini raw upload verified. C3 already uses sequential
  ESP-IDF writes. The trial reduces the raw buffer from 768 to 512 bytes
  and the alternative multipart buffer from 1,436 to 512 bytes. The two
  savings are mutually exclusive. With 512 bytes sent every 14 ms,
  0.1.76 received 0.1.77 in 54.1 s after an earlier disconnect at a
  different pace. The 0.1.77 receiver installed 0.1.78 in 54.5 s on
  its first attempt. Login, dashboards, 16 assignments, four reachable
  stations, paired Matter and previous slots passed after both boots.
  One 2,312-byte allocation failure and zero DMA failures were counted
  at 13 s uptime on 0.1.78. Post-boot counters cannot measure upload
  peak memory. Multipart still needs a hardware test.
- The 0.1.79 dashboard trial caches discovery by scan completion time.
  After a new scan, the open panel requests one additional full result.
  Repeated compact polls avoid one 72-byte snapshot allocation per hit,
  up to 1,152 bytes for 16 hits before allocator overhead. The persistent
  scan table remains. Measure the largest internal and DMA-capable blocks
  on hardware to check actual peak savings.
- The isolated C3 SuperMini mDNS comparison used the 0.1.83 sources and
  version for both builds. The baseline map attributed 40,231 bytes of
  mapped code and data to libespressif__mdns.a. Enabling the C6 Rust
  recovery path instead reduced the packaged app from 1,935,200 to
  1,902,096 bytes and static RAM from 54,344 to 52,272 bytes. The
  63,984-byte slot margin includes the recovery code. Its ELF shows a
  3,040-byte heap request for the recovery task when Matter is down.
  Check allocation headroom, AP and home .local and HTTP discovery,
  failure recovery, paired Matter and OTA on a separately versioned
  build before adopting. Keep the existing fallback in regular C3 builds.
  On the C3 SuperMini before and after the isolated 0.1.83 to 0.1.84
  OTA, direct multicast queries returned the correct IPv4 address and
  operational Matter PTR. Neither run returned an HTTP PTR with Matter
  active. The VM's default resolver failed on both versions. Passing
  the address from the mDNS answer to curl for the .local URL returned
  the exact 0.1.84 dashboard. No DNS override was persisted. Local Mode
  and forced Matter failure were not exercised on C3.
  Evaluate task-stack changes after measuring pairing, OTA and station control.
- Cross-platform C3 transfer study. Compare isolated builds from the same
  working tree on classic ESP32, S3 SuperMini and C6 SuperMini. These
  measurements are independent of the published 0.1.75 packages.
  All three target compilers report HTTPUpload shrinking from 1,496 to
  572 bytes with HTTP_UPLOAD_BUFLEN=512. This saves 924 bytes while the
  multipart object exists. The direct OTA variant uses a 528-byte HTTPRaw
  object and bypasses Arduino Update's separate 4,096-byte sector buffer.
  Neither calculation measures peak heap use inside the Wi-Fi or OTA stack.
  In a pressure-free simulation of a 10,231-byte response, the non-C3
  transport issued 40 sends with either 256 or 768-byte serializer chunks.
  The larger chunks introduced 26 waits instead of zero. Keep existing
  non-C3 pacing and measure stack headroom before moving the 1,920-byte
  station snapshot to the foreground stack.

  Sizes in bytes, shown as packaged app / static RAM. The smaller
  multipart buffer alone matched baseline sizes on all three targets.
  Rust recovery builds include the smaller buffer. Direct OTA builds
  retain each baseline's mDNS implementation.

  | Target | Baseline | Rust recovery | Direct OTA |
  | --- | ---: | ---: | ---: |
  | Classic ESP32 | 1,924,960 / 66,780 | 1,897,392 / 64,716 | 1,926,192 / 66,796 |
  | S3 SuperMini | 1,864,016 / 63,236 | 1,837,152 / 60,820 | 1,865,520 / 63,252 |
  | C6 SuperMini | 1,924,320 / 53,620 | Already enabled | 1,926,016 / 53,644 |

  All eleven packages passed checksum, pre-app segment, USB/OTA payload,
  host receiver replay and mDNS symbol checks. No hardware update was
  performed. Test home Wi-Fi, Local Mode, forced Matter startup failure
  and real OTA transfers before adopting the respective changes.

  The local integration enables Rust recovery on ESP32 and S3 alongside
  C6, retains the C3 Espressif fallback and sets 512-byte multipart
  buffers across all profiles. Classic ESP32 and SuperMini S3, C6 and C3
  passed package checks, including SHA-256, USB/OTA app equality, 512-byte
  receiver replay, corruption and truncation rejection, mDNS symbols and
  consistent buffer flags in the sketch, WebServer and Parsing. Slot
  headroom was 68,688, 128,928, 41,760 and 30,880 bytes respectively.
  These are local builds only. Physical Local Mode and forced Matter
  failure checks remain open on ESP32, S3 and the separate C3 trial.

  Linked symbol sizes in bytes for _svfprintf_r / _vfprintf_r were
  11,305 / 11,520 on ESP32, 11,222 / 11,413 on S3 and 9,216 / 9,328 on
  C3. The classic map references the string formatter from vsnprintf
  and the stream formatter from vprintf, used by SDK logging. Both
  share _dtoa_r. C6 resolves printf, snprintf and vprintf in ROM.
  The symbol totals do not establish recoverable flash savings.
- On the C3, capture free internal heap and the largest contiguous internal
  heap and DMA-capable blocks when `BLE_NO_MEMORY` occurs. The 0.1.52
  guard skips creating the BLE client below 4,096 bytes free or a largest
  block below 212 bytes on C3 (84-byte client from the ELF plus 128 bytes).
  The archived 0.1.50 serial log shows one guarded attempt during the group
  command and two during subsequent background reads, all for test
  addresses. Nearby allocation failures and the 15-second snapshots do
  not identify which guard condition fired.
  A passive 100-second 0.1.52 C3 SuperMini check on December 2 had seven
  samples with 23,116–23,140 bytes free and a largest internal/DMA block
  of 11,764 bytes. Each real station yielded three successful reads.
  The test addresses logged 28 connection timeouts, and there were no
  new `BLE_NO_MEMORY` events or allocator-hook increments. The sign-in
  endpoint returned HTTP 200 after the check.
  Log the values at the guard and distinguish local deferral from a peer
  timeout before trialing bounded deferrals. Preserve measured status and
  the existing retry limits.

### Platform idea for later: Raspberry Pi Pico 2 W

The Pico 2 W and Pico 2 W with headers can share a firmware target.
For a future USB/UF2 prototype, start with Embassy and CYW43. Verify
that a real base station can be read and switched over BLE while the
local dashboard responds over Wi-Fi. Evaluate Matter and measure RAM
under concurrent Wi-Fi, BLE and Matter traffic before adding support.

## LH-Bridge 0.1.36: C3 commissioning crash workaround

After the original 0.1.29 artifact was temporarily republished by run
45289105332, the owner reported the rollback did not help and requested
restoration of 0.1.36. The restored release uses the original 0.1.36 source
and six board packages.
Actions run 45290565133 republished the original Pages artifact. The live
root page, all six manifests, USB hashes, OTA files, ZIPs and checksums
matched the original. The C3 SuperMini was unreachable over HTTP and no
USB device was visible during the restoration.

Build the C3 with the pinned compiler's machine outliner disabled. The
packager checks the final ELF for the absence of outlined functions.
The C3 release limits SDK logs to errors to fit both existing slots.
Typed endpoint, session, heap and transport diagnostics remain available.
After the 0.1.35 crash, an authenticated LAN check found all four stations
reachable, Matter ready, no fabric, and the commissioning window closed.
Pairing through Alexa with the new build requires a hardware check.

[Actions run 45281600753](https://github.com/Traumlewis/Lighthouse-Bridge/actions/runs/45281600753)
published 0.1.36. All six live packages passed manifest, chip, partition,
OTA, checksum and source ZIP verification. All three published C3 ELFs
passed the no-outliner check. The new C3 SuperMini disassembly saves the
correct command formatter before calling the Rust formatting helper.

An owner-approved C3 SuperMini OTA from 0.1.35 was attempted with the
verified public 0.1.36 package. Both the normal upload and a paced retry
lost the HTTP connection. The authenticated follow-up confirmed 0.1.35
was still running, the BLE worker was available, and all four stations
remained reachable. USB installation and Alexa commissioning on 0.1.36
are pending.

## LH-Bridge 0.1.35: dashboard reconnect after saving stations

The owner's C3 on 0.1.34 found and saved four stations. The configuration
reply completed, the bridge restarted intentionally, and all four stations
were read afterward. During the full dashboard reloads, available heap
fell and multiple HTTP transfers ended before sending the full body.
The new flow waits for the old session to expire and returns to sign-in
using the loaded page. On C3 a manual dashboard download waits for active
BLE work and prevents another BLE job from starting during transfer.
Physical verification is pending.

[Actions run 45267392693](https://github.com/Traumlewis/Lighthouse-Bridge/actions/runs/45267392693)
published 0.1.35. Simulated browsers confirm that saving stations returns
to sign-in without fetching the dashboard again, and that a changed
firmware version still triggers a full reload. All six live manifests,
layouts, firmware images, OTA payloads, checksums and source ZIPs passed.
On the owner's C3 SuperMini, an authenticated OTA to the published 0.1.35
returned `OTA_WRITE_FAILED`. A rate-limited retry after BLE drained and
with a 7668-byte largest free block also failed at the HTTP transport.
The bridge remained on 0.1.34 with all four stations reachable.

The owner subsequently ran 0.1.35 and reported recovery of most functions.
USB logs show ongoing station reads and an explicitly opened Matter
commissioning window. All observed UDP traffic was mDNS, with no logged
PASE session or fabric. During that attempt the largest internal heap block
fell to 2292 bytes and repeated 2312-byte allocations failed. These logs
place the failure before session establishment without establishing why the
controller's Matter traffic failed to arrive. A follow-up LAN check could
not reach the last reported bridge address and received no targeted mDNS
response. Commissioning on C3 remains unverified.

A later owner Alexa attempt on C3 SuperMini 0.1.35 established one PASE
session and armed the fail-safe, then rebooted with a Store access fault
before creating a fabric. The panic ELF digest prefix `0b62ee12d` matches the
published C3 SuperMini debug ELF from run 45267392693. In that image the
`CmdPath` Debug implementation puts the command formatter address in `t1`
and then overwrites it with an outlined tail-call target. The outlined body
saves the overwritten register as the formatter. The resulting indirect
call enters a different outlined function mid-instruction, matching the
register dump and store fault. The earlier allocation failures are separate
evidence of heap pressure.

## LH-Bridge 0.1.34: ESP32-C3 heap headroom

On the owner's C3, 0.1.30 reports repeated runtime allocation failures at
2312 bytes and a largest free block as low as 1460 bytes. The dashboard
truncates on one boot, while another boot completes discovery of four
stations. A separate read-only HTTP login-options request yielded an empty
response. This confirms heap pressure and an HTTP symptom. The allocating
SDK component for the 2312-byte failures is unknown.

The change branches from the restored 0.1.30 baseline. The upstream
NimBLE host reserves both pools at initialization. For C3, use 12 instead
of 24 blocks for MSYS2 and incoming HCI ACL, with the block sizes retained.
The C3 ELF confirms 3840 bytes for MSYS2 and 3600 bytes for the ACL pool,
releasing 7440 bytes of initialization-time heap reservations.
Dashboard, discovery, GATT reads and writes, and Matter commissioning
under real C3 load need owner verification.

[Actions run 45260071299](https://github.com/Traumlewis/Lighthouse-Bridge/actions/runs/45260071299)
published 0.1.34. All six live manifests, chip and flash headers, USB offsets,
exact partition tables, OTA payloads, checksums and source ZIPs passed.
Simulated browser login, dashboard and USB tests passed.

## LH-Bridge 0.1.30 restored as the baseline

The owner confirmed 0.1.30 worked after disabling the VPN and requested
that main development and the root WebFlasher return to this version.
The source matches commit 663a438 apart from documentation recording later
history. The redeployment reuses the original six verified board images.
Actions run 45255471898 published the original site at the project root.
The live HTML, six manifests, USB segments, OTA packages and ZIP downloads
match the original artifact. The deployment archive excludes the temporary
test page.

## LH-Bridge 0.1.33: setup address and captive DNS

In the owner's C3 and S3 logs, 0.1.32 starts the TCP listener and Android
joins the setup AP. The response count was captured before Android joined.
The browser page and Android Wi-Fi settings prompt remain unavailable.
0.1.33 explicitly offers the captive DNS server via DHCP, binds HTTP to the AP
address and reports it over USB while the portal is active. The physical
result is pending.

[Actions run 45243859636](https://github.com/Traumlewis/Lighthouse-Bridge/actions/runs/45243859636)
published all six 0.1.33 profiles. Simulated browser and USB checks cover the
setup link while the dashboard URL is null, and its removal when the bridge
reports the home Wi-Fi address. Live checks verified the root WebFlasher,
setup link assets, six manifests, firmware chip and flash headers, offsets,
exact partition equality, OTA payloads, checksums and source ZIPs. The
largest published apps are 1,965,760 bytes in 1,966,080-byte slots.

## LH-Bridge 0.1.32: setup portal HTTP

The owner reports the setup connection reset persists on 0.1.31. This
candidate shares the bounded HTTP writer with the main dashboard and
reports setup listener state and attempted response count via USB. The added
fields are redacted and distinguish TCP listen from response attempts. The
cause of the physical reset remains unverified.

[Actions run 45234468473](https://github.com/Traumlewis/Lighthouse-Bridge/actions/runs/45234468473)
published all six 0.1.32 profiles. Live checks verified the main WebFlasher,
manifests, chip and flash headers, USB offsets, exact partition tables, app-only
OTA payloads, SHA-256 and source ZIPs. Both new USB diagnostic fields are
present in all six apps. The largest published apps are 1,965,632 bytes in
1,966,080-byte slots.

## LH-Bridge 0.1.31: first-setup portal candidate

The owner observed `ERR_CONNECTION_RESET` on both the setup root and the
Wi-Fi page on a C3 with firmware 0.1.30. The phone joined the protected AP
and obtained an address. The owner reproduced the issue on a freshly set up
S3. The C3 log shows two driver initializations before the portal. The
candidate avoids that transition when there is no saved Wi-Fi configuration
and reports portal/AP readiness over USB. The cause of the reset and the
candidate's effect on physical devices remain unverified.

[Actions run 45226038063](https://github.com/Traumlewis/Lighthouse-Bridge/actions/runs/45226038063)
published all six 0.1.31 USB/OTA profiles. Live manifest, chip, flash size,
offsets, exact partition equality, OTA payload, checksum and ZIP checks
passed. All apps retain both OTA slots. The new diagnostic fields are
present in all six published apps.

## LH-Bridge 0.1.30: Seeed Studio XIAO profiles

The Seeed XIAO C3 and S3 images preserve the complete partition table and both
1,966,080-byte app slots. The local apps are 1,947,344 bytes for XIAO C3 and
1,870,528 bytes for XIAO S3. Both images contain the expected chip and flash
headers, and the OTA payloads match the USB app images. The Arduino properties
confirm native USB serial on boot and 8 MB flash with OPI PSRAM for XIAO S3.
Native checks cover the XIAO GPIO allowlists and both directions of the 4 MB/8 MB
S3 OTA guard. Physical USB, Wi-Fi, BLE, GPIO, OTA and Matter checks are pending.

[Actions run 45163198385](https://github.com/Traumlewis/Lighthouse-Bridge/actions/runs/45163198385)
published all six 0.1.30 profiles. The live WebFlasher passed EN/DE board
selection, download and consent checks at 1040, 390 and 320 px. All six live
manifests and chip, flash size, offsets, partition table, OTA, SHA-256 and ZIP
checks passed. Published app sizes for XIAO C3 and S3 are 1,947,120 and
1,870,288 bytes respectively.

## LH-Bridge 0.1.29: unified version label

All four firmware packages fit the existing app slots. The asset checks
confirm numeric manifest and download versions. Dashboard regressions
cover the visible `LH-Bridge 0.1.29` label and reload on firmware changes
without a reload on ordinary session expiry. The USB reader accepts both
the new version format and older Matter version strings.

[Actions run 45140983557](https://github.com/Traumlewis/Lighthouse-Bridge/actions/runs/45140983557)
published 0.1.29. All four live manifests, chip and partition checks, OTA
payloads, SHA-256 values, and ZIP checks passed. The live WebFlasher showed the
same label for all boards in EN/DE at 1040, 390, and 320 px. The compiled
Matter software version string was verified in all four images.

The owner-approved classic ESP32 OTA from 0.1.28-rs-matter to 0.1.29 succeeded
with one upload. The initial verifier stopped before any upload because it
expected 0.1.27. After checking the actual baseline, the OTA preserved the
account, room, network, GPIO, station assignments, OFF preferences and Matter
pairing. All four stations became reachable. The live dashboard displayed
`LH-Bridge 0.1.29`, and both diagnostic sessions were closed.

## rs-matter 0.1.28: main build and WebFlasher

The active release path builds rs-matter for four boards and validates their
chip headers, complete partition tables, OTA payloads, and per-segment hashes.
All four local builds, 26 Python checks, 12 browser and USB programs, the
native regression programs and eight Rust tests in both debug and release
passed. No physical 0.1.28 installation was performed.

[Actions run 45124743206](https://github.com/Traumlewis/Lighthouse-Bridge/actions/runs/45124743206)
published commit 3c6c098. The live WebFlasher passed English desktop and German
mobile browser checks for all four board options, consent gating and OTA/ZIP
links. Downloaded manifests, board chip headers, exact
partition equality, OTA payloads, SHA-256 and ZIP files passed. Published app
sizes are 1,963,792 bytes for classic ESP32, 1,965,168 for both C3 boards and
1,889,760 for S3. The app slots remain 1,966,080 bytes each.

## rs-matter 0.1.27: Dangerzone restart

EN/DE browser checks at 1280, 390 and 320 px cover a rejected restart and
an accepted restart with an old authenticated response, a dropped connection
and the new login gate. The browser then reloads once at the same URL. The
factory-reset flow still presents the new setup password. All four rs builds,
the SDK Matter build, 34 asset checks and 16 browser/USB programs pass. App
bytes are 1,964,048 classic, 1,965,456 both C3 profiles and 1,890,016 S3 in
the unchanged 1,966,080-byte slots.

Owner-approved classic OTA from 0.1.26 succeeded with one upload of the
locally checked build from commit 0a1cd31. Network, account, room, GPIO,
station assignments, OFF choices and Matter pairing were preserved. The
single authorized Dangerzone restart was verified by uptime. All four
stations became reachable again. The browser verifier failed an assertion;
the served-dashboard replay reproduced the mismatch in the observer's
expected request list, which omitted the normal BLE read refresh on login.
With that check corrected, the replay confirmed automatic reload to sign-in
at the same URL after simulated reconnect. The replay did not send a second
restart to the device.

## rs-matter 0.1.26: login and serial number

EN/DE browser checks cover the initial USB sign-in hint, personal-password
login with and without a username, and a full printable serial in Device
information. A host check of the BLE reader and JSON output covered a
NUL-terminated printable serial, a four-byte binary serial and unavailable
values. All four rs builds, 34 asset checks and 16 browser/USB programs pass.
App bytes are 1,963,984
classic, 1,965,376 both C3 profiles and 1,889,952 S3 in the unchanged
1,966,080-byte slots.

Owner-approved classic OTA from 0.1.25 succeeded with one upload of the
1,963,984-byte build from commit aef0efd. Wi-Fi, account, GPIO, room, Matter
pairing and the four assignments and OFF choices were retained. All stations
became reachable and returned serial numbers as text in the private device
information response. Live EN desktop (1280 px) and DE mobile (390 px)
verified the configured login hides the first-login hint. Both diagnostic
sessions were closed.

## rs-matter 0.1.25: Dangerzone setup details

The EN/DE browser regression at 1280/390/320 confirms Dangerzone omits the
current setup SSID and API key. The account-protected Wi-Fi & local API
section still shows both and copies the current key. Factory-reset preview
and copying the future password remain covered. All four rs builds and 34
asset checks pass. Classic firmware is 1,963,872 bytes in the 1,966,080-byte
slot. All 16 browser and USB programs pass. Owner-approved classic OTA from
0.1.24 to 0.1.25 succeeded on retry after the first upload connection failed
and the device was verified to still run 0.1.24. The live dashboard omits the
duplicate credentials and retains the network credentials and reset preview
controls. Home Wi-Fi, Matter pairing, account, room, GPIO bindings and all
four station assignments and OFF choices were retained. All four are
reachable. The diagnostic session was closed. A physical reset was not tested.

## rs-matter 0.1.24: reset preview and Matter platforms

Native maintenance checks cover the new preview action, strict confirmation
and key format, five-minute expiry, timer wrap and reset ordering. The
mocked EN/DE browser flow checks the two separate actions, current and
future password visibility, copying, cancellation, use of the displayed
key in the confirm request and retention of that key on the restart screen.
It also verifies the six Matter platforms and removal of the standalone
Alexa section. All four rs builds and 34 asset checks pass. Local app bytes
are 1,964,064 classic, 1,965,456 both C3 profiles and 1,890,064 S3. The app
slot is still 1,966,080 bytes. Real NVS reset and power interruption remain
unverified.

All 16 browser and USB programs pass. Owner-approved classic OTA from
0.1.23 to 0.1.24 succeeded with one upload of the locally checked
1,964,064-byte app from commit 93dc1e4. All four configured stations are
reachable and Matter remains ready and paired. The before/after snapshots
confirmed station settings, network, account, room and GPIO preservation.

Private on-device preview returned a distinct 24-digit hex key and left the
active key and account response unchanged. The running dashboard includes
all six Matter platforms and omits the separate Alexa panel. Diagnostic
sessions were closed. No reset confirmation request was sent.

## rs-matter 0.1.23: network names and station metadata

Default AP and hostname use the Bridge prefix. Custom device names still
override both defaults. The private debug dialog reads Lighthouse V2 metadata
on demand and displays absent fields as unavailable. The metadata source is
the V2 GATT mapping used by Lighthouse PM and the Bluetooth Device
Information Service.

Four complete rs builds and 34 Python package checks pass. Apps are
1,963,440 classic, 1,964,880 both C3 profiles and 1,889,536 S3 bytes in the
1,966,080-byte slots. The browser regression verifies the default names,
debug visibility, selected station and one read request, multiline firmware,
numeric model/serial values, a missing hardware revision, safe text rendering
and clearing after the dialog closes. The narrow dialog fits 320 px.

Owner-approved OTA from 0.1.22 succeeded with a single upload of the local
classic package from commit 5370cf1. The device serves 0.1.23, the updated
dashboard and the new default names through the account API. All four
stations report reachable. Matter is ready and remains paired. Saved
assignments and OFF choices, account credentials, network mode, room and
GPIO bindings were retained.

Read-only diagnostic jobs returned V2 type, Bluetooth name, firmware
blocks R/M/B, channel, manufacturer, numeric model and hardware revision
for all four physical stations. Station 2 responded on a later retry.
No job returned a serial number. The missing field does not establish
whether the raw characteristic is absent, unreadable or in an unhandled
format. Diagnostic sessions were closed. No station power or settings
writes were performed during metadata validation.

GitHub Actions run 44921519226 completed successfully. All four public
manifests and image SHA256s, chip/offset checks, exact partitions and OTA
payload equivalence were verified. Public app sizes are 1,963,216 classic,
1,964,640 both C3 and 1,889,312 S3 bytes.

## rs-matter 0.1.22: restored Identify behavior

The owner requests the 0.1.20 Identify behavior. Remove the 0.1.21 steady-ON
guard. The dashboard regression exercises Identify for a saved station
reporting SLEEP and checks the dedicated Identify request. All four rs
builds, native core and 34 asset checks pass. The classic app is 1,960,352
bytes in the 1,966,080-byte slot. All 16 browser and USB programs pass.

Owner-approved OTA from 0.1.21 to 0.1.22 succeeded with one upload of the
locally verified classic ESP32 package from commit 098e0f3. All four stations
are reachable and Matter is ready and paired. Station assignments and OFF
choices, network, account, room and GPIO settings were retained. The running
dashboard serves the restored Identify action. The diagnostic session is
closed. Physical Identify testing remains pending.

## rs-matter 0.1.21: Identify while already on

The owner observed that Identify on 0.1.20 could wake a station. The new
guard checks a recent successful steady-ON observation before queuing and
reads the power characteristic immediately before writing Identify.
Native regression coverage checks stale or failed observations, SLEEP,
STANDBY, starting values, malformed data and a failed read with partial
steady-ON data. The fake receives one LED write for confirmed steady ON and
zero power writes across the whole test. The targeted EN/DE browser test
covers refusal and a successful Identify job. All four rs builds and 34
Python asset checks pass. The classic app is 1,960,688 bytes in the
1,966,080-byte slot. All 16 browser and USB programs pass.

Owner-approved OTA from 0.1.20 to 0.1.21 succeeded with one upload of the
locally verified classic ESP32 package from commit 302614b. The device
reports Wi-Fi connected, Matter ready and paired, a usable BLE worker and
all four stations reachable. Station assignments and OFF settings, account,
room, network and GPIO settings were retained. The running device serves
the updated Identify message and the diagnostic session is closed. The
physical Identify behavior on a sleeping station remains pending.

## rs-matter 0.1.20: V2 Identify and Remote Mode

Simulated EN/DE browser coverage at 1280/390/320 checks Dangerzone placement
below the account section, Identify directly before Remove, suppression for
changed unsaved addresses, a matching Identify job result, and explicit
Remote Mode confirmation. No power, setup or station assignment requests
are issued by these flows. Native tests cover allowed wake pins, saved
binding requirements, individual wake, release debounce, aborted chords,
five-second exit and timer wrap on all three chip targets. Eight Rust
release tests pass. These checks do not exercise physical GPIO wake, LED
behavior, sleep current or command completion on the owner's device.

Stable and SDK regression builds pass. The rs firmware uses GCC size
optimization with one LTO partition to fit the additional code in both
existing OTA slots, keeping the pinned libraries and cache-off guards. All four
rs builds, Pages packaging and 34 Python checks pass. Local app sizes are
1,960,352 bytes for classic, 1,961,504 for both C3 profiles, and 1,886,656
for S3. The slot remains 1,966,080 bytes.

The earlier owner-approved OTA to 0.1.20 succeeded with a single upload of the locally
verified classic ESP32 package (1,960,352 app bytes, source commit 3d273da).
The device returned to home Wi-Fi with Matter ready/paired and BLE ready.
Two stations had readings at the initial check and all four were reachable
on follow-up. Pre/post comparisons retained network/account settings, room
name, assignments/OFF choices and GPIO bindings. The verifier initially
compared the whole GPIO response; checking the saved fields separately from
the new wake-pin list confirmed that the bindings were retained.

Live guarded browser checks passed in EN/DE at 1280/390/320. The Dangerzone
follows account settings, Identify is next to Remove on all saved stations,
and GPIO settings list the classic wake pins and disable activation while
the two saved bindings are disabled. The diagnostic session is closed.
Physical LED Identify and Remote Mode operation remain pending.

## rs-matter 0.1.19: room label and confirmed maintenance

Owner-approved classic OTA from 0.1.18 to **0.1.19** succeeded. One upload
of the published 1,959,216-byte app was accepted after physical BLE idle; the
board rebooted normally and reports the expected version. No separate reset,
restart, room save, station power command or commissioning action was performed.

The rs-only dashboard hides its introduction once an actual station is configured,
including an unreachable station. Clicking the localized room heading opens a
Save/Cancel editor; the private room label is persisted independently of the
hostname. A private Dangerzone shows setup SSID/password with plain-text copy,
Restart and an additional explicit factory-reset confirmation. Full reset removes
all standard NVS settings/fabrics and requires USB key recovery and first setup.

The new native maintenance program executes the production parser, UTF-8
validation, durable reset scheduling/boot sequence and idle/delay gate with fake
storage. It covers malformed and extra fields, missing/non-boolean confirmation,
embedded NUL action, normal boot, each storage failure, millis wrap and no erase
before reboot. This is simulated storage evidence, not physical flash-erasure
or power-loss verification. Review confirms both routes use personal-session and
Origin/JSON checks, and only standard NVS is erased before Wi-Fi/BLE/Rust startup.

The new browser program passes EN/DE at 1280/390/320 with mocked HTTP only:
empty/disabled versus configured/unreachable stations, keyboard edit/cancel,
draft preservation across polling/language changes, persistence/reload, server
failure, safe Unicode/HTML-like text, private credentials/copy styling, cancelled
reset without any request, failed and accepted restart, exactly one confirmed
reset request, obsolete-key clearing and logout. It asserts no power, network,
configuration or commissioning requests and no overflow/page errors.

All four complete local builds fit the unchanged 1,966,080-byte slot: classic
1,959,440 bytes, both C3 profiles 1,949,312, S3 1,884,976. Static RAM is
67,620 / 55,072 / 64,052 bytes respectively; these are not runtime headroom
measurements. Cache-off libc/diagnostic/Wi-Fi wrapper guards pass. Stable 0.3.9
and SDK 0.3.9-matter regression builds pass. Pages assembly and all 34 Python
checks pass, including chip/layout/hash/OTA/source ZIP validation. All 16
browser/USB programs pass against the freshly built Pages assets. All native
CI programs, including six GPIO/OTA chip variants and the new maintenance program,
pass; all eight Rust tests pass in debug and release.

Dangerzone reset/restart behavior, room-save persistence, power interruption and
runtime memory margin remain unverified on hardware. All app slots/partitions are retained.

Public release verification: source commit `f788690`, GitHub Actions
[run 44771254454](https://github.com/Traumlewis/Lighthouse-Bridge/actions/runs/44771254454)
completed build and Pages deployment successfully. Live EN/DE WebFlasher checks
at 1280/390/320 confirm all four exact manifests/download paths and version,
consent gates, no overflow/page errors and no mutation/upload requests.

All four public packages were downloaded and verified: manifest path SHA256,
chip IDs, USB offsets, exact complete partition table, every SHA256SUMS entry,
OTA payload equality, ZIP CRC/payload and packaged source equality with the
released implementation. Public app bytes: classic **1,959,216**, both C3
profiles **1,949,072**, S3 **1,884,752**. Local values above differ with build
paths. The subsequently owner-approved device update used this published classic
package; no second upload was needed.

Pre/post comparisons retain all four station IDs/names/addresses and OFF choices,
API key, own web-password access, username settings, hostname/setup SSID, network
mode and GPIO bindings. The board reports home Wi-Fi connected, Matter ready and
paired, a usable BLE worker and all four stations reachable. Last-command history
is none on all four after boot. The new room label starts empty as intended.

Real guarded browser checks pass EN/DE at 1280/390/320: actual 0.1.19 UI, four
cards, hidden introduction, localized default room label, editor open/Escape
cancel, visible Dangerzone controls, matching private setup SSID/key, plain-text
copy styling, no overflow/page errors. Only GET and the dashboard’s read-only
refresh requests are allowed by the guard; no power/config/room/maintenance/
commissioning writes occur. The diagnostic personal session is closed. Future
device changes still require a new explicit owner approval.

## rs-matter 0.1.18: GPIO buttons and separate board builds

Owner-approved classic OTA from 0.1.17 to 0.1.18 is installed. The owner now
authorizes publication via the existing main-branch Pages workflow. Requested profiles are classic ESP32, WeAct ESP32-C3FH4,
ESP32 C3 SuperMini and ESP32 S3 SuperMini (owner specifies 4 MB flash and
2 MB on-chip PSRAM; QSPI enabled). Both app slots and the full partition table
remain identical. USB bootloader starts at 0x1000 classic, 0x0000 C3/S3.

All four complete Rust/Arduino builds pass, including chip-specific image IDs,
slot bounds, partition equality, OTA payload/digest and cache-safe libc/allocation
hook/Wi-Fi wrapper checks. Final packaged app bytes / static RAM:

| Profile | App bytes (slot 1,966,080) | Static RAM bytes |
| --- | ---: | ---: |
| Classic ESP32 | 1,954,768 | 67,596 |
| WeAct ESP32-C3FH4 | 1,945,024 | 55,048 |
| ESP32 C3 SuperMini | 1,945,024 | 55,048 |
| ESP32 S3 SuperMini | 1,880,016 | 64,036 |

Static sizes are not runtime margins. Classic ELF retains the 14-KiB arena,
52,528-byte Rust Stack and 18-KiB foreground task. The C3 allocation hook and its
SDK atomic add/CAS callees resolve to internal IRAM. SDK defaults are overridden
consistently after sdkconfig for one client/central+observer NimBLE host on every
C/C++ translation unit; no second BLE owner or Rust polling task is introduced.
C3 portable atomics use the existing critical sections; its logger registration
runs only on the foreground Rust initialization path. Dependency versions stay
locked; only a target-specific feature/dependency edge was added.

Twenty native programs pass, including GPIO and OTA validation for all three
chip families: held-at-boot, initial-sample bounce, stable release-to-arm,
40-ms debounce, no hold repeats, next press, millis rollover, unsupported/duplicate
pins and wrong-chip images. GPIO JSON is canonicalized before one atomic NVS
write, so extra accepted fields cannot enlarge the saved record. Invalid saved
bindings fail disabled. Buttons enqueue existing commands and respect saved OFF
preferences; no startup, settings-save or failed-maintenance press sends power.

All eight release Rust tests pass, including encrypted Descriptor reads,
endpoint identity/aggregator paths and no startup writes. Stable 0.3.9 and SDK
0.3.9-matter builds also pass. All 34 Python checks and 15 browser/USB programs
pass. New UI coverage uses real generated templates and mock APIs at EN/DE
1280/390/320: explicit private settings fetch, GPIO/action edits, language
preservation, one save, logout clearing and no implicit power/network mutation.
Board selection chooses exact manifests/downloads, resets consent and rejects
mismatched chip families. Existing OTA reconnect tests use distinct synthetic
future versions to preserve their external-update scenario. Local Pages assembly
validates every board's actual parts/hash/table/OTA package.

Owner-approved actual classic OTA succeeded with one upload. The preflight
verified the target, old version and matching classic package/source fingerprint.
Pre/post comparisons retain four assignments and OFF preferences, API key,
own password, username settings, hostname/setup name and network mode. The board
reports 0.1.18, home Wi-Fi connected, Matter ready/paired and usable BLE. Both
new GPIO bindings are disabled. A live guarded Chromium pass verifies actual
EN/DE home/GPIO UI at 1280/390/320 without overflow or page errors, and logs out.
No power, configuration, setup or commissioning action was sent. The first
verifier attempted plain-text decoding of gzip HTML after its successful settings
comparisons; read-only browser checks resolved this diagnostic error. There was
no second upload. Sanitized evidence is .pio/rs-0118-live-{ota,browser}.log;
credentials and device identifiers are not copied into documentation.

Public release verification: [GitHub Actions run 43707555895](https://github.com/Traumlewis/Lighthouse-Bridge/actions/runs/43707555895)
completed build and deployment successfully for commit 38860c3. Actual public
main-page notice, four-board manifests/download links and consent reset pass in
Chromium at EN/DE 1280/390/320, with no page errors or upload requests. All four
packages were downloaded and checked for chip IDs, USB offsets, complete
partition equality, manifest hashes, every image/OTA checksum, OTA payload,
ZIP integrity/payloads and source matching the release commit. Public CI app
sizes are 1,954,544 classic, 1,944,800 both C3 profiles and 1,879,792 S3; the local
build figures above differ with build paths. Sanitized public checks are retained
in .pio/rs-0118-public-{files,browser}.log. No additional device action occurred.

That is classic OTA/home-UI evidence only. Physical GPIO contacts, C3/S3 startup/RAM,
USB diagnostics, BLE/coexistence, home/local mode, OTA and Alexa pairing still
need hardware validation. See the
[GPIO and board guide](GPIO-BOARDS.md).

## rs-matter 0.1.17: setup portal presentation

The owner confirms successful Android setup access after 0.1.16 and shows the
portal landing page. This proves setup connection/rendering, not permanent Local
Mode/BLE operation. Do not copy its real SSID/home network into fixtures or previews.

The rs-only setup root now uses local HTML/CSS with home/local choice cards,
clear descriptions, a broadcast-SSID panel, consistent gaps and smaller secondary
Info/Leave setup actions. The misleading expected home-disconnected status is
removed from the landing page; vendor form/status/error behavior is retained.
Confirmation and restart pages share the theme and honor the language selected
at the root. Only the language preference is stored, never any credential.
Handlers/routes/clean setup/nonce checks and existing raw-BIN blocks are preserved.
A narrow derived manager forwards the pinned vendor captive redirect and access-
timestamp hooks before rendering, preserving the original root request behavior.
No radio/auth/NVS/mode/identity behavior is changed.

All thirteen browser/USB programs and all 31 Python checks pass. The real local
root/confirmation/restart templates are exercised in EN/DE at 1280/390/320:
visible card/action gaps, >=44px secondary targets, no horizontal overflow,
selected language carried through the flow and GET-only navigation to existing
routes. Preview PNGs under .pio/rs-0117-portal-*.png use synthetic names only;
the real screenshot/SSID/home network is not copied into source or previews.

Final app 1,950,896/1,966,080 bytes; static RAM 67,580. Exact partition/chip/OTA/
app/hash/cache-safe libc/Wi-Fi guards pass. ELF retains 14 KiB arena, 52,528-byte
Stack and 18 KiB foreground task. Archived 0.1.16 comparison confirms Rust changes
only version metadata; radio/protocol/auth/config/identity helpers and the base
dashboard are unchanged. Reviewing the production source diff confirms only
setup rendering changes. Runtime memory is not inferred from linker figures.

Owner-approved real OTA from 0.1.16 succeeds. The board reports 0.1.17, home
mode, Wi-Fi connected, Matter ready/paired, usable BLE and no startup error.
Four assignments and OFF choices, API key, own password, username settings and
naming match pre-update values. A post-boot sample at 4073 ms reports 26,036 free
data-heap bytes and a 24,564-byte largest block; it is not a guaranteed margin.

Real guarded Chromium passes EN/DE home layouts at 1280/390/320: no overflow,
retained display/debug behavior, enabled controls and ready/paired Matter panel.
No setup/mode/power/config/commissioning request or page error occurs. Diagnostic
sessions are closed. The agent did not activate the new setup portal; the owner
subsequently confirms the 0.1.17 portal works on the device. Permanent Local
Mode/BLE operation and long-run reliability still need hardware checks.

## rs-matter 0.1.16: clean setup boot after Android connection rejection

Owner hardware evidence for 0.1.15 setup is negative: Android rejects the AP
password even after forgetting the network. Read-only HTTP checks confirm the
supplied key authenticates and the bridge's setup SSID matches. Permanent Local
Mode was not reached. No raw keys/SSIDs/responses are stored in this report.
The root cause remains open; password rejection does not prove the key is wrong.

Candidate setup uses a one-shot flag, waits for physical radio idle and reboots
into AP-only setup before initializing Matter or BLE. The flag is cleared before
Wi-Fi starts and does not change the saved mode or other NVS records. Clear/write
failure leaves a usable saved-mode path. Portal close/timeout reboots normally;
its existing home/local selection remains explicit. Browser handoff retains the
key for copying and stops polling. This removes initialized stack/heap contention
from setup, without establishing that contention caused the hardware symptom.

Physical-USB LH_WIFI_INFO and main-loop AP event logs expose numeric configuration
and event information, match booleans and heap values, without keys, SSIDs or MACs.
Event context uses atomic numbers only. Permanent Local Mode radio work is unchanged.
Espressif's [ESP32 coexistence guide](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32/api-guides/coexist.html)
classifies SoftAP connecting/connected with BLE as C1 (supported but unstable).

All 18 native programs pass. Mode tests cover exactly-once setup enqueue/consume,
failed enqueue/clear, subsequent timeout/reboot semantics and preservation of the
saved mode/unrelated settings. Eight Rust tests pass in debug/release, 31 Python
checks and all thirteen browser/USB programs pass. New EN/DE setup-handoff tests
cover confirmation/cancel/save failure, restart instructions, copyable API key
across rebooted 401s, stopped polling and no implicit power/mode requests.

Final rs app: 1,942,832/1,966,080 bytes (+2,096 versus 0.1.15); static RAM 67,588
(+16). Partition/chip/OTA/app/hash/cache-safe libc/Wi-Fi guards pass. ELF retains
14 KiB arena, 52,528-byte Stack and 18 KiB task. Stable/SDK builds pass; the SDK
app remains 1,963,792 bytes and 123,284 static RAM bytes. Archived 0.1.15 comparison
confirms unchanged Rust protocol/transport, station/state/config/identity helpers,
base HTML and dependency lock after normalizing root version metadata.

Owner-approved real OTA from 0.1.15 succeeds. The board reports 0.1.16, home
mode, Wi-Fi connected, Matter ready/paired, usable BLE and no startup error.
Four assignments and OFF choices, API key, own password, username settings and
naming match pre-update values. A post-boot sample at 4071 ms reports 22,040 free
data-heap bytes and a 20,468-byte largest block; this is not a guaranteed margin.

Real guarded Chromium passes EN/DE at 1280/390/320: no overflow, home-mode
controls, retained display/debug behavior, ready/paired Matter panel and new
clean-setup restart confirmation in both languages. Both confirmations were
cancelled; no setup/mode/power/config/commissioning POST or page error occurred.
Diagnostic sessions are closed. The actual isolated setup was not activated;
Android connectivity and AP/BLE operation need owner hardware retests. The
original password-rejection cause is still not proven.

The owner subsequently confirms Android connects successfully and supplies the
setup-root screenshot. This positive result covers setup access/display; no
permanent Local Mode/BLE or prolonged coexistence result follows from it.

## rs-matter 0.1.15: permanent Local Wi-Fi Mode

The rs-only setup menu provides a separate token/Origin-protected confirmation
POST for permanent Local Mode. One atomic wifi_mode record selects home/local;
old records default home. It does not rewrite router credentials, web auth,
API key, stations, endpoint registry or fabrics. Boot starts a protected AP at
192.168.4.1 and the dashboard/sequential BLE worker without the Matter runtime.
Registry checkpointing and measured BLE behavior remain intact. No automatic
power command is introduced. Returning home resumes normal Matter startup.

The UI distinguishes local Wi-Fi from a lost home connection, keeps BLE and OTA
controls usable, explains paused Matter without implying lost pairings, and offers
confirmed return to saved home Wi-Fi. AP key/name changes restart safely; the new
key stays visible/copyable across a rebooted 401 and clears on explicit logout.
USB reports the local address with an explicit network_mode field while preserving
strict HTTP IPv4 URL validation. USB setup copy is translated in EN/DE.

All 18 native programs pass. The mode-storage test verifies old/unknown defaults,
exact local selection, failed persistence and untouched unrelated settings. All
eight Rust tests pass in debug/release, 31 Python checks and twelve browser/USB
programs pass. New EN/DE mobile-emulated tests use the real portal/dashboard HTML
and cover token form submission without URL secrets, local controls with paused
Matter, return-home cancel/failure/restart, key/name handoff and new-key retention
across rebooted 401s, copying and logout. USB frames accept local URLs only with
explicit local mode while retaining strict URL validation, and USB copy explains
LOCAL_MODE. These are simulated network/backend tests, not actual AP operation.

Final app 1,940,736/1,966,080 bytes (+10,384 versus 0.1.14), static RAM 67,572
(+32). Exact partition/chip/OTA/app/hash/cache-safe libc/Wi-Fi guards pass. ELF
retains 14 KiB arena, 52,528-byte Stack and 18 KiB task. Archived 0.1.14 comparison
confirms Rust protocol/transport and BLE/state/config/identity helpers unchanged
after normalizing version metadata. Cargo.lock changes only the root package.
Stable PlatformIO and the SDK prototype also build successfully; the SDK app is
1,963,792/1,966,080 bytes with 123,284 static RAM bytes.

Owner-approved real OTA from 0.1.14 succeeds. The board reports 0.1.15,
network_mode:home, Wi-Fi connected, Matter ready/paired, usable BLE and no startup
error. Four assignments and OFF choices, API key, own password, optional username
settings and custom naming match pre-update values. A post-boot sample at 4244 ms
reports 26,556 free data-heap bytes and a 25,588-byte largest block; this is not
a guaranteed margin. Diagnostic sessions are closed.

Real guarded Chromium checks pass EN/DE at 1280/390/320: retained theme/colors,
right-side status, matching language/Sign out dimensions, no overflow, enabled BLE
controls, Local Mode setup help, return-home action hidden while in home mode,
debug-only refresh and ready/paired Matter information. No power/config/network-
switch/commissioning request or page error occurs. The hardware was left in home
mode; no AP activation, credential change or pairing action was performed.
Actual AP/BLE coexistence, AP OTA, phone connectivity, AP credential persistence
and home/AP switching remain hardware checks. Alexa app behavior after such a
round-trip has not been verified.

## rs-matter 0.1.14: revert language selector colors

Remove only the black-on-light selector/options override from 0.1.13, restoring
its preceding theme-native appearance. Preserve control dimensions, debug-only
manual refresh and automatic background reads. No radio/auth/config/identity
change. Both targeted account/preferences and presentation/OTA-reload browser
programs pass, including preceding computed theme colors and unchanged control
sizes, debug-only refresh and no read on debug toggle. All 31 Python checks pass.
App 1,930,352/1,966,080 bytes, static RAM 67,540 unchanged. Exact partitions/chip,
OTA/app/hash, libc and Wi-Fi guards pass; ELF arena/Stack/task remain
14 KiB / 52,528 bytes / 18 KiB.

Owner-approved OTA from 0.1.13 succeeds. The board reports 0.1.14, Matter ready/
paired, usable BLE and no startup error. Four assignments, OFF choices, credentials
and naming match pre-update values. A post-boot sample at 4020 ms reports 26,732
free data-heap bytes and a 25,588-byte largest block; it is not a guaranteed margin.
Real guarded Chromium checks pass EN/DE at 1280/390/320: preceding language colors,
matching control dimensions, no overflow, refresh hidden normally and visible in
debug across language changes, and no extra read on debug toggle. No power/config/
commissioning request or page error occurs. Diagnostic sessions are closed.

## rs-matter 0.1.13: language contrast and debug-only manual refresh

The rs-generated dashboard sets black language text/options on a light background
and uses the light native control scheme while retaining existing dimensions.
Read current states is hidden initially and follows debug visibility, including
language changes and logout. Toggling debug does not request a BLE read; existing
startup/periodic read scheduling is unchanged. Only UI/version metadata changes.
Three targeted browser programs pass: account/preferences, presentation/OTA reload
and the rs-matter gzip dashboard. Assertions cover black selected/option text on
a light background, preserved dimensions, refresh hidden by default/shown in
debug and no extra read on debug toggling. All 31 Python checks pass. Final app:
1,930,368/1,966,080 bytes (+32 versus 0.1.12), static RAM unchanged at 67,540.
Partition/chip/OTA/hash/cache-safe libc/Wi-Fi guards pass; ELF arena/Stack/task
remain 14 KiB / 52,528 bytes / 18 KiB.

The separately owner-approved OTA from 0.1.12 succeeds. The board reports 0.1.13,
Matter ready/paired, usable BLE and no startup error. Four assignments and OFF
choices, credentials and naming match the pre-update snapshot. A post-boot sample
at 4052 ms reports 26,276 free data-heap bytes and a 24,564-byte largest block;
this sample is not a guaranteed margin. Real guarded Chromium checks pass EN/DE
at 1280/390/320: black selected/option text on light background, equal language
and Sign out dimensions, no overflow, refresh hidden normally and visible only
in debug, preserved across language changes, and no extra read on debug toggle.
No power/configuration/commissioning requests or page errors occur. Diagnostic
sessions are closed. Long-term and sixteen-station operation remain unverified.

## rs-matter 0.1.12: account controls, OFF preferences and responsive cards

The implementation adds a persisted per-station sleep/standby OFF choice,
used by rs-matter OFF and toggle-off and the dashboard's individual/all OFF.
Explicit local sleep/standby commands remain exact. Missing stored fields default
to sleep; omitted update fields retain existing choices. STANDBY requires measured
raw 2 to confirm, preserving measurement history and the bounded read-only window.
Stable/SDK firmware retains SLEEP-only OFF behavior. Identity/partition/worker
changes and automatic power writes are excluded.

Optional username settings persist in the same web_auth record as salt/hash.
First setup ignores usernames; old accounts remain password-only. Personal-session
settings can enable/disable/rename, invalidate other sessions and preserve the
password. Public login capability exposes only the enabled flag. Confirmed API-key
regeneration persists access_key without changing router Wi-Fi, web password,
station or fabric data. These routes reject API-key/bootstrap access and use
existing Origin/JSON guards. UI secrets remain memory-only and clear on logout.

The rs-only UI places status right of branding, matches the language selector to
Sign out, corrects English terminology and puts the Alexa name first. Debug reveals
station ID/MAC/history and expands cards; normal mode hides those details and
shrinks cards, retaining pending/unavailable feedback. Mobile native discovery
selection coexists with manual input and preserves edits across language/status
updates.

All 17 native test programs pass, including maximum-size 16-station OFF config
stream/restore, omitted-field migration, exact standby confirmation and Matter
OFF dispatch. Legacy auth missing/null/non-string username fields load empty;
strict username validation rejects invalid identifiers. Eight Rust tests pass in
debug/release, 31 Python tests and all eleven browser/USB programs pass. New EN/DE
mobile-emulated tests cover enable/rename/disable/sign-in, failed name saves,
confirmed/cancelled/failed key rotation and draft preservation. Stable PlatformIO
build passes. The final app is 1,930,336/1,966,080 bytes with 67,540 static RAM bytes
(+16 versus 0.1.11). Exact partitions/chip/OTA/hash/cache-safe libc/Wi-Fi guards
pass. ELF keeps 14 KiB arena, 52,528-byte Stack and 18 KiB foreground task.

Owner-approved real OTA to the final app succeeded. The board reports 0.1.12,
Matter ready/paired, usable BLE worker and no startup error. Four assignment
IDs/names/MACs, API key, web password and custom naming match pre-update values;
all OFF defaults are sleep and command histories none. Optional username is off
and the private name empty. A post-boot sample at 9223 ms reports 24,892 free data
heap bytes and a 22,516-byte largest block; this is not a guaranteed margin.
Real wrong-Origin and API-key-only POSTs to the new account mutation routes are
rejected. These negative checks did not change settings; sessions were closed.

A real guarded Chromium tab initially loaded 0.1.11 and automatically reloaded
0.1.12 after external OTA. EN/DE 1280/390/320 checks confirm right-side status,
equal language/Sign out sizing, expanding/shrinking debug cards, hidden normal
ID/MAC, available OFF/native-select/account controls and paired/closed Matter
status. No forbidden power/config/commissioning request or page error occurred.
Actual standby writes and username/key changes, individual phone browsers,
long-term and sixteen-station operation remain hardware checks. The own-upload
reconnect flow is covered by software; real external-update reload is verified.

## rs-matter 0.1.11: name, measured colors and OTA reload

The rs-only dashboard moves the connection pill left of the top branding and
uses measured-state colors: existing green ON, gray Unknown, blue SLEEP and
orange STANDBY. Unreachable cached readings use Unknown gray; pending targets do
not change measured colors. The label remains explicit, contrast is checked,
and card/status geometry is retained. Display/product/commissioning name becomes
Lighthouse-Bridge without altering saved station names, IDs or fabrics. The test
attestation material is unchanged.

Browser OTA reload starts only after the receiver acknowledges installation.
It tolerates old authenticated responses and temporary downtime, and reloads
once the rebooted login gate responds. Waiting is bounded at 90 seconds; no
automatic re-upload occurs. External updates are recognized through status
version mismatch or a changed public page version after session loss. Ordinary
expiry returns to login without reloading unchanged firmware. Older already-loaded
HTML cannot gain this behavior until refreshed once.

Targeted Chromium scenarios pass EN/DE at 1280, 390 and 320 pixels without
horizontal overflow, verify badge foreground/background contrast >=4.5 and
measured/pending-state separation, and simulate rejected upload, successful
upload, old server, downtime, reboot, external update and unchanged session
expiry. These are mock-backend software checks, not a physical OTA/reload test.
The separately owner-approved physical OTA from 0.1.10 succeeded. The board
reports 0.1.11, Matter ready/paired, BLE worker available and no startup error.
Four assignments, credentials and custom naming match pre-update values; command
histories remain none. A post-boot sample at 4378 ms reports 26,684 free data-heap
bytes and a 25,588-byte largest block; this is a sample, not a guaranteed margin.
Real Chromium checks pass EN/DE at 1280/390/320 px: connection status left of
branding, no horizontal overflow and all four measured SLEEP badges blue.
Explicitly opening Matter Setup reads the private status, displays Lighthouse-Bridge
and preserves paired/closed-window state with no code. A request guard confirms
no power/config/commissioning changes; diagnostic sessions are closed. Other
measured colors and the new OTA reload flow remain software-tested: the old
0.1.10 tab must first be refreshed to obtain the new HTML.

All eight Rust tests pass in debug/release, all 31 Python checks and all ten
browser/USB programs pass. The new preferences scenarios also cover unchanged
session expiry without reload and authenticated version mismatch with exactly
one reload, keeping language and never re-uploading. Foreground task/arena ELF
checks retain 18 KiB task, 14 KiB arena and 52,528-byte Stack. Exact partition,
classic chip, OTA/app/hash equality, cache-safe libc and Wi-Fi-wrapper guards
pass. The final app is 1,925,824/1,966,080 bytes (+480 over 0.1.10), with unchanged
67,524 static RAM bytes. Comparing archived 0.1.10 sources confirms Rust logic,
shared C++/base HTML and transport are unchanged after normalizing Rust display
name/version metadata. Long-term and sixteen-station operation remain unverified.

## rs-matter 0.1.10: Matter Setup without a separate show button

The real generated gzip dashboard loads personal-session status/active code
when Matter Setup is explicitly opened. The separate show button is absent;
only the new-code/window action sends a commissioning POST. Login and a collapsed
panel do not retrieve a code. Closing clears private display and stops polling;
late responses cannot restore a closed panel's code. Reopening queues a fresh
read behind an existing request without rotating credentials. Logout closes the
section, and relogin requires another explicit opening. Preserve active-code
copy, language switching, queued renewal, polling stability, readable startup
errors and firmware-recovery controls.

The classic app is 1,925,344/1,966,080 bytes, 64 bytes above the prior
0.1.9 image; static RAM remains 67,524 bytes. Build guards preserve exact partitions,
classic chip, OTA/app equality, cache-safe libc, Wi-Fi wrapper and future arena.
There are no Rust/BLE/network/endpoint changes apart from version metadata.
Targeted generated-dashboard browser scenarios pass in English and German.
The expanded scenarios additionally verify stale timer suppression while closed
and an explicit renewal queued behind a background fetch completing even after
the user collapses the section, without revealing its code until reopening.
All eight Rust tests pass in debug/release, all 31 Python package checks and all
nine browser/USB programs pass. ELF checks retain a 14 KiB arena, 52,528-byte
Stack object and 18 KiB task stack. Comparing against the archived hardware-tested
0.1.9 sources confirms that Rust/C++ protocol, BLE, API, shared base HTML and
adapter sources are unchanged after normalizing version metadata only.
The owner separately approved physical OTA to 0.1.10. It returned installed and
restarting, then reported 0.1.10, Matter ready/paired, BLE worker available and no
startup error. Four assignments, API key, personal password and naming matched
the authenticated pre-update snapshot. All command histories remained none.
One post-boot sample at 4431 ms showed free byte heap 26684/largest 24564; this is
not proof of safe runtime margins.

Actual headless Chromium on the real board verifies the new section in English
and German: the show button is absent, a closed section/login makes no private
code request, opening/reopening fetches ready/paired/closed-window status directly,
and collapse clears the view. The new-code control has its correct EN/DE label;
the code stays hidden without an active window. A network guard confirms zero
commissioning, power, configuration or firmware requests during these UI checks.
The diagnostic browser session signed out. No new pairing window was opened;
active-code renewal/error handling remains covered by software scenarios rather
than a new hardware commissioning attempt. General code cleanup is deferred.

## rs-matter 0.1.9: missing Alexa endpoint 1

Direct authenticated LAN inspection of the deployed 0.1.8 firmware confirms four
configured stations and ready/paired=true. An actual RustCrypto PASE handshake
and encrypted read-only Descriptor probe obtains root PartsList `[2,3,4,5,6]`,
aggregator-2 PartsList `[3,4,5,6]`, and UnsupportedEndpoint for endpoint 1's
DeviceTypeList and PartsList. Root type is 0x16/revision 4, aggregator type
0x0e/revision 2, and all four station types 0x100/revision 3 plus 0x13/revision 3.
This supersedes the owner's earlier manually reported inventory including 1.
Assignments were unchanged; this is not an SDK iterator losing an existing 1.

The diagnostic client only reads Descriptor attributes and closes its temporary
PASE session with Secure Channel CloseSession. Afterward Matter remains ready
and paired; uptime increases and all four command histories remain none. It
never sends AddNOC, RemoveFabric, station writes or firmware updates. Web session
and setup code are used privately; raw credentials and device identities are not
included in repository evidence. No USB or Echo app is attached to the environment.

The [matter.js ecosystem notes](https://github.com/matter-js/matter.js/blob/main/docs/ECOSYSTEMS.md)
document Alexa's additional endpoint-1 requirement. The deployed topology violates
that compatibility requirement and reproduces the exact logged rejection.
This establishes a concrete incompatibility, not proof that no other GS014 cause
can remain after correction.

The candidate conditionally supplies aggregator 1, retaining empty aggregator 2
and every active station endpoint/UniqueID. A custom PartsMatcher assigns every
station to exactly one aggregator and excludes aggregator endpoints from child
lists. A legacy station at 1 retains its light type and original aggregator 2.
No registry/fabric reset or renumbering is performed. The owner explicitly
approved this narrowly documented retired-endpoint-1 policy exception and OTA,
while requiring a fresh question before future device changes.

Before the fix, the new isolated missing-one fixture fails on encrypted CASE
read `1/29/0` with UnsupportedEndpoint, matching hardware. Afterward tests cover
this four-station case, maximum sixteen stations without 1 (19 metadata endpoints),
legacy-light configurations, zero stations, sparse/shuffled IDs, actual serialized
DeviceTypeList/PartsList/ServerList and chunked scalar reports with success ACKs.
Seeded CASE fixtures do not test handshake establishment. Actual OTA, real PASE
topology verification and subsequent owner-confirmed Alexa pairing are recorded
separately below.

Local candidate verification: all eight Rust host tests pass in debug and
release, all sixteen native C++ programs, 31 Python checks and nine browser/USB
simulations pass. The final classic app is 1,925,280/1,966,080 bytes and static RAM
67,524 bytes. Exact partition-table equality, classic chip ID, OTA/app identity,
SHA256, cache-safe libc, diagnostics and Wi-Fi wrapper checks pass. ELF getters
retain the 14 KiB arena and 52,528-byte Stack object; app_main still passes 18432
to task creation. The exact future-size/alignment + 1 KiB guard passes.
Descriptor DataVersions are now randomized once per boot instead of fixed at 1,
so an existing controller's old version filter cannot silently retain the prior
aggregator PartsList.

The approved real OTA from 0.1.8 to 0.1.9 returned installed/restarting=true.
After reboot the device reports 0.1.9, ready/paired=true, BLE worker available
and no startup error. The pre/post authenticated snapshots preserve all four
station IDs/names/MAC assignments, API key and device naming; the same personal
password still authenticates. All four command histories remain none. A single
post-boot sample at 4337 ms shows byte heap 26584/largest 25588, not proof of safe
long-term or commissioning memory margins. This establishes one actual OTA and
recovery on one classic board, not power-loss/rollback or 16-station validation.
The diagnostic web session was closed. The owner separately approved opening a
fresh 15-minute commissioning window and direct endpoint checks, requesting its
setup code privately. Actual encrypted PASE Descriptor reads on 0.1.9 confirm
root PartsList [1,2,3,4,5,6], aggregator 1 (0x0e/revision 2) with PartsList
[3,4,5,6], retained aggregator 2 (same type) with empty PartsList, and the same
light/bridged types at 3..6. All reads succeed without UnsupportedEndpoint.
Readiness/pairing stay true, uptime increases, and all command histories remain
none. The probe closes its own PASE/web sessions, leaving the approved pairing
window open with its unchanged setup code. No code or credentials are stored
in repository evidence. The owner subsequently confirms complete Alexa pairing
with 0.1.9. This is positive four-station owner evidence, not prolonged or
sixteen-station operation.

At the owner's explicit request, a real headless Chromium session logged into
the actual deployed dashboard and clicked All to SLEEP once for a synchronization
test. All four local IDs 1..4 initially measured steady ON/raw 11 with reachable
true. The real UI request was accepted and the sequential BLE work completed:
every station then reported measured SLEEP/raw 0, reachable=true,
command_status=confirmed, pending=false and busy=false. The browser signed out;
no configuration, firmware or fabric mutation accompanied the power request.
This validates actual web-control-to-BLE operation on four stations. The Alexa
app's displayed states for this specific transition have not yet been reported.

## Independent rs-matter prototype 0.1.8-rs-matter

The owner confirms Alexa GS014 still occurs with 0.1.7. The supplied log again
establishes a CASE session and successful processing/persistence of
CommissioningComplete, followed by UnsupportedEndpoint. UnsupportedCommand and
UnsupportedCluster appear earlier. Their bare labels do not establish whether
they are fatal or optional controller probes; the logged request path is absent.
No allocation failure is reported. UDP has four temporary retries but no hard
errors/timeouts; heap minimum is 3476 and foreground watermark 692 bytes.
These values are not evidence of sufficient stack/RAM margins or an OOM cause.

0.1.8 emits the actual sorted metadata endpoint inventory once at startup and
numeric paths alongside SDK rejection labels. The bounded filter recognizes
only the pinned SDK's typed AttrStatus/AttrPath or CmdStatus/CmdPath Debug
layout. Output is limited to endpoint, cluster and attribute/command ID, with
operation 1=read, 2=write, 3=command; 0xffffffff denotes a missing/wildcard field.
Node/fabric identifiers and arbitrary log text are excluded. Malformed, signed,
truncated or overflowing numeric fields fail closed. The formatter remains
256 bytes and the queue holds 32 numeric records of at most 16 bytes each.
Output, including the startup inventory, occurs after polling and outside locks.
No SDK patch, new protocol acknowledgement, stack reduction or reset is added.

This is a diagnostic release, not a confirmed GS014 correction. Successful
server-side CommissioningComplete processing is not proof of Alexa app acceptance.

The owner measured only 692 bytes left of the 16 KiB foreground task stack.
0.1.8 shifts 2 KiB from the independently allocated Rust future arena to the CPU
task stack: 14 KiB arena + 18 KiB task, preserving the former 32 KiB total for
these two reservations. The exact 12664-byte future must still fit with alignment
and a 1024-byte reserve at compile time. No protocol/station/peer/buffer limit or
BLE stack is reduced; the 64-bit host arena stays 24 KiB. Startup logs include
loop_stack_bytes. Additional numeric diagnostics have a small static RAM cost;
the rebalance is not a claim of sufficient measured stack/RAM margins.

The 0.1.8 baseline verification passed six Rust host tests in debug and release profiles.
Real typed SDK AttrStatus/CmdStatus fixtures produce only their expected numeric
paths; synthetic 64-bit node identities are omitted. Malformed/overflow/truncated
fields and unrelated bodies are rejected. Mock FFI checks inventory/path output
outside critical sections, and startup inventory matches actual sorted metadata.
The classic app is 1,924,864/1,966,080 bytes, static RAM 67,524 bytes. Compiled ELF
getters confirm a 14 KiB arena and a 52,528-byte Stack object; app_main passes
18432 to xTaskCreateUniversal (task stack), and the exact-future compile guard
passes. These are build/software checks, not physical Echo or OTA validation.

## rs-matter endpoint lookup correction 0.1.7 evidence

The owner's 0.1.6 trace establishes a successful protocol-level commissioning:
CASE becomes active, CommissioningComplete is requested and persisted, the
fail-safe disarms and the window closes. A RemoveFabric request removes the old
fabric before the fresh attempt. An UnsupportedEndpoint read follows completion.
UnsupportedCommand and UnsupportedCluster probes also occur during setup, but
none of these error labels alone establishes the cause of Alexa's app result.
Allocation-failure count stays zero; foreground stack watermark reaches 788 bytes.
This is not a claim of adequate stack/RAM reserve or working light controls.

The application supplied metadata as root 0, aggregator 2, then station 1 and
later station IDs. That violates the pinned SDK's documented Node invariant.
Its IM path expander resumes by binary_search_by_key; the old order can make a
configured endpoint disappear during a read. The new regression builds real
ReadRequest TLV, parses it and calls the SDK's expand_read, rather than directly
calling Model::index or Node::endpoint. The legacy production model fails the
SDK's sorted-endpoint debug assertion. A negative legacy-order fixture also
checks that release-mode wildcard expansion silently omits endpoint 1. Corrected metadata sorts
in place without changing persisted IDs or the separate station-indexed arrays.
Tests exercise direct and wildcard Descriptor paths for full, sparse, shuffled
and empty models in both debug and release host profiles; CI runs both profiles.
Previous direct-lookup/construction-order tests did not exercise the IM expander.

Physical Alexa acceptance after the correction remains open. Owner evidence now
supports CASE and protocol commissioning, not Alexa device enumeration, power
control, external-state synchronization, OTA or long-term runtime margins.

All five real-Rust host tests pass in debug and release modes, including the
real SDK Descriptor-read regression and the legacy-order negative control.
Local classic-ESP32 app size is 1,921,968/1,966,080 bytes, static RAM 67,076.
The arena stays 16 KiB, Stack object 54,576 bytes, foreground stack 16 KiB and
BLE stack 8 KiB. These sizes are not runtime headroom or hardware pairing proof.

## rs-matter commissioning diagnostics 0.1.6 evidence

Owner 0.1.5 evidence now confirms mDNS and Matter receive progress. One attempt
reaches has_fabrics=true while the window is still open and Alexa reports GS014.
A fresh excerpt without a version header begins with a retained fabric and closed
window, then reports
has_fabrics=false with an open window. No allocator failure or explicit panic is
shown in that excerpt; minimum data heap is 11412 bytes. The supplied counters
do not identify a RemoveFabric request, failsafe rollback or secure-session error.
Neither a RAM cause nor completed commissioning can be inferred from them.

0.1.6 enables the pinned stack's log facade through a bounded filter. Debug and
trace are compiled out. At most 256 bytes of SDK text are formatted locally;
only fixed allowlisted event/error labels enter a 32-record numeric queue and
cross FFI. Overflow is explicitly reported. Raw text, payloads, certificates,
keys and peer/fabric identities never reach serial through this path. The queue
is drained only after protocol polling, outside SDK/queue critical sections,
using the ROM formatter. Public SDK state logs changes in fabric count, active
PASE/CASE sessions, failsafe state and window state. No SDK source patch, private
cast, stack reduction or protocol-validation bypass is introduced.

This is a diagnostic release. Alexa GS014, physical network interoperability and
OTA remain unverified; software checks must not be described as an Echo test.

Local 0.1.6 checks: five real-Rust host tests, all sixteen native C++ programs,
31 Python checks and all nine browser/USB simulations pass. The real SDK window-open
event reaches the safe output; synthetic confidential text is discarded,
unknown/oversized messages remain bounded, a 40-record burst produces 32 queued
records plus an explicit overflow report, and mock FFI asserts that serial output
occurs outside critical sections. The classic ESP32 app is 1,919,536/1,966,080
bytes, static RAM 67,076 bytes; the Rust arena is still 16 KiB and the Stack
object is still 54,576 bytes. These are software/linker checks, not measured
runtime RAM or pairing performance. Log formatting adds bounded CPU/stack work.

Owner 0.1.4 evidence confirms the configured Wi-Fi profile (static RX 4,
dynamic RX 8, dynamic TX 4, Block Ack 6), one IPv6 address, no explicit panic,
and four initial mDNS sends followed by tx=4/rx=0 with mdns_rx=0 throughout the
open window. Heap minima still reach 192/236 bytes and BLE_NO_MEMORY recurs.
Neither queue bounds nor a locally open window establish Echo discovery.

The adapter violated the public NetworkReceive::wait_available contract: a
fixed 5 ms delay falsely signalled packet readiness on empty sockets. The Matter
receiver acquires the shared RX buffer after this call, then blocks in recv_from;
a ready mDNS socket cannot get that buffer. The full-stack regression injects
one standard wire-format _matterc._udp.local PTR question on mDNS while the
Matter socket remains idle. Before the fix it fails with zero consumed packets;
after the fix it consumes the query and emits a Basic Commissioning response.
Earlier probes checked outgoing announcements/code consistency, not inbound
queries, and therefore missed the starvation. This is a reproduced adapter bug;
it does not prove the unique cause of every hardware allocation failure.

0.1.5 probes recv(MSG_PEEK|MSG_DONTWAIT) with one stack byte, preserving the
queued datagram until actual receive. Empty/transient cases wait 5 ms; readable
(including zero-length) returns success and fatal errors fail. No false readiness,
extra heap-backed poll/select object, SDK private-layout access or protocol-capacity
reduction. Native datagram socketpair tests verify empty/ready/repeated peek,
payload retention, zero-length and closed sockets; the same real-Rust host test
checks inbound DNS through the full stack and the existing expiry/power policies.
Actual radio/IPv6 multicast delivery, Alexa pairing, sustained RAM and OTA still
need an owner hardware test. No real network/Echo was used in the host regression.

Owner 0.1.3 evidence: no abort/backtrace/panic appears in this excerpt; one
accepted config save has its intended restart, and a later POWERON_RESET does
not prove a software crash. The allocation-failure hook reaches >24,000 events.
Reports include 1528/2308 bytes with INTERNAL|DEFAULT (0x1800) and 442 bytes
with INTERNAL|DMA|8BIT (0x80c); heap minima reach 180 bytes and BLE_NO_MEMORY
recurs. Failures start with the window closed. Later the window opens but the
fabric remains unpaired; the owner says Alexa cannot find the device. This
establishes pressure, not the precise allocator caller or a unique cause of
failed discovery. No raw logs or device identities are retained.

0.1.4 bounds Wi-Fi's public init config after Arduino 3.3.12's hard-coded 32/32
dynamic defaults. This classic-board profile uses TX<=4 and RX<=8, raising the
RX target only when required by existing static RX or Block Ack minima. Already
stricter limits are retained. All unrelated fields, storage/callback/magic data,
static buffer counts and aggregation remain unchanged. A linker wrapper forwards
the copied config once to the real SDK init; no SDK fork/private casts. Startup
logs show actual counts, and final ELF validation requires the wrapper.
https://github.com/espressif/arduino-esp32/blob/3.3.12/libraries/WiFi/src/WiFiGeneric.cpp
https://docs.espressif.com/projects/esp-idf/en/v5.4.2/esp32/api-guides/wifi.html
This bounds frame-buffer growth at the cost of peak throughput; actual RAM
headroom and discovery are not established by the build.

Temporary UDP send pressure now yields in 10 ms intervals, with a 1.5 s retry
window; permanent errors, timeout and partial writes return failure. No false
success or partial-datagram resend. Temporary receive errors remain pending.
The real Rust host driver test covers eventual success after two shortages,
hard/short failure, timeout and cancellation with socket reuse. C++ tests cover
public config copy/limits/minima and errno classification. Serial counters show
UDP TX/RX/temporary failures/hard send errors/timeouts, mDNS socket traffic and
reported IPv6 address count, without payloads/addresses/keys. Socket acceptance
is not proof of Echo receipt or successful mDNS parsing. Physical Alexa pairing,
network isolation/IPv6 routing, sustained heap margin and OTA remain open.

Owner 0.1.2 evidence now confirms displayed dashboard, discovery of all four
stations, assignment and successful save. The subsequent configuration restart
and lost session are intentional; retained stations then read SLEEP. Other
POWERON_RESET entries do not establish software crashes. The one explicit panic
has the matching published ELF fingerprint and decodes to newlib
lock_init_generic -> UART write -> vprintf -> Wi-Fi/coexistence/ppTask. The
mutex creation returned null. Heap minima reach 92 bytes and BLE_NO_MEMORY is
shown; later 15-second samples are around 14 KiB with an 11 KiB minimum before
the panic. They do not identify its transient allocation or establish a leak.
No open commissioning window, paired fabric or power command is shown.

0.1.3 warms the shared UART/VFS write lock through public console write before
Wi-Fi starts, while RAM is available. Keep the SDK formatter, log levels and
messages unchanged, including float/long-long formatting.
An allocation-failure hook logs only numeric size/caps/count through ROM, once
per second at most, without reading the SDK function-name string. The periodic
counter includes throttled events. Its non-inlined callback and format/counters
are verified in IRAM/DRAM in the final ELF, including skip-compile packaging;
GCC LTO otherwise lost the inline callback's IRAM section in a local probe.
Native tests cover console warmup/failure and hook registration, an invalid ignored string
pointer, throttling and millis wrap. Hook disassembly calls ROM/IRAM helpers.
Underlying allocation peaks, sustained RAM headroom, actual OTA and physical
stability remain unverified; this is not a general OOM or Alexa pairing fix.

Owner 0.1.1 evidence confirms Matter/BLE ready without the prior cache panic,
but the dashboard is unavailable after WLAN setup. Data heap drops to about
2412 bytes (largest block 2036), later as low as 1652 (largest 916). A later
POWERON_RESET is shown without a panic; it does not establish an OOM-triggered
reboot. The foreground stack watermark is >=18612 of 24576 bytes: observed
startup/idle use is <=5964 bytes. Pairing/OTA peaks were not measured.

0.1.2 releases 16384 bytes of fixed reservation: the ESP32 future arena is
16384 instead of 24576, and the foreground task is 16384 instead of 24576.
The exact operational future (about 12 KiB on Xtensa) is checked at compile time
against its arena, including alignment and 1 KiB reserve. 64-bit host builds use
24576 for their larger pointer-dependent frame. The operational driver still
uses one arena allocation; no SDK source/private layout casts are introduced.
Arena used/capacity are logged. BLE remains 8192 bytes and every protocol/station
capacity stays unchanged. Hardware HTTP delivery, actual OTA, pairing stack peaks
and Alexa interoperability remain unverified for this correction.

Owner hardware evidence for 0.1.0 is negative: repeated cache-error resets occur
before Arduino setup or HTTP. The exact published ELF decodes the failing PC to
Rust's weak flash-resident memmove, called by ESP-IDF read_id_core during flash
initialization. The 0.1.1 link explicitly resolves SDK libc before Rust, retaining its cache/PSRAM
workaround rather than replacing it with fixed ROM addresses. Packaging checks
memcpy, memmove, memset, memcmp and strlen in the final ELF for strong ROM/IRAM
definitions. Regression tests reject the actual failing address and missing,
duplicate, weak and flash definitions. Owner 0.1.1 now confirms physical startup; HTTP and Alexa pairing remain
unverified. Recover 0.1.0 over four-part USB with erasing unchecked; its HTTP
OTA service never starts.

The owner explicitly replaced the Tasmota experiment. Its active firmware,
installer, runtime, packaging and tests have been removed. Historical Tasmota
results below describe the retired implementation and are not evidence for the
new Rust stack. rs-matter is pinned to 43f61585a439f1a1e90924b696a6280850ef0145;
its no_std library links with the existing production C++ dashboard/API/OTA and
single NimBLE worker. The final local build is 1,836,704/1,966,080 app bytes, with 66,924 static RAM
bytes. Runtime Rust objects are allocated separately; these linker figures do not
establish operational headroom. The Arduino foreground task reserves 16 KiB and
the BLE worker retains 8 KiB. Runtime diagnostics report heap and stack watermark.

Four real-Rust host tests pass, including actual stack startup with synthetic
network/NVS shims, correct verifier/manual-code agreement, renewal, expiry, 0/16
and sparse endpoint models, invalid configuration rejection and no startup/window
power commands. Explicit timed commands expire once and yield to superseding
command generations. These tests do not exercise a physical network or flash.
All sixteen native C++ programs, 31 Python checks and nine simulated browser/USB
programs pass locally. The stable firmware also builds. Packaging checks exact
partition equality, classic chip ID, slot bounds, identical OTA payload and
rebuild sources; Cargo dependency licenses are included with ZIP-safe timestamps. No device is
attached and no successful Alexa pairing, runtime heap margin or actual OTA
has been established for rs-matter.
