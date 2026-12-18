//! Decisions that do not need ownership of an ESP-IDF handle.
use core::ffi::{c_char, CStr};

#[no_mangle]
pub unsafe extern "C" fn lh_username(value: *const c_char) -> bool {
    if value.is_null() {
        return false;
    }
    let v = CStr::from_ptr(value).to_bytes();
    (1..=32).contains(&v.len())
        && v.iter()
            .all(|b| b.is_ascii_alphanumeric() || b"-_.".contains(b))
}

#[repr(C)]
pub struct LoginLimit {
    failures: u32,
    since: u32,
}

#[no_mangle]
pub extern "C" fn lh_login_blocked(limit: &mut LoginLimit, now: u32) -> bool {
    if limit.failures < 5 {
        return false;
    }
    if now.wrapping_sub(limit.since) < 30_000 {
        return true;
    }
    limit.failures = 0;
    false
}

#[no_mangle]
pub extern "C" fn lh_login_result(limit: &mut LoginLimit, valid: bool, now: u32) {
    if valid {
        limit.failures = 0;
    } else {
        limit.failures = limit.failures.saturating_add(1);
        if limit.failures == 5 {
            limit.since = now;
        }
    }
}

#[no_mangle]
pub extern "C" fn lh_session_fresh(now: u32, seen: u32) -> bool {
    now.wrapping_sub(seen) < 12 * 60 * 60 * 1000
}

// The adapter retains the tokens and performs the secret comparisons.
// A single timestamp makes ties deterministic across the millis() wrap.
#[no_mangle]
pub extern "C" fn lh_session_slot(now: u32, seen: &[u32; 4], occupied: u8) -> u8 {
    let mut oldest = 0;
    for i in 0..4 {
        if occupied & (1 << i) == 0 {
            return i as u8;
        }
        if now.wrapping_sub(seen[i]) > now.wrapping_sub(seen[oldest]) {
            oldest = i;
        }
    }
    oldest as u8
}

#[no_mangle]
pub extern "C" fn lh_session_match(now: u32, seen: &[u32; 4], matches: u8) -> i8 {
    for (i, &stamp) in seen.iter().enumerate() {
        if matches & (1 << i) != 0 && lh_session_fresh(now, stamp) {
            return i as i8;
        }
    }
    -1
}

// Boolean fields use 0 for absent, 1 for false, 2 for true and 3 for invalid.
// Preserve the username error precedence and the existing session preference.
#[no_mangle]
pub unsafe extern "C" fn lh_account_options(
    enabled: u8,
    name_present: bool,
    name: *const c_char,
    remember: u8,
    previous: bool,
    remembered: &mut bool,
) -> u8 {
    if !matches!(enabled, 1 | 2)
        || (name_present && name.is_null())
        || (enabled == 2 && (!name_present || !lh_username(name)))
    {
        return 1;
    }
    *remembered = match remember {
        0 => previous,
        1 => false,
        2 => true,
        _ => return 2,
    };
    0
}

// Scan by byte offset. Repeated cookie names retain their original order.
// The caller owns both the input string and all three output indices.
#[no_mangle]
pub unsafe extern "C" fn lh_next_session(
    data: *const u8,
    len: usize,
    pos: &mut usize,
    start: &mut usize,
    end: &mut usize,
) -> bool {
    if data.is_null() {
        return false;
    }
    let bytes = core::slice::from_raw_parts(data, len);
    while *pos < len {
        let from = *pos;
        let to = bytes[from..]
            .iter()
            .position(|b| *b == b';')
            .map_or(len, |n| from + n);
        *pos = to.saturating_add(1);
        let mut a = from;
        let mut b = to;
        while a < b && bytes[a].is_ascii_whitespace() {
            a += 1;
        }
        while b > a && bytes[b - 1].is_ascii_whitespace() {
            b -= 1;
        }
        const NAME: &[u8] = b"LHSESSION=";
        if bytes[a..b].starts_with(NAME) {
            *start = a + NAME.len();
            *end = b;
            return true;
        }
    }
    false
}

#[no_mangle]
pub unsafe extern "C" fn lh_local_mode(mode: *const c_char) -> bool {
    !mode.is_null() && CStr::from_ptr(mode).to_bytes() == b"local"
}

#[repr(u8)]
pub enum NetworkStart {
    Home,
    Local,
    Setup,
}
#[no_mangle]
pub extern "C" fn lh_network_start(local: bool, setup: bool) -> NetworkStart {
    if setup {
        NetworkStart::Setup
    } else if local {
        NetworkStart::Local
    } else {
        NetworkStart::Home
    }
}

// Snapshot only. The HTTP adapter owns the reservation, authentication,
// flash writer and the BLE pause. A validated candidate awaits HTTP commit.
#[repr(C)]
pub struct OtaState {
    prepared: bool,
    uploading: bool,
    succeeded: bool,
    candidate: bool,
}

impl OtaState {
    fn idle(&self) -> bool {
        !self.uploading && !self.succeeded && !self.candidate
    }
}

