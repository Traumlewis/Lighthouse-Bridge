//! Setup-portal scan results. The radio adapter owns the scan and the HTTP
//! page. Each SSID is borrowed for one option, never kept between requests.
use core::ffi::c_void;

const PREFIX: &[u8] = b"<option value=\"";
const SUFFIX: &[u8] = b"\"></option>";
const MAX_SSID: usize = 32;
const MAX_OPTION: usize = PREFIX.len() + MAX_SSID * 6 + SUFFIX.len();

fn option(name: &[u8], out: &mut [u8; MAX_OPTION]) -> usize {
    out[..PREFIX.len()].copy_from_slice(PREFIX);
    let mut pos = PREFIX.len();
    for byte in name {
        let escaped: &[u8] = match *byte {
            b'&' => b"&amp;",
            b'<' => b"&lt;",
            b'>' => b"&gt;",
            b'"' => b"&quot;",
            _ => core::slice::from_ref(byte),
        };
        out[pos..pos + escaped.len()].copy_from_slice(escaped);
        pos += escaped.len();
    }
    out[pos..pos + SUFFIX.len()].copy_from_slice(SUFFIX);
    pos + SUFFIX.len()
}

#[repr(u8)]
#[derive(Debug, PartialEq)]
pub enum ScanAction {
    Wait,
    Start,
    ReleaseAndStart,
}

#[no_mangle]
pub unsafe extern "C" fn lh_wifi_scan(
    found: i16,
    page: *mut c_void,
    read: unsafe extern "C" fn(u8, *mut u8) -> usize,
    append: unsafe extern "C" fn(*mut c_void, *const u8, usize) -> bool,
) -> ScanAction {
    match found {
        -1 => return ScanAction::Wait,
        ..0 => return ScanAction::Start,
        _ => {}
    }
    let mut name = [0; MAX_SSID];
    let mut row = [0; MAX_OPTION];
    for index in 0..found.min(24) {
        let n = read(index as u8, name.as_mut_ptr());
        if n == 0 || n > MAX_SSID {
            continue;
        }
        let count = option(&name[..n], &mut row);
        // A failed append leaves complete preceding options in the page.
        if !append(page, row.as_ptr(), count) {
            break;
        }
    }
    ScanAction::ReleaseAndStart
}
