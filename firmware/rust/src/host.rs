//! Synchronous GATT adapter. C retains all NimBLE-specific structs and
//! callback lifetimes. Bytes are borrowed only until the next operation.
use core::ffi::c_void;

#[repr(C)]
pub struct Reader {
    job: *mut c_void,
    mac: *const [u8; 18],
    bytes: *const u8,
    error: i32,
    service: u16,
    kind: u8,
    caps: u8,
    selected: bool,
}
extern "C" {
    fn lh_gap_start(peer: &[u8; 6], kind: u8, ms: u32) -> i32;
    fn lh_gap_state() -> i32;
    fn lh_gap_mtu() -> u32;
    fn lh_gap_cancel();
    fn lh_gap_security_start() -> bool;
    fn lh_gap_security_state() -> i32;
    fn lh_gap_now() -> u32;
    fn lh_gap_delay(ms: u32);
    fn lh_att_service(job: *mut c_void, id: u16) -> i32;
    fn lh_att_field(job: *mut c_void, id: u16, caps: &mut u8) -> i32;
    fn lh_att_send(job: *mut c_void, p: *const u8, len: usize, response: bool) -> i32;
    fn lh_att_read(job: *mut c_void, single: bool, len: &mut u16) -> i32;
}

// The host callbacks retain the native handle. Never begin a second
// operation until cancellation or disconnect reached a terminal state.
#[no_mangle]
pub unsafe extern "C" fn lh_link_cleanup(warn: extern "C" fn()) {
    let start = lh_gap_now();
    let mut warned = false;
    while lh_gap_state() <= 0 {
        lh_gap_cancel();
        if !warned && lh_gap_now().wrapping_sub(start) >= 5000 {
            warned = true;
            warn();
        }
        lh_gap_delay(20);
    }
}

unsafe fn secure() -> bool {
    if !lh_gap_security_start() {
        return false;
    }
    let start = lh_gap_now();
    while lh_gap_state() == 0 && lh_gap_security_state() < 0
        && lh_gap_now().wrapping_sub(start) < 30000 {
        lh_gap_delay(1);
    }
    lh_gap_state() == 0 && lh_gap_security_state() == 0
}

unsafe extern "C" fn open(peer: &[u8; 6], kind: u8, ms: u32) -> i32 {
    let rc = lh_gap_start(peer, kind, ms);
    if rc != 0 {
        return rc;
    }
    let start = lh_gap_now();
    loop {
        let status = lh_gap_state();
        if status > 0 {
            return status;
        }
        if status == 0 {
            break;
        }
        if lh_gap_now().wrapping_sub(start) >= ms + 500 {
            lh_gap_cancel();
            return 13;
        }
        lh_gap_delay(1);
    }
    // Allow seven connection events for the peripheral to establish the link.
    let guard = lh_gap_mtu() * 5 / 4 * 7;
    let linked = lh_gap_now();
    while lh_gap_state() == 0 && lh_gap_now().wrapping_sub(linked) < guard {
        lh_gap_delay(1)
    }
    lh_gap_state()
}
#[no_mangle]
pub unsafe extern "C" fn lh_reader_connect(r: &mut Reader, timeout: u32, retries: u8) -> bool {
    r.error = super::link::lh_link_connect(&*r.mac, r.kind, timeout, retries, open);
    r.error == 0
}
impl Reader {
    unsafe fn lookup(&mut self, id: u16) -> i32 {
        let svc = match id {
            0xcb01 => 0,
            0x1524 | 0x1525 | 0x8421 => 0x1523,
            0x2a00 => 0x1800,
            _ => 0x180a,
        };
        if svc == 0 || self.service != svc {
            self.service = 0;
            self.error = lh_att_service(self.job, svc);
            if self.error != 0 {
                return -2;
            }
            self.service = svc;
        }
        self.caps = 0;
        self.error = lh_att_field(self.job, id, &mut self.caps);
        if self.error != 0 {
            -1
        } else {
            0
        }
    }
    unsafe fn retry_security(&self, secured: &mut bool) -> bool {
        if !*secured && matches!(self.error, 0x105 | 0x108 | 0x10f) && secure() {
            *secured = true;
            true
        } else {
            false
        }
    }
}
#[no_mangle]
pub unsafe extern "C" fn lh_reader_select(r: &mut Reader, id: u16) -> u8 {
    r.selected = r.lookup(id) == 0;
    if r.selected {
        r.caps
    } else {
        0
    }
}
#[no_mangle]
pub unsafe extern "C" fn lh_reader_send(
    r: &mut Reader,
    p: *const u8,
    len: usize,
    response: bool,
) -> bool {
    if !r.selected || !(1..=20).contains(&len) {
        return false;
    }
    let mut secured = false;
    loop {
        r.error = lh_att_send(r.job, p, len, response);
        if !response || !r.retry_security(&mut secured) {
            return r.error == 0;
        }
    }
}
#[no_mangle]
pub unsafe extern "C" fn lh_reader_read(r: &mut Reader, id: u16, out: *mut *const u8) -> i32 {
    if !r.selected {
        let rc = r.lookup(id);
        if rc != 0 {
            return rc;
        }
    }
    if r.caps & 1 == 0 {
        return 0;
    }
    let mut single = false;
    let mut secured = false;
    loop {
        let mut len = 0;
        r.error = lh_att_read(r.job, single, &mut len);
        if r.error == 0 {
            *out = r.bytes;
            return len.into();
        }
        if !single && r.error == 0x10b {
            single = true
        } else if !r.retry_security(&mut secured) {
            return 0;
        }
    }
}
