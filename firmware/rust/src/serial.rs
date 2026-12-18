//! USB protocol. The foreground adapter owns input state and frozen snapshots.
use super::{c_void, Json, Result, Sink, Text};

#[repr(C)]
pub struct Line {
    data: [u8; 21],
    used: u8,
}
#[no_mangle]
pub extern "C" fn lh_serial_byte(line: &mut Line, c: u8) -> u8 {
    match c {
        b'\r' => 0,
        b'\n' => {
            let n = line.used as usize;
            line.used = 0;
            match line.data.get(..n) {
                Some(b"LH_INFO") => 1,
                Some(b"LH_WIFI_INFO") => 2,
                Some(b"LH_MATTER_INFO") => 3,
                Some(b"LH_RESET_WEB_PASSWORD") => 4,
                _ => 0,
            }
        }
        _ => {
            if let Some(slot) = line.data.get_mut(line.used as usize) {
                *slot = c;
            }
            line.used = line.used.saturating_add(1);
            0
        }
    }
}

#[repr(C)]
pub struct Device {
    key: Text,
    ssid: Text,
    url: Text,
    connected: bool,
    password: bool,
    local: bool,
}
#[repr(C)]
pub struct Wifi {
    mode: u32,
    error: i32,
    auth: i32,
    cipher: i32,
    channel: u32,
    clients: u32,
    joins: u32,
    leaves: u32,
    reason: u32,
    free: u32,
    largest: u32,
    setup: bool,
    key: bool,
    name: bool,
    pmf: bool,
}
#[repr(C)]
pub struct Station {
    id: u32,
    raw: i32,
    ms: u32,
    command: Text,
    name: [u8; 41],
    reachable: bool,
}
#[repr(C)]
pub struct Matter {
    bridge: Text,
    phase: Text,
    window_error: Text,
    error: Text,
    code: Text,
    quiet: u32,
    uptime: u32,
    count: u32,
    local: bool,
    connected: bool,
    ready: bool,
    paired: bool,
    open: bool,
    pending: bool,
    rows: [Station; 16],
}
impl Json {
    fn network(&self, local: bool) -> Result {
        self.emit(br#","network_mode":"#)?;
        self.quoted(if local { b"local" } else { b"home" })
    }
    unsafe fn device_info(&self, d: &Device) -> Result {
        self.text(br#","api_key":"#, d.key)?;
        self.text(br#","setup_ssid":"#, d.ssid)?;
        self.flag(br#","wifi_connected":"#, d.connected)?;
        self.flag(br#","password_set":"#, d.password)?;
        self.network(d.local)?;
        self.text(br#","url":"#, d.url)
    }
    fn wifi_info(&self, w: &Wifi) -> Result {
        self.number(br#","mode":"#, w.mode)?;
        self.flag(br#","setup_boot":"#, w.setup)?;
        self.signed(br#","ap_config_error":"#, w.error)?;
        self.flag(br#","key_matches":"#, w.key)?;
        self.flag(br#","name_matches":"#, w.name)?;
        self.signed(br#","auth":"#, w.auth)?;
        self.signed(br#","cipher":"#, w.cipher)?;
        self.number(br#","channel":"#, w.channel)?;
        self.flag(br#","pmf_required":"#, w.pmf)?;
        self.number(br#","clients":"#, w.clients)?;
        self.number(br#","joins":"#, w.joins)?;
        self.number(br#","leaves":"#, w.leaves)?;
        self.number(br#","last_reason":"#, w.reason)?;
        self.number(br#","free_data_heap":"#, w.free)?;
        self.number(br#","largest_data_block":"#, w.largest)
    }
    unsafe fn usb_station(&self, s: &Station, first: bool) -> Result {
        self.number(
            if first {
                br#","station_id":"#
            } else {
                br#"{"id":"#
            },
            s.id,
        )?;
        self.emit(if first {
            br#","station_name":"#
        } else {
            br#","name":"#
        })?;
        self.quoted(&s.name[..s.name.iter().position(|&b| b == 0).ok_or(())?])?;
        self.flag(br#","reachable":"#, s.reachable)?;
        self.signed(br#","observed_raw":"#, s.raw)?;
        self.number(br#","observed_ms":"#, s.ms)?;
        self.text(br#","command_status":"#, s.command)
    }
    unsafe fn matter_info(&self, m: &Matter) -> Result {
        self.emit(br#","engine":"rs-matter""#)?;
        self.network(m.local)?;
        self.text(br#","bridge_name":"#, m.bridge)?;
        self.flag(br#","wifi_connected":"#, m.connected)?;
        self.flag(br#","ready":"#, m.ready)?;
        self.flag(br#","paired":"#, m.paired)?;
        self.flag(br#","commissioning_open":"#, m.open)?;
        self.flag(br#","commissioning_pending":"#, m.pending)?;
        if m.quiet != 0 {
            self.number(br#","commissioning_quiet_ms":"#, m.quiet)?;
        }
        self.text(br#","startup_phase":"#, m.phase)?;
        self.text(br#","commissioning_error":"#, m.window_error)?;
        self.text(br#","error":"#, m.error)?;
        let show = !m.paired
            && m.ready
            && m.open
            && !m.pending
            && !m.window_error.is_null()
            && *m.window_error == 0;
        self.text(
            br#","pairing_code":"#,
            if show { m.code } else { core::ptr::null() },
        )?;
        let rows = m.rows.get(..m.count as usize).ok_or(())?;
        if let Some(s) = rows.first() {
            self.usb_station(s, true)?;
        } else {
            self.emit(br#","station_id":0,"station_name":"","reachable":false,"observed_raw":-1"#)?;
        }
        self.emit(br#","stations":["#)?;
        for (i, s) in rows.iter().enumerate() {
            if i > 0 {
                self.emit(b",")?;
            }
            self.usb_station(s, false)?;
            self.emit(b"}")?;
        }
        self.emit(b"]")?;
        self.number(br#","uptime_ms":"#, m.uptime)
    }
}

#[no_mangle]
pub unsafe extern "C" fn lh_serial_json(
    kind: u8,
    version: Text,
    data: *const c_void,
    ctx: *mut c_void,
    sink: Sink,
) -> bool {
    let j = Json { ctx, sink };
    let write = || -> Result {
        let label: &[u8] = match kind {
            1 => b"LH_INFO ",
            2 => b"LH_WIFI_INFO ",
            3 => b"LH_MATTER_INFO ",
            _ => return Err(()),
        };
        j.emit(label)?;
        j.text(br#"{"protocol":1,"version":"#, version)?;
        match kind {
            1 => j.device_info(&*data.cast())?,
            2 => j.wifi_info(&*data.cast())?,
            _ => j.matter_info(&*data.cast())?,
        }
        j.emit(b"}")
    };
    !data.is_null() && write().is_ok()
}
