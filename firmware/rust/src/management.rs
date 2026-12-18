//! Boot configuration and maintenance policy. Hardware calls stay in the adapter.
use super::config::{lh_valid_hostname, lh_valid_room_name};
use core::ffi::{c_char, c_void};

#[no_mangle]
pub unsafe extern "C" fn lh_bundle_names(owner: *const c_char, device: *const c_char) -> bool {
    lh_import_names(owner, device) == 0
}

#[no_mangle]
pub unsafe extern "C" fn lh_import_names(owner: *const c_char, device: *const c_char) -> u8 {
    if owner.is_null() || (*owner != 0 && !lh_valid_room_name(owner)) {
        return 1;
    }
    if device.is_null() || (*device != 0 && !lh_valid_hostname(device)) {
        return 2;
    }
    0
}

// Both output fields hold a terminated 32-byte device label.
#[repr(C)]
pub struct Names {
    ap: [u8; 33],
    host: [u8; 33],
}
#[no_mangle]
pub unsafe extern "C" fn lh_device_names(
    custom: *const c_char,
    mac: &[u8; 6],
    out: &mut Names,
) -> bool {
    out.ap.fill(0);
    out.host.fill(0);
    if lh_valid_hostname(custom) {
        let s = core::ffi::CStr::from_ptr(custom).to_bytes();
        out.ap[..s.len()].copy_from_slice(s);
        out.host = out.ap;
        return true;
    }
    let a = b"Lighthouse-Bridge-Setup-";
    let h = b"lighthouse-bridge-";
    out.ap[..a.len()].copy_from_slice(a);
    out.host[..h.len()].copy_from_slice(h);
    for i in 0..6 {
        let byte = mac[3 + i / 2];
        let digit = if i % 2 == 0 { byte >> 4 } else { byte & 15 };
        let c = b"0123456789ABCDEF"[digit as usize];
        out.ap[a.len() + i] = c;
        out.host[h.len() + i] = c.to_ascii_lowercase();
    }
    false
}

#[no_mangle]
pub extern "C" fn lh_auth_record(salt: usize, hash: usize, remembered: usize) -> u8 {
    if salt != 32 || hash != 64 {
        0
    } else if remembered == 64 {
        2
    } else {
        1
    }
}

#[no_mangle]
pub extern "C" fn lh_reset_key(key: &[u8; 24]) -> bool {
    key.iter()
        .all(|c| c.is_ascii_digit() || matches!(c, b'a'..=b'f'))
}

#[no_mangle]
pub unsafe extern "C" fn lh_device_action(
    action: *const c_char,
    n: usize,
    fields: usize,
    confirmed: bool,
    key_ok: bool,
) -> u8 {
    if action.is_null() {
        return 3;
    }
    match core::slice::from_raw_parts(action.cast::<u8>(), n) {
        b"restart" if fields == 1 => 0,
        b"factory_preview" if fields == 1 => 1,
        b"factory_reset" if !confirmed => 4,
        b"factory_reset" if fields != 3 || !key_ok => 5,
        b"factory_reset" => 2,
        _ => 3,
    }
}
#[no_mangle]
pub extern "C" fn lh_preview_fresh(now: u32, shown: u32) -> bool {
    now.wrapping_sub(shown) < 300000
}
#[no_mangle]
pub extern "C" fn lh_restart_ready(now: u32, accepted: u32, idle: bool, active: bool) -> bool {
    now.wrapping_sub(accepted) >= 1500 && (!idle || !active)
}

// Read returns 0 on error, 1 for normal boot, 2 for a durable reset request.
// All later stages must succeed, in order. Never erase on a read error.
#[no_mangle]
pub extern "C" fn lh_reset_boot(
    ctx: *mut c_void,
    op: extern "C" fn(*mut c_void, u8) -> u8,
) -> bool {
    match op(ctx, 0) {
        1 => true,
        2 => op(ctx, 1) == 1 && op(ctx, 2) == 1 && op(ctx, 3) == 1,
        _ => false,
    }
}
