//! Byte-oriented configuration rules shared by the dashboard, NVS and imports.
//! All input strings are borrowed, NUL-terminated C strings. No allocation.
use core::ffi::{c_char, CStr};

// SAFETY: callers supply either null or a readable C string for this call.
// Keep the slice inside the call, including when MAC input aliases output.
unsafe fn bytes<'a>(s: *const c_char) -> &'a [u8] {
    if s.is_null() {
        &[]
    } else {
        CStr::from_ptr(s).to_bytes()
    }
}

#[no_mangle]
pub unsafe extern "C" fn lh_valid_hostname(s: *const c_char) -> bool {
    let v = bytes(s);
    !v.is_empty()
        && v.len() <= 32
        && !v.starts_with(b"-")
        && !v.ends_with(b"-")
        && v.iter()
            .all(|c| c.is_ascii_lowercase() || c.is_ascii_digit() || *c == b'-')
}

#[no_mangle]
pub unsafe extern "C" fn lh_valid_station_name(s: *const c_char) -> bool {
    // Existing station labels accept high bytes without UTF-8 validation.
    let v = bytes(s);
    v.len() <= 40
        && v.iter().any(|&c| c != b' ')
        && !v
            .iter()
            .any(|c| c.is_ascii_control() || br#""\<>&"#.contains(c))
}

#[no_mangle]
pub unsafe extern "C" fn lh_valid_room_name(s: *const c_char) -> bool {
    let v = bytes(s);
    v.len() <= 64
        && v.iter().any(|&c| c != b' ')
        && core::str::from_utf8(v).is_ok_and(|text| !text.chars().any(char::is_control))
}

// out must have 18 writable bytes. Validate before copying so input and
// output may point at the same buffer.
#[no_mangle]
pub unsafe extern "C" fn lh_normalize_mac(s: *const c_char, out: *mut u8) -> bool {
    let v = bytes(s);
    if v.len() != 17 || out.is_null() {
        return false;
    }
    let mut mac = [0u8; 18];
    for (i, &c) in v.iter().enumerate() {
        if i % 3 == 2 {
            if c != b':' {
                return false;
            }
        } else if !c.is_ascii_hexdigit() {
            return false;
        }
        mac[i] = c.to_ascii_uppercase();
    }
    core::ptr::copy_nonoverlapping(mac.as_ptr(), out, mac.len());
    true
}

// The existing parser stores zero for "00000000" and rejects it. Malformed
// inputs leave the caller's uint32_t untouched.
#[no_mangle]
pub unsafe extern "C" fn lh_parse_bsid(s: *const c_char, out: *mut u32) -> bool {
    let v = bytes(s);
    if v.len() != 8 || out.is_null() {
        return false;
    }
    let mut value = 0u32;
    for &c in v {
        let digit = match c {
            b'0'..=b'9' => c - b'0',
            b'a'..=b'f' | b'A'..=b'F' => (c | 32) - b'a' + 10,
            _ => return false,
        };
        value = (value << 4) | u32::from(digit);
    }
    *out = value;
    value != 0
}

// Local slots may be reused. Persistent identities only advance, even when
// the previous owner of a slot is removed. State belongs to the staging pass.
const RETIRED_GROUP: u32 = 5;
const MAX_ID: u32 = 0x7fff_ffff;

#[no_mangle]
pub extern "C" fn lh_reserve_slot(used: &mut u16, id: u32) -> bool {
    if !(1..=16).contains(&id) {
        return false;
    }
    let bit = 1 << (id - 1);
    let available = *used & bit == 0;
    *used |= bit;
    available
}

#[no_mangle]
pub extern "C" fn lh_station_slot(used: &mut u16) -> u32 {
    if *used == u16::MAX {
        return 0;
    }
    let id = used.trailing_ones() + 1;
    *used |= 1 << (id - 1);
    id
}

// Zero is reserved for invalid input. Never replace a supplied invalid
// identity with an automatically generated one.
#[no_mangle]
pub extern "C" fn lh_station_identity(
    next: &mut u32,
    supplied: u32,
    restoring: bool,
    create: bool,
) -> u32 {
    let id = if create {
        if *next == RETIRED_GROUP {
            *next += 1;
        }
        *next
    } else {
        supplied
    };
    if id == 0 || id == RETIRED_GROUP || id > MAX_ID {
        return 0;
    }
    if create || (restoring && *next <= id) {
        *next = id + 1;
    }
    id
}

// Mirrors StationConfig. C++ checks offsets and stride at compile time.
#[repr(C)]
pub struct Station {
    pub(crate) id: u32,
    pub(crate) hue: u32,
    pub(crate) bsid: u32,
    pub(crate) name: [u8; 41],
    pub(crate) mac: [u8; 18],
    pub(crate) address: u8,
    pub(crate) compat: u8,
    pub(crate) off: u8,
}

#[repr(C)]
pub struct Fields {
    name: *const c_char,
    mac: *const c_char,
    bsid: *const c_char,
    off: *const c_char,
    address: i8,
    compat: i8,
    has_bsid: bool,
    has_off: bool,
}

#[repr(u8)]
pub enum FieldError {
    Ok,
    Id,
    Mac,
    Bsid,
    Name,
    Profile,
    Off,
}

// SAFETY: rows is a zero-initialized staging array with IDs already set.
// old is null or a separate live station. All strings are NUL terminated.
// seen contains the original IDs of the count preceding rows.
#[no_mangle]
pub unsafe extern "C" fn lh_station_fields(
    rows: *mut Station,
    count: usize,
    seen: *const u32,
    input_id: u32,
    old: *const Station,
    fields: &Fields,
) -> FieldError {
    use FieldError::*;
    if count >= 16 {
        return Id;
    }
    let (previous, tail) = core::slice::from_raw_parts_mut(rows, count + 1).split_at_mut(count);
    let row = &mut tail[0];
    let old = old.as_ref();
    let name = bytes(fields.name);
    if name.len() >= row.name.len() {
        return Name;
    }
    row.name[..name.len()].copy_from_slice(name);
    if !bytes(fields.mac).is_empty() && !lh_normalize_mac(fields.mac, row.mac.as_mut_ptr()) {
        return Mac;
    }
    if fields.has_bsid {
        if fields.bsid.is_null()
            || (!bytes(fields.bsid).is_empty() && !lh_parse_bsid(fields.bsid, &mut row.bsid))
        {
            return Bsid;
        }
    } else if let Some(old) = old {
        row.bsid = old.bsid;
    }
    if row.bsid != 0 {
        row.address = match fields.address {
            -1 => old
                .filter(|s| {
                    s.bsid != 0 && bytes(s.mac.as_ptr().cast()) == bytes(row.mac.as_ptr().cast())
                })
                .map_or(0, |s| s.address),
            0 | 1 => fields.address as u8,
            _ => return Mac,
        };
    }
    row.compat = match fields.compat {
        -1 => old.map_or(0, |s| s.compat),
        0 | 1 => fields.compat as u8,
        _ => return Profile,
    };
    row.off = if fields.has_off {
        match bytes(fields.off) {
            b"sleep" => 0,
            b"standby" => 2,
            _ => return Off,
        }
    } else {
        old.map_or(0, |s| s.off)
    };
    if row.bsid != 0 {
        row.off = 0;
    }
    for (prior, &id) in previous
        .iter()
        .zip(core::slice::from_raw_parts(seen, count))
    {
        if (input_id != 0 && id == input_id) || prior.hue == row.hue {
            return Id;
        }
        if row.mac[0] != 0 && prior.mac == row.mac {
            return Mac;
        }
        if row.bsid != 0 && prior.bsid == row.bsid {
            return Bsid;
        }
        if prior.name == row.name {
            return Name;
        }
    }
    Ok
}

// During import, only an existing local record can supply an ID. For an
// unassigned station the name distinguishes rows without a BLE address.
#[no_mangle]
pub unsafe extern "C" fn lh_import_id(
    current: &[Station; 16],
    mac: *const c_char,
    bsid: u32,
    name: *const c_char,
) -> u32 {
    let mac = bytes(mac);
    let name = bytes(name);
    current
        .iter()
        .find(|row| {
            row.id != 0
                && row.bsid == bsid
                && CStr::from_bytes_until_nul(&row.mac).is_ok_and(|s| s.to_bytes() == mac)
                && (!mac.is_empty()
                    || CStr::from_bytes_until_nul(&row.name).is_ok_and(|s| s.to_bytes() == name))
        })
        .map_or(0, |row| row.id)
}

// Import only borrows validated JSON strings. A missing BSID is passed as
// an empty string. Never accept an ID from another bridge's backup.
#[no_mangle]
pub unsafe extern "C" fn lh_import_station(
    current: &[Station; 16],
    raw_mac: *const c_char,
    raw_bsid: *const c_char,
    name: *const c_char,
    id: &mut u32,
) -> u8 {
    *id = 0;
    let mut mac = [0u8; 18];
    if raw_mac.is_null() || (*raw_mac != 0 && !lh_normalize_mac(raw_mac, mac.as_mut_ptr())) {
        return 1;
    }
    let mut bsid = 0;
    if raw_bsid.is_null() || (*raw_bsid != 0 && !lh_parse_bsid(raw_bsid, &mut bsid)) {
        return 2;
    }
    *id = lh_import_id(current, mac.as_ptr().cast(), bsid, name);
    0
}
