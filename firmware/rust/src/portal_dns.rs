//! Wildcard DNS for the setup AP only. Matter mDNS uses its own socket.
const ADDRESS: &[u8] = &[192, 168, 4, 1];
const A: &[u8] = &[0xc0, 12, 0, 1, 0, 1, 0, 0, 0, 60, 0, 4];
// Negative response, root names and a five second SOA minimum.
const SOA: &[u8] = &[
    0xc0, 12, 0, 6, 0, 1, 0, 0, 0, 5, 0, 22, 0, 0, 0, 0, 0, 1, 0, 0, 0, 60, 0, 0, 0, 10, 0, 0, 1,
    44, 0, 0, 0, 5,
];

fn answer(q: &[u8], out: &mut [u8]) -> usize {
    if q.len() < 17 || q[2] & 0xf8 != 0 || q[4..10] != [0, 1, 0, 0, 0, 0] {
        return 0;
    }
    let mut end = 12;
    loop {
        let Some(&len) = q.get(end) else { return 0 };
        end += 1 + len as usize;
        if len > 63 || end > 12 + 255 {
            return 0;
        }
        if len == 0 {
            break;
        }
    }
    let Some(question) = q.get(end..end + 4) else {
        return 0;
    };
    if question[2..] != [0, 1] {
        return 0;
    }
    let ipv4 = matches!(&question[..2], [0, 1] | [0, 255]);
    end += 4;
    let record = if ipv4 { A } else { SOA };
    let len = end + record.len() + if ipv4 { 4 } else { 0 };
    if out.len() < len {
        return 0;
    }
    out[..end].copy_from_slice(&q[..end]);
    out[2] = 0x80 | (q[2] & 1);
    out[3] = 0;
    // Do not echo additional records such as EDNS options.
    out[6..12].fill(0);
    out[if ipv4 { 7 } else { 9 }] = 1;
    out[end..end + record.len()].copy_from_slice(record);
    if ipv4 {
        out[len - 4..len].copy_from_slice(ADDRESS)
    }
    len
}

// Packet and reply storage are disjoint and borrowed only for this call.
#[no_mangle]
pub unsafe extern "C" fn lh_portal_dns(q: *const u8, n: usize, out: *mut u8, cap: usize) -> usize {
    if q.is_null() || out.is_null() {
        return 0;
    }
    answer(
        core::slice::from_raw_parts(q, n),
        core::slice::from_raw_parts_mut(out, cap),
    )
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn replies() {
        let mut q = *b"\x12\x34\x01\0\0\x01\0\0\0\0\0\0\x03foo\0\0\x01\0\x01";
        let mut out = [0; 320];
        for i in 0..q.len() {
            assert_eq!(answer(&q[..i], &mut out), 0)
        }
        for ty in [1, 255, 28, 65] {
            q[18] = ty;
            let n = answer(&q, &mut out);
            assert_eq!(out[..6], [0x12, 0x34, 0x81, 0, 0, 1]);
            assert_eq!(out[12..21], q[12..]);
            assert_eq!(answer(&q, &mut out[..n - 1]), 0);
            if ty == 1 || ty == 255 {
                assert_eq!(out[7], 1);
                assert_eq!(&out[n - 4..n], ADDRESS)
            } else {
                assert_eq!(out[9], 1);
                assert_eq!(&out[21..n], SOA)
            }
        }
        for (i, b) in [(2, 128), (5, 2), (12, 64), (12, 192), (20, 2)] {
            let mut bad = q;
            bad[i] = b;
            assert_eq!(answer(&bad, &mut out), 0);
        }
    }
}
