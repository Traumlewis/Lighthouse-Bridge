//! Synchronous worker transaction. The host owns the client and the last
//! attribute until the next read. No host pointer survives this call.
use core::{ffi::c_void, slice};

#[repr(C)]
pub struct Info {
    name: [u8; 32],
    firmware: [u8; 80],
    manufacturer: [u8; 48],
    hardware: [u8; 32],
    serial_text: [u8; 32],
    model: u32,
    serial: u32,
    channel: u8,
    has_model: bool,
    has_serial: bool,
    v1: bool,
}
const _: () = assert!(core::mem::size_of::<Info>() == 236);

fn text(out: &mut [u8], data: &[u8]) {
    let n = out.len() - 1;
    for (dst, b) in out[..n].iter_mut().zip(
        data.iter()
            .copied()
            .take_while(|b| *b != 0)
            .filter(|b| *b != 13),
    ) {
        *dst = match b {
            10 | 32..=126 => b,
            _ => b'?',
        };
    }
}
fn number(data: &[u8]) -> Option<u32> {
    if !(1..=4).contains(&data.len()) {
        return None;
    }
    Some(data.iter().fold(0, |v, b| (v << 8) | u32::from(*b)))
}
impl Info {
    fn field(&mut self, id: u16, data: &[u8]) {
        match id {
            0x1524 => {
                self.channel = number(data).filter(|n| (1..=16).contains(n)).unwrap_or(0) as u8
            }
            0x2a00 => text(&mut self.name, data),
            0x2a26 => text(&mut self.firmware, data),
            0x2a29 => text(&mut self.manufacturer, data),
            0x2a27 => text(&mut self.hardware, data),
            0x2a24 => {
                if let Some(n) = number(data) {
                    self.model = n;
                    self.has_model = true
                }
            }
            0x2a25 => {
                let len = data.iter().rposition(|b| *b != 0).map_or(0, |p| p + 1);
                if len > 0 && len < 32 && data[..len].iter().all(|b| (32..=126).contains(b)) {
                    self.serial_text[..len].copy_from_slice(&data[..len]);
                } else if let Some(n) = number(data) {
                    self.serial = n;
                    self.has_serial = true
                }
            }
            _ => {}
        }
    }
}

type Read = unsafe extern "C" fn(*mut c_void, u16, *mut *const u8) -> i32;

// Negative results: connection, missing characteristic, failed read.
// An info query tolerates missing optional fields, including the channel.
#[no_mangle]
pub unsafe extern "C" fn lh_gatt_read(
    ctx: *mut c_void,
    v1: bool,
    info: *mut Info,
    connect: unsafe extern "C" fn(*mut c_void, u32, u8) -> bool,
    read: Read,
) -> i32 {
    if !connect(ctx, 3000, 1) {
        return -1;
    }
    let mut ptr = core::ptr::null();
    if let Some(out) = info.as_mut() {
        core::ptr::write_bytes(out, 0, 1);
        out.v1 = v1;
        for id in [0x1524, 0x2a00, 0x2a26, 0x2a29, 0x2a27, 0x2a24, 0x2a25] {
            if v1 && id == 0x1524 {
                continue;
            }
            let n = read(ctx, id, &mut ptr);
            if id == 0x1524 && n == -2 {
                return -2;
            }
            if n > 0 {
                out.field(id, slice::from_raw_parts(ptr, n as usize))
            }
        }
        return 0;
    }
    power_read(ctx, v1, read)
}

