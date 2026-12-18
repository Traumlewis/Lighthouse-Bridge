//! Stable Matter endpoint allocation. Only the current set may reclaim
//! saved endpoints. Proposed devices from interrupted saves are retired.
use crate::config::Station;
#[repr(C)]
struct Binding {
    hue: u32,
    mac: [u8; 18],
    endpoint: u16,
}
#[repr(C)]
pub struct Registry {
    next: u32,
    count: u32,
    entries: [Binding; 32],
}
const _: () = assert!(core::mem::size_of::<Registry>() == 776);
impl Registry {
    pub(crate) fn lookup(&self, s: &Station) -> Option<u16> {
        self.entries[..self.count as usize]
            .iter()
            .find(|e| e.hue == s.hue && e.mac == s.mac)
            .map(|e| e.endpoint)
    }
    fn push(&mut self, s: &Station, endpoint: Option<u16>) -> bool {
        let Some(entry) = self.entries.get_mut(self.count as usize) else {
            return false;
        };
        let id = if let Some(id) = endpoint {
            id
        } else {
            if self.next > 0xfffe {
                return false;
            }
            self.next += 1;
            (self.next - 1) as u16
        };
        if id == 0 || id == 2 {
            return false;
        }
        *entry = Binding {
            hue: s.hue,
            mac: s.mac,
            endpoint: id,
        };
        self.count += 1;
        true
    }
}
fn enabled(s: &&Station) -> bool {
    s.id != 0 && s.mac[0] != 0
}
#[no_mangle]
pub extern "C" fn lh_seed_registry(current: &[Station; 16], out: &mut Registry) -> bool {
    out.next = 3;
    out.count = 0;
    // The prototype used endpoint 1 for the first V2 and 2 for the bridge.
    for v1 in [false, true] {
        for s in current
            .iter()
            .filter(enabled)
            .filter(|s| (s.bsid != 0) == v1)
        {
            if !out.push(s, (!v1 && out.count == 0).then_some(1)) {
                return false;
            }
        }
    }
    true
}
#[no_mangle]
pub extern "C" fn lh_plan_registry(
    current: &[Station; 16],
    next: &[Station; 16],
    saved: &Registry,
    out: &mut Registry,
) -> bool {
    if saved.count > 32 {
        return false;
    }
    out.next = saved.next;
    out.count = 0;
    for s in current.iter().filter(enabled) {
        if !out.push(s, saved.lookup(s)) {
            return false;
        }
    }
    for s in next.iter().filter(enabled) {
        if out.lookup(s).is_none() && !out.push(s, None) {
            return false;
        }
    }
    true
}
#[no_mangle]
pub extern "C" fn lh_check_binding(reg: &Registry, hue: u32, mac: &[u8; 18], id: u32) -> bool {
    reg.count < 32
        && (1..=0x7fffffff).contains(&hue)
        && hue != 5
        && (1..=0xfffe).contains(&id)
        && id != 2
        && id < reg.next
        && !reg.entries[..reg.count as usize]
            .iter()
            .any(|e| e.endpoint as u32 == id || (e.hue == hue && e.mac == *mac))
}
