//! Synchronous status rows. The caller owns all C strings, the frozen row
//! and the bounded writer. A failed write stops serialization immediately.
use core::ffi::{c_char, c_void, CStr};
type Text = *const c_char;
pub(crate) type Sink = unsafe extern "C" fn(*mut c_void, *const u8, usize) -> bool;
type Result = core::result::Result<(), ()>;

#[repr(C)]
pub struct Row {
    name: Text,
    mac: Text,
    off_state: Text,
    requested: Text,
    error: Text,
    command: Text,
    id: u32,
    bsid: u32,
    last_read: u32,
    requested_ms: u32,
    last_sent: u32,
    observed_ms: u32,
    observed: i32,
    ble_error: i32,
    address_type: u8,
    failures: u8,
    compat: bool,
    pending: bool,
    busy: bool,
    reachable: bool,
    reading: bool,
    queued: bool,
    hue_pending: bool,
    sent: bool,
    confirmed: bool,
}

pub(crate) struct Json {
    pub(crate) ctx: *mut c_void,
    pub(crate) sink: Sink,
}
impl Json {
    pub(crate) fn emit(&self, bytes: &[u8]) -> Result {
        if bytes.is_empty() || unsafe { (self.sink)(self.ctx, bytes.as_ptr(), bytes.len()) } {
            Ok(())
        } else {
            Err(())
        }
    }
    pub(crate) fn quoted(&self, bytes: &[u8]) -> Result {
        self.emit(b"\"")?;
        let mut start = 0;
        for (i, &c) in bytes.iter().enumerate() {
            let code = match c {
                b'"' => b'"',
                b'\\' => b'\\',
                b'\n' => b'n',
                b'\r' => b'r',
                b'\t' => b't',
                8 => b'b',
                12 => b'f',
                0..=31 => {
                    let hex = b"0123456789abcdef";
                    self.emit(&bytes[start..i])?;
                    self.emit(&[92, 117, 48, 48, hex[(c >> 4) as usize], hex[(c & 15) as usize]])?;
                    start = i + 1;
                    continue;
                }
                _ => continue,
            };
            self.emit(&bytes[start..i])?;
            self.emit(&[b'\\', code])?;
            start = i + 1;
        }
        self.emit(&bytes[start..])?;
        self.emit(b"\"")
    }
    pub(crate) fn flag(&self, key: &[u8], value: bool) -> Result {
        self.emit(key)?;
        self.emit(if value { b"true" } else { b"false" })
    }
    pub(crate) fn number(&self, key: &[u8], mut n: u32) -> Result {
        self.emit(key)?;
        let mut digits = [0; 10];
        let mut i = digits.len();
        loop {
            i -= 1;
            digits[i] = b'0' + (n % 10) as u8;
            n /= 10;
            if n == 0 {
                break;
            }
        }
        self.emit(&digits[i..])
    }
    pub(crate) fn signed(&self, key: &[u8], n: i32) -> Result {
        self.emit(key)?;
        if n < 0 {
            self.emit(b"-")?;
        }
        self.number(b"", n.unsigned_abs())
    }
    unsafe fn text(&self, key: &[u8], p: Text) -> Result {
        self.emit(key)?;
        if p.is_null() {
            return self.emit(b"null");
        }
        self.quoted(CStr::from_ptr(p).to_bytes())
    }
    unsafe fn station(&self, r: &Row) -> Result {
        self.number(br#"{"id":"#, r.id)?;
        self.text(br#","name":"#, r.name)?;
        self.text(br#","mac":"#, r.mac)?;
        self.flag(br#","alexa_compat":"#, r.compat)?;
        self.text(br#","off_state":"#, r.off_state)?;
        self.flag(br#","configured":"#, !r.mac.is_null() && *r.mac != 0)?;
        self.text(br#","requested":"#, r.requested)?;
        self.flag(br#","pending":"#, r.pending)?;
        self.flag(br#","busy":"#, r.busy)?;
        self.flag(br#","reachable":"#, r.reachable)?;
        let observed = if r.bsid != 0 { -1 } else { r.observed };
        self.emit(br#","observed":"#)?;
        self.quoted(match observed {
            0 => b"sleep",
            2 => b"standby",
            11 => b"on",
            1 | 8 | 9 => b"booting",
            _ => b"unknown",
        })?;
        self.signed(br#","observed_raw":"#, observed)?;
        if r.bsid != 0 {
            self.bsid(r.bsid)?;
            self.emit(br#","last_command":"#)?;
            self.quoted(match r.observed {
                0x100 => b"on",
                0x101 => b"off",
                _ => b"unknown",
            })?;
            self.number(br#","address_type":"#, r.address_type.into())?;
        }
        self.text(br#","error":"#, r.error)?;
        // command is always a status string for detailed snapshots.
        if !r.command.is_null() {
            if r.bsid == 0 {
                self.number(br#","address_type":"#, r.address_type.into())?;
            }
            self.flag(br#","reading":"#, r.reading || r.queued)?;
            self.flag(br#","read_active":"#, r.reading)?;
            self.flag(br#","read_queued":"#, r.queued)?;
            self.number(br#","read_failures":"#, r.failures.into())?;
            self.signed(br#","ble_error":"#, r.ble_error)?;
            self.number(br#","last_read_attempt_ms":"#, r.last_read)?;
            self.number(br#","requested_ms":"#, r.requested_ms)?;
            self.flag(br#","alexa_target_pending":"#, r.hue_pending)?;
            self.flag(br#","command_sent":"#, r.sent)?;
            self.flag(br#","command_confirmed":"#, r.confirmed)?;
            self.text(br#","command_status":"#, r.command)?;
            self.number(br#","last_sent_ms":"#, r.last_sent)?;
            self.number(br#","observed_ms":"#, r.observed_ms)?;
        }
        self.emit(b"}")
    }
}

#[no_mangle]
pub unsafe extern "C" fn lh_status_row(row: *const Row, ctx: *mut c_void, sink: Sink) -> bool {
    Json { ctx, sink }.station(&*row).is_ok()
}
#[no_mangle]
pub unsafe extern "C" fn lh_status_discovery(
    name: Text,
    mac: Text,
    kind: u8,
    rssi: i32,
    ctx: *mut c_void,
    sink: Sink,
) -> bool {
    let j = Json { ctx, sink };
    let write = || -> Result {
        j.text(br#"{"name":"#, name)?;
        j.text(br#","mac":"#, mac)?;
        j.number(br#","address_type":"#, kind.into())?;
        j.signed(br#","rssi":"#, rssi)?;
        j.emit(b"}")
    };
    write().is_ok()
}

#[repr(C)]
pub struct Options {
    discovery: bool,
    details: bool,
    memory: bool,
}

// Match Arduino String comparisons: only an explicit zero suppresses data.
// The C++ adapter passes null for diagnostics on targets without counters.
#[no_mangle]
pub unsafe extern "C" fn lh_status_options(
    discovery: Text,
    details: Text,
    memory: Text,
) -> Options {
    let equals = |p: Text, value: u8| !p.is_null() && CStr::from_ptr(p).to_bytes() == [value];
    Options {
        discovery: !equals(discovery, b'0'),
        details: !equals(details, b'0'),
        memory: equals(memory, b'1'),
    }
}

#[repr(C)]
struct Memory {
    failures: u32,
    wifi_failures: u32,
    dma_failures: u32,
    during_http: u32,
    ble_refusals: u32,
    dma_largest: u32,
    dma_free: u32,
    loop_min: u32,
    worker_min: u32,
}
#[repr(C)]
pub struct Header {
    memory: *const Memory,
    version: Text,
    matter_error: Text,
    ble_error: Text,
    product: Text,
    ssid: Text,
    ip: Text,
    hostname: Text,
    max_stations: u32,
    free_heap: u32,
    largest_heap: u32,
    min_heap: u32,
    free_data: u32,
    largest_data: u32,
    uptime: u32,
    scan_finished: u32,
    matter_ready: bool,
    paired: bool,
    worker: bool,
    ota: bool,
    maintenance: bool,
    local: bool,
    connected: bool,
    scanning: bool,
    truncated: bool,
}
impl Json {
    // Leave the object open for the two streamed arrays.
    unsafe fn prefix(&self, h: &Header) -> Result {
        self.emit(b"{")?;
        if let Some(m) = h.memory.as_ref() {
            self.number(br#""alloc_failures":"#, m.failures)?;
            self.number(br#","alloc_2312":"#, m.wifi_failures)?;
            self.number(br#","alloc_dma":"#, m.dma_failures)?;
            self.number(br#","alloc_during_http":"#, m.during_http)?;
            self.number(br#","ble_memory_refusals":"#, m.ble_refusals)?;
            self.number(br#","dma_largest":"#, m.dma_largest)?;
            self.number(br#","dma_free":"#, m.dma_free)?;
            self.number(br#","loop_stack_min":"#, m.loop_min)?;
            if m.worker_min != u32::MAX {
                self.number(br#","ble_stack_min":"#, m.worker_min)?;
            }
            self.emit(b",")?;
        }
        self.text(br#""version":"#, h.version)?;
        let ready = h.matter_ready && h.worker;
        self.flag(br#","alexa_protocol":"matter","matter_ready":"#, ready)?;
        self.flag(br#","matter_paired":"#, h.paired)?;
        self.text(br#","matter_error":"#, h.matter_error)?;
        self.number(
            br#","poll_interval_ms":15000,"max_stations":"#,
            h.max_stations,
        )?;
        self.flag(br#","ble_worker_available":"#, h.worker)?;
        self.text(br#","ble_startup_error":"#, h.ble_error)?;
        self.flag(br#","ota_supported":"#, h.ota)?;
        self.text(br#","ota_product":"#, h.product)?;
        self.text(br#","setup_ssid":"#, h.ssid)?;
        self.flag(br#","maintenance":"#, h.maintenance)?;
        self.text(br#","ip":"#, h.ip)?;
        self.emit(br#","network_mode":"#)?;
        self.quoted(if h.local { b"local" } else { b"home" })?;
        self.text(br#","hostname":"#, h.hostname)?;
        self.flag(br#","wifi_connected":"#, h.connected)?;
        self.flag(br#","alexa_started":"#, ready)?;
        self.number(br#","free_heap":"#, h.free_heap)?;
        self.number(br#","largest_free_block":"#, h.largest_heap)?;
        self.number(br#","min_free_heap":"#, h.min_heap)?;
        self.number(br#","free_data_heap":"#, h.free_data)?;
        self.number(br#","largest_data_block":"#, h.largest_data)?;
        self.number(br#","uptime_ms":"#, h.uptime)?;
        self.flag(br#","scanning":"#, h.scanning)?;
        self.number(br#","scan_finished_ms":"#, h.scan_finished)?;
        self.flag(br#","scan_truncated":"#, h.truncated)?;
        self.emit(b",")
    }
}

#[no_mangle]
pub unsafe extern "C" fn lh_status_prefix(h: *const Header, ctx: *mut c_void, sink: Sink) -> bool {
    Json { ctx, sink }.prefix(&*h).is_ok()
}

// Synchronous HTTP replies. A null reason is only valid for acceptance.
// The adapter commits headers only after the complete body fits.
#[no_mangle]
pub unsafe extern "C" fn lh_api_reply(
    ctx: *mut c_void,
    sink: Sink,
    status: i32,
    reason: Text,
) -> bool {
    let json = Json { ctx, sink };
    if reason.is_null() {
        return status == 202 && json.emit(br#"{"accepted":true}"#).is_ok();
    }
    json.emit(br#"{"error":"#).is_ok()
        && json.quoted(CStr::from_ptr(reason).to_bytes()).is_ok()
        && json.emit(b"}").is_ok()
}

impl Json {
    fn bsid(&self, value: u32) -> Result {
        let mut hex = [0; 8];
        for (i, d) in hex.iter_mut().enumerate() {
            *d = b"0123456789ABCDEF"[((value >> (28 - 4 * i)) & 15) as usize];
        }
        self.emit(br#","bsid":"#)?;
        self.quoted(&hex)
    }
    fn configuration(
        &self,
        rows: &[crate::config::Station],
        next: u32,
        storage: bool,
        bundled: bool,
    ) -> Result {
        if !bundled {
            if storage {
                self.number(br#"{"next_id":"#, next)?;
            } else {
                self.emit(br#"{"saved":true,"restarting":true"#)?;
            }
        }
        self.emit(br#","stations":["#)?;
        let mut first = true;
        for row in rows.iter().filter(|row| row.id != 0) {
            if !first {
                self.emit(b",")?;
            }
            first = false;
            self.number(br#"{"id":"#, row.id)?;
            if storage {
                self.number(br#","hue_id":"#, row.hue)?;
            }
            self.emit(br#","name":"#)?;
            self.quoted(
                CStr::from_bytes_until_nul(&row.name)
                    .map_err(|_| ())?
                    .to_bytes(),
            )?;
            self.emit(br#","mac":"#)?;
            self.quoted(
                CStr::from_bytes_until_nul(&row.mac)
                    .map_err(|_| ())?
                    .to_bytes(),
            )?;
            if !storage || row.compat != 0 {
                self.flag(br#","alexa_compat":"#, row.compat != 0)?;
            }
            if !storage || row.off != 0 {
                self.emit(br#","off_state":"#)?;
                self.quoted(match row.off {
                    1 => b"on",
                    2 => b"standby",
                    _ => b"sleep",
                })?;
            }
            if row.bsid != 0 {
                self.bsid(row.bsid)?;
                self.number(br#","address_type":"#, row.address.into())?;
            }
            self.emit(b"}")?;
        }
        self.emit(b"]}")
    }
}

// SAFETY: C++ lends all 16 initialized slots until the last synchronous
// write returns. The sink cannot change the staged rows.
#[no_mangle]
pub unsafe extern "C" fn lh_configuration(
    ctx: *mut c_void,
    sink: Sink,
    rows: &[crate::config::Station; 16],
    next: u32,
    storage: bool,
    bundled: bool,
) -> bool {
    Json { ctx, sink }
        .configuration(rows, next, storage, bundled)
        .is_ok()
}

impl Json {
    unsafe fn settings(
        &self,
        rows: &[crate::config::Station; 16],
        next: u32,
        room: Text,
        device: Text,
        buttons: &[crate::buttons::Binding; 2],
        storage: bool,
    ) -> Result {
        if storage {
            self.number(br#"{"next_id":"#, next)?;
        } else {
            self.emit(br#"{"version":1"#)?;
        }
        self.text(br#","room_name":"#, room)?;
        self.text(br#","device_name":"#, device)?;
        self.emit(br#","buttons":["#)?;
        for (i, b) in buttons.iter().enumerate() {
            if i != 0 {
                self.emit(b",")?;
            }
            self.signed(br#"{"pin":"#, i32::from(b.pin))?;
            self.emit(br#","action":"#)?;
            self.quoted(match b.action {
                1 => b"all_on",
                2 => b"all_off",
                _ => b"disabled",
            })?;
            self.emit(b"}")?;
        }
        self.emit(b"]")?;
        self.configuration(rows, next, storage, true)
    }
}

// Caller lends the complete snapshot for this synchronous write.
#[no_mangle]
pub unsafe extern "C" fn lh_settings(
    ctx: *mut c_void,
    sink: Sink,
    rows: &[crate::config::Station; 16],
    next: u32,
    room: Text,
    device: Text,
    buttons: &[crate::buttons::Binding; 2],
    storage: bool,
) -> bool {
    Json { ctx, sink }
        .settings(rows, next, room, device, buttons, storage)
        .is_ok()
}

#[path = "serial.rs"]
mod serial;
