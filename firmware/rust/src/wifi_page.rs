//! Render trusted setup templates. Substitutions are data, never templates.
use core::ffi::{c_char, c_void, CStr};

#[repr(C)]
pub struct Page {
    template: *const c_char,
    head: *const c_char,
    logo: *const c_char,
    ssid: *const c_char,
    token: *const c_char,
    form: *const c_char,
    error: *const c_char,
}

#[no_mangle]
pub unsafe extern "C" fn lh_wifi_redirect(host: *const u8, len: usize) -> bool {
    host.is_null()
        || !matches!(
            core::slice::from_raw_parts(host, len),
            b"192.168.4.1" | b"192.168.4.1:80"
        )
}

// All seven strings live through both synchronous calls. A null sink measures
// the manual form before any scan results are read or released.
#[no_mangle]
pub unsafe extern "C" fn lh_wifi_page(
    input: &Page,
    sink: *mut c_void,
    append: unsafe extern "C" fn(*mut c_void, *const u8, usize) -> bool,
    networks: unsafe extern "C" fn(*mut c_void),
) -> usize {
    let mut size = 0;
    let mut emit = |bytes: &[u8]| {
        size += bytes.len();
        sink.is_null() || bytes.is_empty() || append(sink, bytes.as_ptr(), bytes.len())
    };
    let mut rest = CStr::from_ptr(input.template).to_bytes();
    let mut resume = None;
    loop {
        while let Some(i) = rest.iter().position(|&b| b == b'%') {
            if !emit(&rest[..i]) {
                return 0;
            }
            rest = &rest[i..];
            if let Some(tail) = rest.strip_prefix(b"%FORM%") {
                if resume.is_some() || !emit(CStr::from_ptr(input.error).to_bytes()) {
                    return 0;
                }
                resume = Some(tail);
                rest = CStr::from_ptr(input.form).to_bytes();
            } else if let Some(tail) = rest.strip_prefix(b"%NETWORKS%") {
                if !sink.is_null() {
                    networks(sink)
                }
                rest = tail;
            } else if let Some(tail) = rest.strip_prefix(b"%SSID%") {
                for b in CStr::from_ptr(input.ssid).to_bytes() {
                    if !emit(match b {
                        b'&' => b"&amp;",
                        b'<' => b"&lt;",
                        b'>' => b"&gt;",
                        b'"' => b"&quot;",
                        _ => core::slice::from_ref(b),
                    }) {
                        return 0;
                    }
                }
                rest = tail;
            } else {
                let (tail, value) = if let Some(t) = rest.strip_prefix(b"%PORTAL_HEAD%") {
                    (t, input.head)
                } else if let Some(t) = rest.strip_prefix(b"%PORTAL_LOGO%") {
                    (t, input.logo)
                } else if let Some(t) = rest.strip_prefix(b"%TOKEN%") {
                    (t, input.token)
                } else {
                    if !emit(b"%") {
                        return 0;
                    }
                    rest = &rest[1..];
                    continue;
                };
                if !emit(CStr::from_ptr(value).to_bytes()) {
                    return 0;
                }
                rest = tail;
            }
        }
        if !emit(rest) {
            return 0;
        }
        match resume.take() {
            Some(tail) => rest = tail,
            None => break,
        }
    }
    size
}

// Compare Origin without allocating a temporary String in the adapter.
#[no_mangle]
pub unsafe extern "C" fn lh_wifi_origin(
    origin: *const u8, n: usize, host: *const u8, len: usize,
) -> bool {
    if n == 0 { return true; }
    if origin.is_null() || host.is_null() || len == 0 { return false; }
    core::slice::from_raw_parts(origin, n).strip_prefix(b"http://")
        == Some(core::slice::from_raw_parts(host, len))
}
