//! Local radio API decisions. C++ authenticates and owns the
//! lock and worker. Nothing here opens a connection or retains a pointer.
use core::ffi::{c_char, CStr};

#[repr(C)]
pub struct Power {
    slot: i32,
    target: u8,
    configured_off: bool,
}

#[repr(u8)]
pub enum PowerResult {
    Accepted,
    InvalidState,
    InvalidStation,
    Legacy,
    InvalidJson,
}

// Inputs are null or borrowed C strings from the live JSON document.
// The adapter supplies zero for a non-integer station. Only "all" can
// produce the group sentinel. On failure the output remains untouched.
#[no_mangle]
pub unsafe extern "C" fn lh_power_plan(
    state: *const c_char,
    station: *const c_char,
    number: i32,
    limit: i32,
    out: &mut Power,
) -> PowerResult {
    let bytes = |p: *const c_char| (!p.is_null()).then(|| CStr::from_ptr(p).to_bytes());
    plan(bytes(state), bytes(station), number, limit, out)
}

fn plan(
    state: Option<&[u8]>,
    station: Option<&[u8]>,
    number: i32,
    limit: i32,
    out: &mut Power,
) -> PowerResult {
    let (target, configured_off) = match state.unwrap_or_default() {
        b"off" => (0, true),
        b"sleep" => (0, false),
        b"on" => (1, false),
        b"standby" => (2, false),
        _ => return PowerResult::InvalidState,
    };
    let slot = if let Some(value) = station {
        if value != b"all" {
            return PowerResult::InvalidStation;
        }
        -1
    } else if (1..=limit).contains(&number) {
        number
    } else {
        return PowerResult::InvalidStation;
    };
    *out = Power {
        slot,
        target,
        configured_off,
    };
    PowerResult::Accepted
}

#[repr(u8)]
pub enum Scan {
    Busy,
    Existing,
    Queue,
}

#[no_mangle]
pub extern "C" fn lh_scan_plan(paused: bool, ota: bool, active: bool, pending: bool) -> Scan {
    if paused || ota {
        Scan::Busy
    } else if active || pending {
        Scan::Existing
    } else {
        Scan::Queue
    }
}

// Both arrays contain exactly 16 entries in storage order, including holes.
// The caller holds the state lock. Never discard an already queued read.
#[no_mangle]
pub extern "C" fn lh_refresh(configured: &[bool; 16], pending: &mut [bool; 16]) {
    for (slot, &enabled) in pending.iter_mut().zip(configured) {
        *slot |= enabled;
    }
}

// Borrow the dashboard's flat object directly. Leave other JSON shapes,
// extension fields and escaped strings to the compatibility decoder.
struct Input<'a>(&'a [u8]);
impl<'a> Input<'a> {
    fn space(&mut self) {
        while matches!(self.0.first(), Some(b' ' | 9 | 10 | 13)) {
            self.0 = &self.0[1..];
        }
    }
    fn take(&mut self, byte: u8) -> bool {
        self.space();
        if self.0.first() != Some(&byte) {
            return false;
        }
        self.0 = &self.0[1..];
        true
    }
    fn string(&mut self) -> Option<&'a [u8]> {
        if !self.take(b'"') {
            return None;
        }
        let n = self
            .0
            .iter()
            .position(|&b| b == b'"' || b == b'\\' || b < 32)?;
        let value = &self.0[..n];
        self.0 = self.0[n..].strip_prefix(b"\"")?;
        Some(value)
    }
    fn parse(&mut self, limit: i32, out: &mut Power) -> Option<PowerResult> {
        if !self.take(b'{') {
            return None;
        }
        let (mut state, mut station, mut number) = (None, None, None);
        loop {
            let key = self.string()?;
            if !self.take(b':') {
                return None;
            }
            match key {
                b"state" if state.is_none() => state = Some(self.string()?),
                b"station" if station.is_none() && number.is_none() => {
                    self.space();
                    if self.0.first().is_some_and(u8::is_ascii_digit) {
                        let mut n = 0i32;
                        let zero = self.0[0] == b'0';
                        while let Some(&b @ b'0'..=b'9') = self.0.first() {
                            // A nine-digit prefix already exceeds every station ID.
                            if n <= 100_000_000 {
                                n = n * 10 + (b - b'0') as i32;
                            }
                            self.0 = &self.0[1..];
                            if zero {
                                break;
                            }
                        }
                        number = Some(n);
                    } else {
                        station = Some(self.string()?);
                    }
                }
                b"station" | b"state" => return Some(PowerResult::InvalidJson),
                _ => return None,
            }
            if self.take(b'}') {
                break;
            }
            if !self.take(b',') {
                return None;
            }
        }
        self.space();
        if !self.0.is_empty() {
            return Some(PowerResult::InvalidJson);
        }
        Some(plan(state, station, number.unwrap_or(0), limit, out))
    }
}

// The caller keeps the body alive for this call and provides a separate output.
#[no_mangle]
pub unsafe extern "C" fn lh_power_json(
    data: *const u8,
    len: usize,
    limit: i32,
    out: &mut Power,
) -> PowerResult {
    Input(core::slice::from_raw_parts(data, len))
        .parse(limit, out)
        .unwrap_or(PowerResult::Legacy)
}
