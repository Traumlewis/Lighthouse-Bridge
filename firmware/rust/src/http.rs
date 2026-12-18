//! One HTTP/1.x request per socket. Borrow input only during each callback.
//! C++ dispatches the selected handler after this stack frame is gone.
use core::ffi::c_void;
type Read = extern "C" fn(*mut c_void, *mut u8, usize) -> usize;
// Shared with RustHttpServer::event. Fields 0..6 follow FIELDS. The
// transfer events share the START/WRITE/END/ABORT order of the OTA adapter.
const GET: u8 = 7;
const POST: u8 = 8;
const BODY: u8 = 12;
const RAW_START: u8 = 13;
const WRITE: u8 = 14;
const END: u8 = 15;
const ABORT: u8 = 16;
const FILE_START: u8 = 17;
const CONTINUE: u8 = 18;
const UNKNOWN: u8 = 19;
const RESERVE: u8 = 20;
type Event = extern "C" fn(*mut c_void, u8, *const u8, usize) -> bool;
type Result<T> = core::result::Result<T, u16>;
const FIELDS: [&[u8]; 7] = [
    b"Host",
    b"X-API-Key",
    b"Origin",
    b"Content-Type",
    b"Cookie",
    b"X-OTA-Token",
    b"If-None-Match",
];
struct Input {
    ctx: *mut c_void,
    read: Read,
    event: Event,
    buf: [u8; 512],
    pos: usize,
    end: usize,
    remaining: usize,
}
fn split(s: &[u8], c: u8) -> Option<(&[u8], &[u8])> {
    let i = s.iter().position(|v| *v == c)?;
    Some((&s[..i], &s[i + 1..]))
}
fn check(cond: bool) -> Result<()> {
    if cond {
        Ok(())
    } else {
        Err(400)
    }
}
fn emit(ctx: *mut c_void, f: Event, tag: u8, b: &[u8]) -> Result<()> {
    if f(ctx, tag, b.as_ptr(), b.len()) {
        Ok(())
    } else {
        Err(503)
    }
}
impl Input {
    fn fill(&mut self) -> Result<()> {
        if self.pos == self.end {
            let max = self.remaining.min(self.buf.len());
            check(max > 0)?;
            self.end = (self.read)(self.ctx, self.buf.as_mut_ptr(), max);
            self.pos = 0;
            check(self.end > 0 && self.end <= max)?;
        }
        Ok(())
    }
    fn byte(&mut self) -> Result<u8> {
        check(self.remaining > 0)?;
        self.fill()?;
        self.remaining -= 1;
        self.pos += 1;
        Ok(self.buf[self.pos - 1])
    }
    fn line<'a>(&mut self, b: &'a mut [u8]) -> Result<&'a [u8]> {
        for i in 0..b.len() {
            let c = self.byte()?;
            if c == 13 {
                check(self.byte()? == 10)?;
                return Ok(&b[..i]);
            }
            check(c >= 32 && c != 127)?;
            b[i] = c;
        }
        Err(431)
    }
    fn stream(&mut self, tag: u8, tail: usize) -> Result<()> {
        while self.remaining > tail {
            self.fill()?;
            let n = (self.end - self.pos).min(self.remaining - tail);
            emit(self.ctx, self.event, tag, &self.buf[self.pos..self.pos + n])?;
            self.pos += n;
            self.remaining -= n;
        }
        Ok(())
    }
    #[inline(never)]
    fn part(&mut self, boundary: &[u8]) -> Result<()> {
        let mut b = [0; 512];
        check(self.line(&mut b)?.strip_prefix(b"--") == Some(boundary))?;
        let mut file = false;
        for _ in 0..12 {
            let line = self.line(&mut b)?;
            if line.is_empty() {
                return check(file);
            }
            let (k, v) = split(line, b':').ok_or(400u16)?;
            if k.eq_ignore_ascii_case(b"content-disposition") {
                check(!file)?;
                file = v
                    .split(|c| *c == b';')
                    .any(|p| p.trim_ascii() == b"name=\"firmware\"");
            }
        }
        Err(400)
    }
    fn multipart(&mut self, boundary: &[u8]) -> Result<()> {
        self.part(boundary)?;
        // Exactly one file. Browsers differ on the final CRLF. Keep both
        // possible endings until we can validate the closing delimiter.
        let min = boundary.len() + 6;
        check(self.remaining >= min + 2)?;
        self.stream(WRITE, min + 2)?;
        let mut tail = [0; 78];
        let tail = &mut tail[..min + 2];
        for v in tail.iter_mut() {
            *v = self.byte()?;
        }
        let extra = if tail.ends_with(b"\r\n") { 0 } else { 2 };
        let suffix = &tail[extra..extra + min];
        check(
            suffix.starts_with(b"\r\n--")
                && suffix[4..].starts_with(boundary)
                && suffix.ends_with(b"--"),
        )?;
        if extra > 0 {
            emit(self.ctx, self.event, WRITE, &tail[..extra])?;
        }
        Ok(())
    }
    #[inline(never)]
    fn head(&mut self, boundary: &mut [u8]) -> Result<(bool, usize)> {
        let mut b = [0; 1024];
        let (method, rest) = split(self.line(&mut b)?, 32).ok_or(400u16)?;
        let (target, version) = split(rest, 32).ok_or(400u16)?;
        check(matches!(version, b"HTTP/1.1" | b"HTTP/1.0") && target.starts_with(b"/"))?;
        let post = method == b"POST";
        let (path, query) = split(target, b'?').unwrap_or((target, &[]));
        let ota = post && path == b"/api/ota";
        emit(
            self.ctx,
            self.event,
            match method {
                b"GET" => GET,
                b"POST" => POST,
                _ => UNKNOWN,
            },
            path,
        )?;
        for p in query.split(|c| *c == b'&') {
            if let Some((k, v)) = split(p, b'=') {
                let tag = match k {
                    b"details" => 9,
                    b"memory" => 10,
                    b"discovery" => 11,
                    _ => continue,
                };
                emit(self.ctx, self.event, tag, v)?;
            }
        }
        let http11 = version == b"HTTP/1.1";
        let mut seen = 0u32;
        let mut length = None;
        let mut n = 0;
        let mut raw = false;
        let mut expect = false;
        loop {
            let line = self.line(&mut b)?;
            if line.is_empty() {
                break;
            }
            let (key, value) = split(line, b':').ok_or(400u16)?;
            check(
                !key.is_empty()
                    && key
                        .iter()
                        .all(|c| c.is_ascii_alphanumeric() || b"-_".contains(c)),
            )?;
            let value = value.trim_ascii();
            if key.eq_ignore_ascii_case(b"Transfer-Encoding") {
                return Err(400);
            }
            if key.eq_ignore_ascii_case(b"Expect") {
                if !value.eq_ignore_ascii_case(b"100-continue") {
                    return Err(417);
                }
                expect = true;
            }
            if key.eq_ignore_ascii_case(b"Content-Length") {
                check(
                    length.is_none() && !value.is_empty() && value.iter().all(u8::is_ascii_digit),
                )?;
                length = Some(
                    core::str::from_utf8(value)
                        .ok()
                        .and_then(|s| s.parse::<usize>().ok())
                        .ok_or(413u16)?,
                );
            }
            if let Some(i) = FIELDS.iter().position(|s| s.eq_ignore_ascii_case(key)) {
                check(seen & (1 << i) == 0 && (i != 0 || !value.is_empty()))?;
                seen |= 1 << i;
                emit(self.ctx, self.event, i as u8, value)?;
                if ota && i == 3 {
                    raw = value == b"application/octet-stream";
                    if let Some(p) = value.strip_prefix(b"multipart/form-data;") {
                        let token = p.trim_ascii().strip_prefix(b"boundary=").ok_or(400u16)?;
                        let token = token
                            .strip_prefix(b"\"")
                            .and_then(|s| s.strip_suffix(b"\""))
                            .unwrap_or(token);
                        n = token.len();
                        check(n > 0 && n <= boundary.len())?;
                        boundary[..n].copy_from_slice(token);
                    }
                }
            }
        }
        check(!http11 || seen & 1 != 0)?;
        let len = length.unwrap_or(0);
        check(post || len == 0)?;
        if len > if ota { 1966080 + 4096 } else { 8192 } {
            return Err(413);
        }
        check(!ota || (len > 0 && (raw || n != 0)))?;
        self.remaining = len;
        if expect {
            emit(self.ctx, self.event, CONTINUE, &[])?;
        }
        Ok((ota, n))
    }
    fn request(&mut self) -> Result<()> {
        let mut boundary = [0; 70];
        let (ota, n) = self.head(&mut boundary)?;
        let size = (self.remaining as u32).to_le_bytes();
        if !ota {
            if self.remaining != 0 {
                emit(self.ctx, self.event, RESERVE, &size)?;
            }
            return self.stream(BODY, 0);
        }
        emit(
            self.ctx,
            self.event,
            if n == 0 { RAW_START } else { FILE_START },
            &size,
        )?;
        let result = if n == 0 {
            self.stream(WRITE, 0)
        } else {
            self.multipart(&boundary[..n])
        };
        emit(
            self.ctx,
            self.event,
            if result.is_ok() { END } else { ABORT },
            &[],
        )?;
        result
    }
}
#[no_mangle]
pub(crate) extern "C" fn lh_http_request(ctx: *mut c_void, read: Read, event: Event) -> u16 {
    Input {
        ctx,
        read,
        event,
        buf: [0; 512],
        pos: 0,
        end: 0,
        remaining: 8192,
    }
    .request()
    .err()
    .unwrap_or(0)
}