#[no_mangle]
pub extern "C" fn lh_ota_ready(state: &OtaState, ble_active: bool) -> bool {
    state.prepared && state.idle() && !ble_active
}

#[no_mangle]
pub extern "C" fn lh_ota_can_cancel(state: &OtaState) -> bool {
    state.idle()
}

#[no_mangle]
pub extern "C" fn lh_ota_expired(state: &OtaState, now: u32, start: u32) -> bool {
    state.prepared && !state.uploading && !state.succeeded && now.wrapping_sub(start) >= 60_000
}

#[no_mangle]
pub extern "C" fn lh_ota_can_switch(
    state: &OtaState,
    started: bool,
    ble_paused: bool,
    ble_active: bool,
    restarting: bool,
    portal: bool,
    commissioning: bool,
) -> bool {
    lh_ota_ready(state, ble_active)
        && !started
        && ble_paused
        && !restarting
        && !portal
        && !commissioning
}

// Process the fixed package prefix before the SDK starts an update.
// The adapter retains the SHA-256 verification and flash handles.
#[no_mangle]
pub extern "C" fn lh_ota_header(
    header: &[u8; 64],
    capacity: u32,
    length: &mut u32,
    digest: &mut [u8; 32],
) -> bool {
    const MAGIC: &[u8] = b"LHBRIDGE-ESP32-OTA1";
    if !header.starts_with(MAGIC)
        || header[MAGIC.len()..24]
            .iter()
            .chain(&header[60..])
            .any(|&v| v != 0)
    {
        return false;
    }
    *length = u32::from_le_bytes([header[24], header[25], header[26], header[27]]);
    if *length < 288 || *length > capacity {
        return false;
    }
    digest.copy_from_slice(&header[28..60]);
    true
}

// The slot reader checks the terminating NUL. The streaming receiver
// historically accepts the product bytes alone, including at image end.
const OTA_PRODUCT: &[u8] = b"LHBRIDGE-RUNTIME-V1-ESP32\0";

/// The caller lends a nonempty chunk and the current match state for this call.
/// No flash or hash operation is performed here.
#[no_mangle]
pub unsafe extern "C" fn lh_ota_chunk(
    data: *const u8,
    len: usize,
    expected: u32,
    received: u32,
    matched: &mut u32,
    found: &mut bool,
) -> bool {
    if received > expected || len > (expected - received) as usize {
        return false;
    }
    if *found {
        return true;
    }
    let marker = &OTA_PRODUCT[..OTA_PRODUCT.len() - 1];
    let mut pos = *matched as usize;
    if pos >= marker.len() {
        return false;
    }
    for &byte in core::slice::from_raw_parts(data, len) {
        if byte == marker[pos] {
            pos += 1;
            if pos == marker.len() {
                *found = true;
                pos = 0;
                break;
            }
        } else {
            // The first byte occurs only once in this marker.
            pos = usize::from(byte == marker[0]);
        }
    }
    *matched = pos as u32;
    true
}

#[no_mangle]
pub extern "C" fn lh_image_prefix(image: &[u8; 36], chip: u16, flash: u8) -> bool {
    image[0] == 0xe9
        && u16::from_le_bytes([image[12], image[13]]) == chip
        && (flash == 0 || image[3] >> 4 == flash)
        && image[32..36] == [0x32, 0x54, 0xcd, 0xab]
}

// Input may point into a binary slot without a NUL. The caller has either
// a C string or at least 18 bytes left, so stop at the very first mismatch.
#[no_mangle]
pub unsafe extern "C" fn lh_slot_version(mut p: *const u8) -> bool {
    for field in 0..3 {
        let mut digits = 0;
        while (*p).is_ascii_digit() {
            if digits == 5 {
                return false;
            }
            digits += 1;
            p = p.add(1);
        }
        if digits == 0 || *p != if field == 2 { 0 } else { b'.' } {
            return false;
        }
        if field != 2 {
            p = p.add(1);
        }
    }
    true
}

#[repr(C)]
pub struct LegacyDashboard {
    version: *const c_char,
    etag: *const c_char,
}

/// The adapter provides one verified image chunk plus up to 96 bytes of
/// lookahead. Only start matches in the first 1024 bytes to avoid duplicates.
/// All strings in the legacy table outlive the scan.
#[no_mangle]
pub unsafe extern "C" fn lh_slot_chunk(
    data: *const u8,
    len: usize,
    prefix: *const c_char,
    legacy: *const LegacyDashboard,
    count: usize,
    version: &mut [u8; 18],
    product: &mut bool,
    old_version: &mut *const c_char,
) -> bool {
    let bytes = core::slice::from_raw_parts(data, len);
    let prefix = CStr::from_ptr(prefix).to_bytes();
    let entries = core::slice::from_raw_parts(legacy, count);
    for (i, byte) in bytes.iter().take(1024).enumerate() {
        let tail = &bytes[i..];
        match *byte {
            b'L' => {
                if tail.starts_with(OTA_PRODUCT) {
                    *product = true;
                }
                if let Some(value) = tail.strip_prefix(prefix) {
                    if value.len() >= version.len() && lh_slot_version(value.as_ptr()) {
                        if version[0] != 0 {
                            return false;
                        }
                        for (dst, src) in version.iter_mut().zip(value) {
                            *dst = *src;
                            if *src == 0 {
                                break;
                            }
                        }
                    }
                }
            }
            b'"' if tail.get(65) == Some(&b'"') => {
                for entry in entries {
                    if CStr::from_ptr(entry.etag).to_bytes() == &tail[1..65] {
                        *old_version = entry.version;
                    }
                }
            }
            _ => {}
        }
    }
    true
}

