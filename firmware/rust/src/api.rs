//! Native HTTP routing. IDs index the adapter's handler array. The setup
//! listener and the operational listener have disjoint bindings.
use core::{
    ffi::{c_char, CStr},
    slice,
};

const GET: u8 = 7;
const POST: u8 = 8;
const PUBLIC: u8 = 0;
const KEY: u8 = 1;
const ADMIN: u8 = 2;
const BOOTSTRAP: u8 = 3;
const JSON: u8 = 4;
// Upload authorization is checked on the streaming path and again at
// commit, where a failed check must also release the reservation.
const UPLOAD: u8 = 8;
type Route = (&'static [u8], u8, u8);
const API: &[Route] = &[
    (b"/", GET, PUBLIC),
    (b"/api/login", GET, PUBLIC),
    (b"/api/login", POST, JSON),
    (b"/api/account", GET, BOOTSTRAP),
    (b"/api/logout", POST, BOOTSTRAP | JSON),
    (b"/api/password", POST, BOOTSTRAP | JSON),
    (b"/api/status", GET, KEY),
    (b"/api/power", POST, KEY | JSON),
    (b"/api/scan", POST, KEY | JSON),
    (b"/api/refresh", POST, KEY | JSON),
    (b"/api/config", POST, KEY | JSON),
    (b"/api/wifi", POST, KEY | JSON),
    (b"/api/network", POST, ADMIN | JSON),
    (b"/api/device", POST, ADMIN | JSON),
    (b"/api/username", POST, ADMIN | JSON),
    (b"/api/key", POST, ADMIN | JSON),
    (b"/api/buttons", GET, ADMIN),
    (b"/api/buttons", POST, ADMIN | JSON),
    (b"/api/remote", POST, ADMIN | JSON),
    (b"/api/identify", GET, ADMIN),
    (b"/api/identify", POST, ADMIN | JSON),
    (b"/api/station-info", GET, ADMIN),
    (b"/api/station-info", POST, ADMIN | JSON),
    (b"/api/matter", GET, ADMIN),
    (b"/api/matter/commissioning", POST, ADMIN | JSON),
    (b"/api/ota", GET, ADMIN),
    (b"/api/ota", POST, UPLOAD),
    (b"/api/ota/slot", GET, ADMIN),
    (b"/api/ota/slot", POST, ADMIN | JSON),
    (b"/api/ota/prepare", POST, ADMIN | JSON),
    (b"/api/ota/cancel", POST, ADMIN | JSON),
    (b"/api/room", POST, ADMIN | JSON),
    (b"/api/maintenance", POST, ADMIN | JSON),
    (b"/api/configuration-backup", GET, ADMIN),
    (b"/api/configuration-backup", POST, ADMIN | JSON),
];
const SETUP: &[Route] = &[
    (b"/", GET, PUBLIC),
    (b"/wifi-portal.css", GET, PUBLIC),
    (b"/wifi-portal.js", GET, PUBLIC),
    (b"/wifi", GET, PUBLIC),
    (b"/wifisave", POST, PUBLIC),
    (b"/local", GET, PUBLIC),
    (b"/local", POST, PUBLIC),
    (b"/info", GET, PUBLIC),
    (b"/exit", GET, PUBLIC),
];
fn routes(setup: bool) -> &'static [Route] {
    if setup {
        SETUP
    } else {
        API
    }
}
#[no_mangle]
pub extern "C" fn lh_api_count(setup: bool) -> usize {
    routes(setup).len()
}

fn lookup(setup: bool, method: u8, path: &[u8]) -> (u8, u8) {
    let mut missing = PUBLIC;
    for (i, &(name, m, policy)) in routes(setup).iter().enumerate() {
        if path != name {
            continue;
        }
        if m == method {
            return (i as u8, policy);
        }
        // Preserve the existing wrong-method responses, including private
        // maintenance paths and the two asynchronous BLE job endpoints.
        if !setup {
            missing = match name {
                b"/api/room" | b"/api/maintenance" | b"/api/configuration-backup" => ADMIN,
                b"/" | b"/api/identify" | b"/api/station-info" | b"/api/remote" => PUBLIC,
                _ => KEY,
            }
        }
    }
    (255, missing)
}

#[no_mangle]
pub unsafe extern "C" fn lh_api_route(
    setup: bool,
    method: u8,
    path: *const u8,
    len: usize,
    gate: &mut u8,
) -> u8 {
    let (id, policy) = lookup(setup, method, slice::from_raw_parts(path, len));
    *gate = policy;
    id
}