// Only registered entries are borrowed. Handlers stay in the adapter and
// execute after the parser returns, including the missing-route handler.
#[repr(C)]
pub struct Route {
    path: *const core::ffi::c_char,
    method: u8,
    handler: extern "C" fn(),
}

#[no_mangle]
pub unsafe extern "C" fn lh_http_route(
    routes: *const Route, count: usize, method: u8, path: *const u8, len: usize,
) -> usize {
    if !matches!(method, GET | POST) || path.is_null() || routes.is_null() {
        return count;
    }
    let path = core::slice::from_raw_parts(path, len);
    core::slice::from_raw_parts(routes, count).iter().position(|r| {
        r.method == method && core::ffi::CStr::from_ptr(r.path).to_bytes() == path
    }).unwrap_or(count)
}

#[cfg(test)]
#[test]
fn route_uses_method_and_exact_path() {
    extern "C" fn noop() {}
    let routes = [GET, POST, GET].map(|method| Route {
        path: b"/local\0".as_ptr().cast(), method, handler: noop,
    });
    let find = |tag, bytes: &[u8]| unsafe {
        lh_http_route(routes.as_ptr(), routes.len(), tag, bytes.as_ptr(), bytes.len())
    };
    assert_eq!(find(GET, b"/local"), 0);
    assert_eq!(find(POST, b"/local"), 1);
    assert_eq!(find(19, b"/local"), 3);
    assert_eq!(find(GET, b"/local/"), 3);
    assert_eq!(find(GET, b"/local\0more"), 3);
}