use core::ffi::c_void;
#[repr(C)]
pub struct Transport {
    ctx: *mut c_void,
    now: unsafe extern "C" fn(*mut c_void) -> u32,
    send: unsafe extern "C" fn(*mut c_void, *const u8, usize) -> i32,
    pause: unsafe extern "C" fn(*mut c_void),
    local_page: bool,
    failure: u8, // 1 total deadline, 2 idle deadline, 3 closed, 4 socket error
}

// Callbacks are synchronous. C++ owns the client, the payload and the
// DMA guard. No payload reference survives a callback or a disconnect.
#[no_mangle]
pub unsafe extern "C" fn lh_http_write(
    io: &mut Transport,
    data: *const u8,
    size: usize,
    started: u32,
    chunk: usize,
) -> usize {
    let mut sent = 0;
    io.failure = 0;
    let (total, idle) = if io.local_page {
        (10000, 5000)
    } else {
        (8000, 2500)
    };
    let mut progress = (io.now)(io.ctx);
    while sent < size {
        let now = (io.now)(io.ctx);
        if now.wrapping_sub(started) >= total {
            io.failure = 1;
            break;
        }
        if now.wrapping_sub(progress) >= idle {
            io.failure = 2;
            break;
        }
        let count = (size - sent).min(chunk);
        let written = (io.send)(io.ctx, data.add(sent), count);
        if written > 0 && written as usize <= count {
            sent += written as usize;
            progress = (io.now)(io.ctx);
        } else if written != -1 {
            io.failure = if written == 0 { 3 } else { 4 };
            break;
        }
        if sent == size {
            break;
        }
        (io.pause)(io.ctx);
    }
    sent
}

#[no_mangle]
pub extern "C" fn lh_v1_command(command: &mut [u8; 20], bsid: u32, on: bool) {
    command.fill(0);
    command[0] = 0x12;
    if !on {
        command[1] = 2;
        command[3] = 1;
    }
    command[4..8].copy_from_slice(&bsid.to_le_bytes());
}

#[no_mangle]
pub extern "C" fn lh_v1_echo(value: &[u8; 4]) -> i32 {
    match value {
        [0, 0x12, 0, 0] => 0x100,
        [0, 0x12, 0, 1] => 0x101,
        _ => 0x102,
    }
}

#[no_mangle]
pub extern "C" fn lh_measured_on(observed: i32) -> bool {
    matches!(observed, 0x0b | 1 | 8 | 9)
}

#[no_mangle]
pub extern "C" fn lh_target_confirmed(target: u8, observed: i32) -> bool {
    match (target, observed) {
        (1, 0x100) | (0, 0x101) => true,
        (_, 0x100..) => false,
        (1, _) => observed == 0x0b,
        _ => observed == target as i32,
    }
}

// Both HTTP transports use this state machine. Only the adapter can verify
// the session, update token and origin, finish the digest or commit flash.
#[repr(u8)]
pub enum UploadAction {
    Ignore,
    Begin,
    Feed,
    Finish,
    Cancel,
    Invalid,
    Commit,
    Denied,
}
#[no_mangle]
#[inline(never)]
pub extern "C" fn lh_upload_event(
    s: &OtaState,
    event: u8,
    authorized: bool,
    started: bool,
    paused: bool,
    active: bool,
    owner: bool,
) -> UploadAction {
    use UploadAction::*;
    if !authorized {
        return if event == 4 { Denied } else { Ignore };
    }
    match event {
        0 if !s.prepared || !s.idle() || started || !paused || active => Invalid,
        0 => Begin,
        1 if s.uploading => Feed,
        2 if s.uploading => Finish,
        3 if s.uploading || started => Cancel,
        4 if !s.candidate || !started => Invalid,
        4 if !owner || !s.prepared => Denied,
        4 if s.uploading || s.succeeded => Invalid,
        4 => Commit,
        _ => Ignore,
    }
}
#[no_mangle]
pub extern "C" fn lh_upload_raw_valid(
    binary: bool,
    size: usize,
    capacity: usize,
    header: usize,
) -> bool {
    binary
        && size
            .checked_sub(header)
            .is_some_and(|n| n >= 288 && n <= capacity)
}
