//! Synchronous legacy GAP reports. No allocation, no retained host pointers.
use core::{ffi::CStr, slice};

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Entry {
    name: [u8; 48],
    mac: [u8; 18],
    address_type: u8,
    rssi: i32,
}
#[repr(C)]
pub struct Recovery {
    matched: bool,
    seen: bool,
    event_type: u8,
    address_type: u8,
    rssi: i32,
    reports: u32,
}
const _: () =
    assert!(core::mem::size_of::<Entry>() == 72 && core::mem::size_of::<Recovery>() == 12);

fn name(mut data: &[u8]) -> Option<&[u8]> {
    let mut chosen = None;
    while let Some((&len, rest)) = data.split_first() {
        if len == 0 {
            break;
        }
        let (field, next) = rest.split_at_checked(len as usize)?;
        let (&kind, value) = field.split_first()?;
        if kind == 9 || (kind == 8 && chosen.is_none()) {
            chosen = Some(value)
        }
        data = next;
    }
    let value = chosen?;
    (value.starts_with(b"LHB-") || (value.len() >= 10 && value.starts_with(b"HTC BS")))
        .then_some(value)
}
fn mac(address: &[u8; 6]) -> [u8; 18] {
    const HEX: &[u8; 16] = b"0123456789ABCDEF";
    let mut out = [b':'; 18];
    for (pair, &v) in out.chunks_exact_mut(3).zip(address.iter().rev()) {
        pair[0] = HEX[(v >> 4) as usize];
        pair[1] = HEX[(v & 15) as usize];
    }
    out[17] = 0;
    out
}
// Caller supplies capacity initialized slots, and borrows the GAP data only
// until the callback returns. Empty advertising payloads may be null.
#[no_mangle]
pub unsafe extern "C" fn lh_scan_report(
    entries: *mut Entry,
    capacity: usize,
    count: &mut u32,
    truncated: &mut bool,
    address: &[u8; 6],
    kind: u8,
    rssi: i32,
    data: *const u8,
    len: usize,
) {
    if entries.is_null() || data.is_null() || capacity > 16 || *count as usize > capacity {
        return;
    }
    let Some(value) = name(slice::from_raw_parts(data, len)) else {
        return;
    };
    let slots = slice::from_raw_parts_mut(entries, capacity);
    let id = mac(address);
    let n = *count as usize;
    let index = slots[..n].iter().position(|row| row.mac == id).unwrap_or(n);
    let Some(row) = slots.get_mut(index) else {
        *truncated = true;
        return;
    };
    if index == n {
        *count += 1;
    }
    let used = value.len().min(row.name.len() - 1);
    row.name[..used].copy_from_slice(&value[..used]);
    row.name[used] = 0;
    row.mac = id;
    row.address_type = kind;
    row.rssi = rssi;
}
// assigned is a NUL-terminated station MAC. A scan response must never
// overwrite a connectable advertisement from the same station.
#[no_mangle]
pub unsafe extern "C" fn lh_scan_retry(
    state: &mut Recovery,
    assigned: *const core::ffi::c_char,
    address: &[u8; 6],
    kind: u8,
    event: u8,
    rssi: i32,
) {
    state.reports = state.reports.saturating_add(1);
    if assigned.is_null() || CStr::from_ptr(assigned).to_bytes_with_nul() != mac(address) {
        return;
    }
    state.matched = true;
    let connectable = matches!(event, 0 | 1);
    if state.seen && !connectable {
        return;
    }
    state.seen |= connectable;
    state.address_type = kind;
    state.event_type = event;
    state.rssi = rssi;
}

// Publish only a complete scan. The caller locks the snapshot and timestamp.
#[no_mangle]
#[inline(never)]
pub extern "C" fn lh_scan_complete(
    found: &mut [Entry; 16],
    next: &[Entry; 16],
    count: &mut u32,
    truncated: &mut bool,
    finished: &mut u32,
    code: i32,
    n: u32,
    overflow: bool,
    now: u32,
) -> bool {
    if code != 0 || n > 16 {
        return false;
    }
    found.copy_from_slice(next);
    *count = n;
    *truncated = overflow;
    *finished = now;
    true
}

#[no_mangle]
pub extern "C" fn lh_identify_complete(
    found: &[Entry; 16],
    count: u32,
    mac: &[u8; 18],
    name: &mut [u8; 32],
    ok: bool,
    info: bool,
    unsupported: bool,
) -> u8 {
    if !ok {
        return if info {
            1
        } else if unsupported {
            2
        } else {
            3
        };
    }
    if info && name[0] == 0 {
        if let Some(row) = found.iter().take(count as usize).find(|r| r.mac == *mac) {
            let n = row.name.iter().take(31).take_while(|&&v| v != 0).count();
            name[..n].copy_from_slice(&row.name[..n]);
            name[n] = 0;
        }
    }
    0
}
