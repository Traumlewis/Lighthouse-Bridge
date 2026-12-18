//! Single STA interface. SDK events can arrive during an HTTP handler,
//! so never borrow the foreground setup state from an event callback.
#[cfg(target_has_atomic = "32")]
use core::sync::atomic::AtomicU32;
use core::sync::atomic::Ordering::SeqCst;
#[cfg(not(target_has_atomic = "32"))]
use portable_atomic::AtomicU32;
const ONLINE: u32 = 1;
const AUTO: u32 = 2;
const WAIT: u32 = 4;
const SCANNING: u32 = 8;
const STARTING: u32 = 16;
const IPV6: u8 = 1;
const CONNECT: u8 = 2;
struct Link {
    bits: AtomicU32,
    failed_at: AtomicU32,
}
impl Link {
    const fn new() -> Self {
        Self {
            bits: AtomicU32::new(0),
            failed_at: AtomicU32::new(0),
        }
    }
    fn event(&self, event: u8, now: u32) -> u8 {
        let mut old = self.bits.load(SeqCst);
        loop {
            let mut action = 0;
            let next = match event {
                0 => {
                    action = IPV6;
                    (old | ONLINE) & !(WAIT | STARTING)
                } // DHCP lease
                1 => old & !ONLINE, // lost IP or intentional disconnect
                // Retry a dropped saved-network join from the foreground.
                // The existing home deadline still bounds the whole attempt.
                2 if old & STARTING != 0 => {
                    self.failed_at.store(now, SeqCst);
                    (old & !ONLINE) | WAIT
                }
                2 => {
                    if old & AUTO != 0 {
                        action = CONNECT
                    }
                    old & !(ONLINE | WAIT)
                }
                3 => old | AUTO,
                4 => old & !(AUTO | WAIT | STARTING),
                9 => (old & !WAIT) | AUTO | STARTING,
                5 => old | SCANNING,
                6 => old & !SCANNING,
                7 if old & (AUTO | ONLINE) == AUTO => {
                    self.failed_at.store(now, SeqCst);
                    old | WAIT
                }
                8 if old & (AUTO | WAIT | ONLINE) == AUTO | WAIT
                    && now.wrapping_sub(self.failed_at.load(SeqCst)) >= 1000 =>
                {
                    action = CONNECT;
                    old & !WAIT
                }
                _ => return 0,
            };
            match self.bits.compare_exchange(old, next, SeqCst, SeqCst) {
                Ok(_) => return action,
                Err(v) => old = v,
            }
        }
    }
}
static STA: Link = Link::new();
#[no_mangle]
#[inline(never)]
pub extern "C" fn lh_network_event(event: u8, now: u32) -> u8 {
    STA.event(event, now)
}
#[no_mangle]
pub extern "C" fn lh_network_state() -> u32 {
    STA.bits.load(SeqCst)
}

// Stop a failed station before AP+STA setup. AP startup must follow
// installation of its credentials and address, never set_mode alone.
#[no_mangle]
pub extern "C" fn lh_network_mode(station: bool, dual: bool, start_station: bool) -> u8 {
    (station && dual) as u8 | ((start_station as u8) << 1)
}
#[no_mangle]
pub extern "C" fn lh_network_change(
    home: bool,
    valid: bool,
    local: bool,
    occupied: bool,
    ota: bool,
    paused: bool,
    restarting: bool,
    portal: bool,
) -> u16 {
    if home && !valid {
        return 400;
    }
    if home && !local {
        return 200;
    }
    if occupied || ota || restarting || (if home { paused } else { portal }) {
        return 409;
    }
    202
}
#[no_mangle]
pub extern "C" fn lh_network_submit(
    joining: bool,
    restarting: bool,
    form: bool,
    origin: bool,
) -> bool {
    !joining && !restarting && form && origin
}
#[no_mangle]
pub extern "C" fn lh_network_persist(
    online: bool,
    ctx: *mut core::ffi::c_void,
    run: extern "C" fn(*mut core::ffi::c_void, u8) -> bool,
) -> bool {
    online && run(ctx, 0) && run(ctx, 1) && run(ctx, 2)
}
#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn loss_retry_and_wrap() {
        let s = Link::new();
        assert_eq!(s.event(2, 0), 0);
        s.event(3, 0);
        assert_eq!(s.event(0, 0), IPV6);
        s.event(5, 0);
        assert_eq!(s.event(2, 1), CONNECT);
        assert_eq!(s.bits.load(SeqCst), AUTO | SCANNING);
        s.event(6, 0);
        s.event(7, u32::MAX - 100);
        assert_eq!(s.event(8, 898), 0);
        assert_eq!(s.event(8, 899), CONNECT);
        assert_eq!(s.event(8, 900), 0);
        s.event(7, 901);
        s.event(0, 902);
        assert_eq!(s.event(8, 2000), 0);
        s.event(1, 2001);
        s.event(7, 2002);
        s.event(4, 2003);
        assert_eq!(s.event(8, 4000), 0);
        assert_eq!(s.event(2, 4001), 0);
    }
    #[test]
    fn saved_join_retry_and_portal_cancel() {
        let s = Link::new();
        s.event(9, 0);
        assert_eq!(s.event(2, 100), 0);
        assert_eq!(s.event(8, 1099), 0);
        assert_eq!(s.event(8, 1100), CONNECT);
        assert_eq!(s.event(8, 1101), 0);
        s.event(2, 1200);
        assert_eq!(s.event(0, 1300), IPV6);
        assert_eq!(s.event(8, 2300), 0);
        assert_eq!(s.event(2, 2400), CONNECT);
        s.event(9, 2500);
        s.event(2, 2600);
        s.event(4, 2700);
        assert_eq!(s.event(8, 3700), 0);
        assert_eq!(s.event(2, 3800), 0);
    }
    #[test]
    fn switches() {
        for mask in 0..256 {
            let f = |i: u32| mask & (1i32 << i) != 0;
            let got = lh_network_change(f(0), f(1), f(2), f(3), f(4), f(5), f(6), f(7));
            let expected = if f(0) {
                if !f(1) {
                    400
                } else if !f(2) {
                    200
                } else if f(3) || f(4) || f(5) || f(6) {
                    409
                } else {
                    202
                }
            } else if f(3) || f(4) || f(6) || f(7) {
                409
            } else {
                202
            };
            assert_eq!(got, expected);
            assert_eq!(lh_network_submit(f(0), f(1), f(2), f(3)), mask & 15 == 12);
        }
        assert_eq!(lh_network_mode(true, true, false), 1);
        assert_eq!(lh_network_mode(false, false, true), 2);
        assert_eq!(lh_network_mode(false, false, false), 0);
    }
    #[test]
    fn persistence_order() {
        extern "C" fn call(ctx: *mut core::ffi::c_void, step: u8) -> bool {
            let data = unsafe { &mut *ctx.cast::<[u8; 2]>() };
            assert_eq!(data[0], step);
            data[0] += 1;
            step != data[1]
        }
        for stop in 0..=3 {
            let mut data = [0u8, stop];
            let p = data.as_mut_ptr().cast();
            assert!(!lh_network_persist(false, p, call));
            assert_eq!(data[0], 0);
            assert_eq!(lh_network_persist(true, p, call), stop == 3);
            assert_eq!(data[0], (stop + 1).min(3));
        }
    }
}

