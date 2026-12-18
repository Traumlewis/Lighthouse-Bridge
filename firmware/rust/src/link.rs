//! Central-only BLE link policy. The host owns the event callback until
//! cancellation or disconnect. A timeout never authorizes a second link.
const ESTABLISHMENT_FAILED: i32 = 0x200 + 0x3e;
const INVALID: i32 = 3;

fn address(mac: &[u8; 18]) -> Option<[u8; 6]> {
    let mut out = [0; 6];
    for (i, pair) in mac.chunks_exact(3).enumerate() {
        if pair[2] != if i == 5 { 0 } else { b':' } {
            return None;
        }
        let digit = |b: u8| (b as char).to_digit(16).map(|d| d as u8);
        out[5 - i] = (digit(pair[0])? << 4) | digit(pair[1])?;
    }
    Some(out)
}

type Open = unsafe extern "C" fn(&[u8; 6], u8, u32) -> i32;
#[no_mangle]
pub unsafe extern "C" fn lh_link_connect(
    mac: &[u8; 18],
    kind: u8,
    timeout: u32,
    retries: u8,
    open: Open,
) -> i32 {
    let Some(peer) = address(mac) else {
        return INVALID;
    };
    if kind > 3 {
        return INVALID;
    }
    let mut left = retries;
    loop {
        let status = open(&peer, kind, timeout);
        if status != ESTABLISHMENT_FAILED || left == 0 {
            return status;
        }
        left -= 1;
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use core::sync::atomic::{AtomicU8, Ordering};
    static CALLS: AtomicU8 = AtomicU8::new(0);
    unsafe extern "C" fn open(peer: &[u8; 6], kind: u8, ms: u32) -> i32 {
        CALLS.fetch_add(1, Ordering::Relaxed);
        if *peer != [0xff, 0xee, 0xdd, 0xcc, 0xbb, 0xaa] || ms != 3000 {
            return INVALID;
        }
        if kind == 0 {
            13
        } else {
            ESTABLISHMENT_FAILED
        }
    }
    #[test]
    fn connection_policy() {
        let mac = b"AA:bb:CC:dd:EE:ff\0";
        unsafe {
            assert_eq!(lh_link_connect(mac, 1, 3000, 1, open), 574);
            assert_eq!(CALLS.load(Ordering::Relaxed), 2);
            assert_eq!(lh_link_connect(mac, 0, 3000, 1, open), 13);
            assert_eq!(
                lh_link_connect(b"AA:zz:CC:dd:EE:ff\0", 1, 3000, 1, open),
                INVALID
            );
            assert_eq!(CALLS.load(Ordering::Relaxed), 3);
        }
    }
}
