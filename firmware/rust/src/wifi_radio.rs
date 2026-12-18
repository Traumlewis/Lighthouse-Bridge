//! Sequence synchronous radio operations without retaining credentials.
use core::ffi::c_void;
#[repr(u8)]
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Op {
    Manual,
    Disconnect,
    Dual,
    Configure,
    Start,
    ConnectSaved,
    Ram,
    ClearScan,
    Connect,
    StartSaved,
}
type Run = extern "C" fn(Op, *const c_void) -> bool;

fn sequence(mode: u8, mut run: impl FnMut(Op) -> bool) -> bool {
    use Op::*;
    let ops: &[Op] = match mode {
        0 => &[StartSaved, ConnectSaved],
        1 => &[Manual, Configure, Start],
        2 => &[Manual, Disconnect, Dual, Configure, Start],
        3 => &[Dual, Ram, ClearScan, Connect],
        _ => return false,
    };
    ops.iter().all(|&op| run(op))
}
#[no_mangle]
pub extern "C" fn lh_wifi_radio(mode: u8, creds: *const c_void, run: Run) -> bool {
    if mode == 3 && creds.is_null() {
        return false;
    }
    sequence(mode, |op| run(op, creds))
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn radio_order() {
        use Op::*;
        for (mode, steps) in [
            &[StartSaved, ConnectSaved][..],
            &[Manual, Configure, Start],
            &[Manual, Disconnect, Dual, Configure, Start],
            &[Dual, Ram, ClearScan, Connect],
        ]
        .iter()
        .enumerate()
        {
            for stop in 0..=steps.len() {
                let mut i = 0;
                let ok = sequence(mode as u8, |op| {
                    assert_eq!(steps[i], op);
                    i += 1;
                    i <= stop
                });
                assert_eq!(ok, stop == steps.len());
                assert_eq!(i, (stop + 1).min(steps.len()));
            }
        }
        assert!(!sequence(4, |_| panic!()));
    }
}

/// Keep the request eligible while held if the bridge is temporarily busy.
#[no_mangle]
pub extern "C" fn lh_setup_hold(start: &mut u32, down: bool, now: u32) -> bool {
    if !down {
        *start = 0;
    } else if *start == 0 {
        *start = now;
    }
    down && now.wrapping_sub(*start) >= 5000
}

#[cfg(test)]
#[test]
fn setup_hold_release_and_wrap() {
    let mut start = 0;
    assert!(!lh_setup_hold(&mut start, true, u32::MAX - 99));
    assert!(!lh_setup_hold(&mut start, true, 4899));
    assert!(lh_setup_hold(&mut start, true, 4900));
    assert!(!lh_setup_hold(&mut start, false, 4901));
    assert!(!lh_setup_hold(&mut start, true, 6000));
}