// Synchronous SDK calls. The event thread uses only the atomic Link, never
// the request-local configuration passed by the foreground task.
#[repr(u8)]
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum RadioOp {
    Stop,
    SetMode,
    Start,
    ConfigureStation,
    Connect,
    StopDhcp,
    SetIp,
    StartDhcp,
    Ram,
    ConfigureAp,
    Ipv6,
    Disconnect,
}
fn sequence(plan: u8, mut run: impl FnMut(RadioOp) -> bool) -> bool {
    use RadioOp::*;
    match plan {
        0..=3 => {
            if plan & 1 != 0 {
                run(Stop);
            }
            run(SetMode) && (plan & 2 == 0 || run(Start))
        }
        4 => run(ConfigureStation) && run(Connect),
        5 => {
            run(StopDhcp);
            run(SetIp) && run(StartDhcp)
        }
        6 => run(Ram) && run(ConfigureAp) && run(Start),
        7 => run(Connect),
        8 => run(Disconnect),
        _ => false,
    }
}
type RadioCall = extern "C" fn(*mut core::ffi::c_void, RadioOp, *mut core::ffi::c_void) -> bool;
#[no_mangle]
#[inline(never)]
pub extern "C" fn lh_radio_sequence(
    plan: u8,
    ctx: *mut core::ffi::c_void,
    data: *mut core::ffi::c_void,
    run: RadioCall,
) -> bool {
    sequence(plan, |op| run(ctx, op, data))
}
#[no_mangle]
pub extern "C" fn lh_radio_event(
    event: u8,
    now: u32,
    ctx: *mut core::ffi::c_void,
    run: RadioCall,
    clock: extern "C" fn() -> u32,
) {
    let action = lh_network_event(event, now);
    if action == IPV6 {
        run(ctx, RadioOp::Ipv6, core::ptr::null_mut());
    }
    if action == CONNECT && !run(ctx, RadioOp::Connect, core::ptr::null_mut()) {
        lh_network_event(7, clock());
    }
}

#[cfg(test)]
#[test]
fn radio_order_and_failures() {
    use RadioOp::*;
    let plans: &[&[RadioOp]] = &[
        &[SetMode],
        &[Stop, SetMode],
        &[SetMode, Start],
        &[Stop, SetMode, Start],
        &[ConfigureStation, Connect],
        &[StopDhcp, SetIp, StartDhcp],
        &[Ram, ConfigureAp, Start],
        &[Connect],
        &[Disconnect],
    ];
    for (plan, steps) in plans.iter().enumerate() {
        for fail in 0..=steps.len() {
            let mut n = 0;
            let ok = sequence(plan as u8, |step| {
                assert_eq!(steps[n], step);
                n += 1;
                n != fail + 1
            });
            let expected = fail == steps.len() || matches!(steps[fail], Stop | StopDhcp);
            assert_eq!(ok, expected);
            assert_eq!(n, if expected { steps.len() } else { fail + 1 });
        }
    }
    assert!(!sequence(255, |_| panic!()));
}