unsafe fn power_read(ctx: *mut c_void, v1: bool, read: Read) -> i32 {
    let mut ptr = core::ptr::null();
    let n = read(ctx, if v1 { 0xcb01 } else { 0x1525 }, &mut ptr);
    if n < 0 {
        return -2;
    }
    if n == 0 || (v1 && n < 4) {
        return -3;
    }
    if v1 {
        super::runtime::lh_v1_echo(&*ptr.cast::<[u8; 4]>())
    } else {
        i32::from(*ptr)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    struct Host {
        connected: bool,
        last: u16,
        data: [u8; 4],
        n: i32,
    }
    unsafe extern "C" fn connect(p: *mut c_void, ms: u32, retries: u8) -> bool {
        ms == 3000 && retries == 1 && (*p.cast::<Host>()).connected
    }
    unsafe extern "C" fn read(p: *mut c_void, id: u16, out: *mut *const u8) -> i32 {
        let h = &mut *p.cast::<Host>();
        h.last = id;
        *out = h.data.as_ptr();
        h.n
    }
    #[test]
    fn transactions() {
        let mut h = Host {
            connected: false,
            last: 0,
            data: [0, 18, 0, 1],
            n: 4,
        };
        let run = |h: &mut Host, v1, info| unsafe {
            lh_gatt_read((h as *mut Host).cast(), v1, info, connect, read)
        };
        let null = core::ptr::null_mut();
        assert_eq!(run(&mut h, false, null), -1);
        assert_eq!(h.last, 0);
        h.connected = true;
        assert_eq!(run(&mut h, true, null), 0x101);
        assert_eq!(h.last, 0xcb01);
        h.n = 3;
        assert_eq!(run(&mut h, true, null), -3);
        assert_eq!(run(&mut h, false, null), 0);
        assert_eq!(h.last, 0x1525);
        h.n = -1;
        assert_eq!(run(&mut h, false, null), -2);
        let mut out: Info = unsafe { core::mem::zeroed() };
        assert_eq!(run(&mut h, false, &mut out), 0);
        h.n = -2;
        assert_eq!(run(&mut h, false, &mut out), -2);
        assert_eq!(run(&mut h, true, &mut out), 0);
        assert!(out.v1);
    }
    #[test]
    fn fields() {
        let mut out: Info = unsafe { core::mem::zeroed() };
        out.field(0x2a25, b"0123\0\0");
        assert_eq!(&out.serial_text[..5], b"0123\0");
        out.field(0x2a25, &[1, 2, 3, 0]);
        assert!(out.has_serial);
        assert_eq!(out.serial, 0x01020300);
        out.field(0x2a26, b"a\r\n\xff\0x");
        assert_eq!(&out.firmware[..4], b"a\n?\0");
        out.field(0x2a00, &[65; 40]);
        assert_eq!(out.name[31], 0);
        for n in [0, 1, 16, 17] {
            out.field(0x1524, &[n]);
            assert_eq!(out.channel, if n <= 16 { n } else { 0 });
        }
    }
}

// Capability bits from the NimBLE adapter: read, write, write without response.
const READABLE: u8 = 1;
const WRITE: u8 = 2;
const NO_RESPONSE: u8 = 4;

// A successful write remains accepted if the subsequent read fails (-3).
// Never repeat a command solely because its readback was unavailable.
#[no_mangle]
pub unsafe extern "C" fn lh_gatt_write(
    ctx: *mut c_void,
    bsid: u32,
    target: u8,
    identify: bool,
    connect: unsafe extern "C" fn(*mut c_void, u32, u8) -> bool,
    select: unsafe extern "C" fn(*mut c_void, u16) -> u8,
    send: unsafe extern "C" fn(*mut c_void, *const u8, usize, bool) -> bool,
    wait: unsafe extern "C" fn(*mut c_void, u32),
    read: Read,
) -> i32 {
    let v1 = bsid != 0;
    if identify && v1 {
        return -5;
    }
    if !identify && target > 2 {
        return -4;
    }
    if !connect(ctx, 3000, 1) {
        return -1;
    }
    let id = if identify {
        0x8421
    } else if v1 {
        0xcb01
    } else {
        0x1525
    };
    let caps = select(ctx, id);
    if caps & (WRITE | NO_RESPONSE) == 0 {
        return if identify { -5 } else { -2 };
    }
    let mut payload = [0u8; 20];
    let len = if v1 {
        super::runtime::lh_v1_command(&mut payload, bsid, target == 1);
        20
    } else {
        payload[0] = if identify { 1 } else { target };
        1
    };
    let response = if identify {
        caps & WRITE != 0
    } else {
        caps & NO_RESPONSE == 0
    };
    if !send(ctx, payload.as_ptr(), len, response) {
        return -4;
    }
    if identify {
        return 0;
    }
    if v1 {
        wait(ctx, 1000)
    }
    if caps & READABLE == 0 {
        return -3;
    }
    if !v1 {
        wait(ctx, 250)
    }
    power_read(ctx, v1, read)
}

#[cfg(test)]
mod write_tests {
    use super::*;
    #[derive(Default)]
    struct Mock {
        caps: u8,
        id: u16,
        payload: [u8; 20],
        length: usize,
        response: bool,
        delay: u32,
        writes: u8,
        reads: u8,
        fail: bool,
        reply: [u8; 4],
        connected: bool,
    }
    unsafe extern "C" fn connect(p: *mut c_void, ms: u32, retry: u8) -> bool {
        (*p.cast::<Mock>()).connected && ms == 3000 && retry == 1
    }
    unsafe extern "C" fn select(p: *mut c_void, id: u16) -> u8 {
        let m = &mut *p.cast::<Mock>();
        m.id = id;
        m.caps
    }
    unsafe extern "C" fn send(p: *mut c_void, b: *const u8, n: usize, response: bool) -> bool {
        let m = &mut *p.cast::<Mock>();
        m.writes += 1;
        m.response = response;
        m.length = n;
        if n > 20 {
            return false;
        }
        m.payload[..n].copy_from_slice(slice::from_raw_parts(b, n));
        !m.fail
    }
    unsafe extern "C" fn wait(p: *mut c_void, ms: u32) {
        (*p.cast::<Mock>()).delay += ms
    }
    unsafe extern "C" fn read(p: *mut c_void, id: u16, out: *mut *const u8) -> i32 {
        let m = &mut *p.cast::<Mock>();
        m.reads += 1;
        *out = m.reply.as_ptr();
        if id == m.id && m.reply[0] != 255 {
            4
        } else {
            0
        }
    }
    fn run(m: &mut Mock, bsid: u32, target: u8, identify: bool) -> i32 {
        unsafe {
            lh_gatt_write(
                (m as *mut Mock).cast(),
                bsid,
                target,
                identify,
                connect,
                select,
                send,
                wait,
                read,
            )
        }
    }
    #[test]
    fn v2_modes() {
        for caps in 0..8 {
            for target in 0..=2 {
                for identify in [false, true] {
                    let mut m = Mock {
                        caps,
                        connected: true,
                        ..Mock::default()
                    };
                    let result = run(&mut m, 0, target, identify);
                    assert_eq!(m.id, if identify { 0x8421 } else { 0x1525 });
                    if caps < 2 {
                        assert_eq!(result, if identify { -5 } else { -2 });
                        assert_eq!(m.writes, 0);
                        continue;
                    }
                    assert_eq!(
                        (m.writes, m.length, m.payload[0]),
                        (1, 1, if identify { 1 } else { target })
                    );
                    assert_eq!(
                        m.response,
                        if identify {
                            caps & 2 != 0
                        } else {
                            caps & 4 == 0
                        }
                    );
                    let reads = !identify && caps & 1 != 0;
                    assert_eq!((m.delay, m.reads), if reads { (250, 1) } else { (0, 0) });
                    assert_eq!(result, if identify || reads { 0 } else { -3 });
                }
            }
        }
    }
    #[test]
    fn v1_modes() {
        for target in 0..=2 {
            for caps in 2..8 {
                let mut m = Mock {
                    caps,
                    connected: true,
                    reply: [0, 18, 0, 1],
                    ..Mock::default()
                };
                let result = run(&mut m, 0x12345678, target, false);
                assert_eq!((m.id, m.length, m.delay), (0xcb01, 20, 1000));
                let mut expected = [0; 20];
                expected[..8].copy_from_slice(&[
                    18,
                    if target == 1 { 0 } else { 2 },
                    0,
                    (target != 1) as u8,
                    120,
                    86,
                    52,
                    18,
                ]);
                assert_eq!(m.payload, expected);
                assert_eq!(m.response, caps & 4 == 0);
                assert_eq!(result, if caps & 1 != 0 { 0x101 } else { -3 });
            }
        }
    }
    #[test]
    fn failures() {
        let mut m = Mock {
            caps: 7,
            ..Mock::default()
        };
        assert_eq!(run(&mut m, 0, 1, false), -1);
        m.connected = true;
        assert_eq!(run(&mut m, 1, 0, true), -5);
        assert_eq!(run(&mut m, 0, 3, false), -4);
        assert_eq!(m.writes, 0);
        m.fail = true;
        assert_eq!(run(&mut m, 0, 1, false), -4);
        assert_eq!((m.writes, m.delay, m.reads), (1, 0, 0));
        m.fail = false;
        m.reply[0] = 255;
        assert_eq!(run(&mut m, 0, 1, false), -3);
        assert_eq!((m.writes, m.delay, m.reads), (2, 250, 1));
    }
}