// Session codes: absent, bootstrap, signed in. Headers are inspected only
// after the credential check to keep the original error precedence.
#[no_mangle]
pub extern "C" fn lh_api_access(gate: u8, session: u8, key: bool, origin: bool, json: bool) -> u16 {
    if gate == UPLOAD {
        return 0;
    }
    if gate & 3 != 0 {
        match session {
            2 => (),
            1 if gate & 3 == BOOTSTRAP => (),
            1 => return 428,
            0 if gate & 3 == KEY && key => (),
            _ => return 401,
        }
    }
    if gate & JSON != 0 {
        if !origin {
            return 403;
        }
        if !json {
            return 415;
        }
    }
    0
}

struct Header<'a> {
    buf: &'a mut [u8],
    len: usize,
}
impl Header<'_> {
    fn add(&mut self, s: &[u8]) -> Option<()> {
        self.buf
            .get_mut(self.len..self.len + s.len())?
            .copy_from_slice(s);
        self.len += s.len();
        Some(())
    }
    fn number(&mut self, mut n: u32) -> Option<()> {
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
        self.add(&digits[i..])
    }
    fn render(&mut self, code: u32, mime: &[u8], len: u32) -> Option<usize> {
        self.add(b"HTTP/1.1 ")?;
        self.number(code)?;
        self.add(match code {
            0..=299 => b" OK",
            304 => b" Not Modified",
            _ => b" Error",
        })?;
        self.add(b"\r\nConnection: close\r\nContent-Type: ")?;
        self.add(mime)?;
        if code != 304 {
            self.add(b"\r\nContent-Length: ")?;
            self.number(len)?;
        }
        self.add(b"\r\n\0")?;
        Some(self.len - 1)
    }
}
#[no_mangle]
pub unsafe extern "C" fn lh_api_header(
    buf: *mut u8,
    cap: usize,
    code: u32,
    mime: *const c_char,
    len: u32,
) -> usize {
    Header {
        buf: slice::from_raw_parts_mut(buf, cap),
        len: 0,
    }
    .render(code, CStr::from_ptr(mime).to_bytes(), len)
    .unwrap_or(0)
}

#[cfg(test)]
mod tests {
    extern crate std;
    use super::*;
    use std::format;
    #[test]
    fn bindings() {
        for setup in [true, false] {
            let table = routes(setup);
            assert!(table.len() <= 40);
            for (i, &(path, method, gate)) in table.iter().enumerate() {
                assert_eq!(lookup(setup, method, path), (i as u8, gate));
                if path != b"/" {
                    assert_eq!(lookup(!setup, method, path).0, 255)
                }
                assert_eq!(lookup(setup, 19, path).0, 255);
                if method == POST && !setup && gate != UPLOAD {
                    assert_ne!(gate & JSON, 0)
                }
            }
        }
        assert_eq!(lookup(false, GET, b"/api/maintenance"), (255, ADMIN));
        assert_eq!(lookup(false, POST, b"/api/status"), (255, KEY));
        assert_eq!(lookup(false, GET, b"/api/status/"), (255, PUBLIC));
    }
    #[test]
    fn credentials() {
        for &(path, method, g) in API {
            for s in 0..=2 {
                for key in [false, true] {
                    for origin in [false, true] {
                        for json in [false, true] {
                            let public = matches!(path, b"/" | b"/api/login");
                            let bootstrap =
                                matches!(path, b"/api/password" | b"/api/logout" | b"/api/account");
                            let api = matches!(
                                path,
                                b"/api/config"
                                    | b"/api/power"
                                    | b"/api/refresh"
                                    | b"/api/scan"
                                    | b"/api/status"
                                    | b"/api/wifi"
                            );
                            let expected = if path == b"/api/ota" && method == POST {
                                0
                            } else if !public && s == 0 && !(api && key) {
                                401
                            } else if !public && s == 1 && !bootstrap {
                                428
                            } else if method == POST && !origin {
                                403
                            } else if method == POST && !json {
                                415
                            } else {
                                0
                            };
                            assert_eq!(lh_api_access(g, s, key, origin, json), expected);
                        }
                    }
                }
            }
        }
    }
    #[test]
    fn response() {
        for code in [200, 202, 304, 401, 503] {
            for len in [0, 1, 12345, u32::MAX] {
                let mut buf = [0; 160];
                let n = unsafe {
                    lh_api_header(
                        buf.as_mut_ptr(),
                        160,
                        code,
                        c"application/json".as_ptr(),
                        len,
                    )
                };
                let status = if code < 300 {
                    "OK"
                } else if code == 304 {
                    "Not Modified"
                } else {
                    "Error"
                };
                let mut expected=format!("HTTP/1.1 {code} {status}\r\nConnection: close\r\nContent-Type: application/json\r\n");
                if code != 304 {
                    expected.push_str(&format!("Content-Length: {len}\r\n"))
                }
                assert_eq!(&buf[..n], expected.as_bytes());
                assert_eq!(
                    unsafe {
                        lh_api_header(buf.as_mut_ptr(), n, code, c"application/json".as_ptr(), len)
                    },
                    0
                );
            }
        }
    }
}
