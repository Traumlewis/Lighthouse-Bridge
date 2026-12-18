#[path = "../firmware/rust/src/http.rs"]
mod http;
use std::ffi::c_void;

struct Wire {
    data: Vec<u8>,
    step: usize,
    events: Vec<u8>,
    body: Vec<u8>,
}
extern "C" fn read(ctx: *mut c_void, p: *mut u8, n: usize) -> usize {
    let w = unsafe { &mut *ctx.cast::<Wire>() };
    let size = n.min(w.data.len()).min(w.step);
    unsafe { std::ptr::copy_nonoverlapping(w.data.as_ptr(), p, size) };
    w.data.drain(..size);
    size
}
extern "C" fn event(ctx: *mut c_void, tag: u8, p: *const u8, n: usize) -> bool {
    let w = unsafe { &mut *ctx.cast::<Wire>() };
    w.events.push(tag);
    if tag == 12 || tag == 14 {
        w.body
            .extend_from_slice(unsafe { std::slice::from_raw_parts(p, n) });
    }
    true
}
fn run(data: Vec<u8>, step: usize, code: u16) -> Wire {
    let mut w = Wire {
        data,
        step,
        events: vec![],
        body: vec![],
    };
    assert_eq!(
        http::lh_http_request((&mut w as *mut Wire).cast(), read, event),
        code
    );
    w
}
#[test]
fn status_and_json() {
    let w=run(b"GET /api/status?details=0&memory=1&discovery=0 HTTP/1.1\r\nhOST: test\r\nCookie: abc\r\n\r\n".to_vec(),1,0);
    assert_eq!(w.events, [7, 9, 10, 11, 0, 4]);
    let body = "a".repeat(8192);
    let w = run(
        format!("POST /api/config HTTP/1.1\r\nHost: local\r\nContent-Length: 8192\r\n\r\n{body}")
            .into_bytes(),
        503,
        0,
    );
    assert_eq!(w.body, body.as_bytes());
}
#[test]
fn reject_ambiguous_or_incomplete() {
    for (header, code) in [
        ("Content-Length: 8193", 413),
        ("Content-Length: 8", 400),
        ("Host: other", 400),
        ("Origin: a\r\nOrigin: b", 400),
        ("Content-Length: 1\r\nContent-Length: 1", 400),
        ("Transfer-Encoding: chunked", 400),
        ("Content-Length: -1", 400),
        ("Cookie: a\0b", 400),
    ] {
        run(
            format!("POST /api/login HTTP/1.1\r\nHost: test\r\n{header}\r\n\r\n").into_bytes(),
            5,
            code,
        );
    }
}
fn ota(kind: &str, data: &[u8]) -> Vec<u8> {
    let mut b=format!("POST /api/ota HTTP/1.1\r\nHost: local\r\nContent-Type: {kind}\r\nContent-Length: {}\r\nExpect: 100-continue\r\n\r\n",data.len()).into_bytes();
    b.extend_from_slice(data);
    b
}
#[test]
fn ota_formats_and_abort() {
    let data: Vec<u8> = (0..=255).cycle().take(1541).collect();
    let raw = ota("application/octet-stream", &data);
    for step in [1, 17, 511, 512] {
        let w = run(raw.clone(), step, 0);
        assert!(w.events.contains(&13));
        assert_eq!(w.body, data);
        assert_eq!(w.events.last(), Some(&15));
        for ending in ["", "\r\n"] {
            let mut part=b"--abc\r\nContent-Disposition: form-data; name=\"firmware\"; filename=\"file.lhota\"\r\nContent-Type: application/octet-stream\r\n\r\n".to_vec();
            part.extend_from_slice(&data);
            part.extend_from_slice(format!("\r\n--abc--{ending}").as_bytes());
            let mut request = ota("multipart/form-data; boundary=abc", &part);
            let w = run(request.clone(), step, 0);
            assert!(w.events.contains(&17));
            assert_eq!(w.body, data);
            assert_eq!(w.events.last(), Some(&15));
            *request.last_mut().unwrap() = 0;
            assert_eq!(run(request, step, 400).events.last(), Some(&16));
        }
    }
    assert_eq!(
        run(raw[..raw.len() - 1].to_vec(), 42, 400).events.last(),
        Some(&16)
    );
}
