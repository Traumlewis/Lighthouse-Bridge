//! Station state is owned by the BLE worker and borrowed under its lock.
//! Late observations may update measurements but cannot acknowledge a new goal.
use crate::runtime::lh_target_confirmed;
#[repr(C)]
pub struct State {
    target: u8,
    requested: bool,
    pending: bool,
    busy: bool,
    sent: bool,
    confirmed: bool,
    reading: bool,
    reachable: bool,
    failures: u8,
    group: bool,
    ble_error: i32,
    last_read: u32,
    requested_at: u32,
    generation: u32,
    last_sent: u32,
    observed_at: u32,
    observed: i32,
    error: u8,
    retry_at: u32,
    attempt: u8,
    recover: bool,
}
const _: () = assert!(core::mem::size_of::<State>() == 52);
impl State {
    fn observe(&mut self, value: i32, now: u32) {
        // V1 has no measured power. Preserve the last known command.
        if value >= 0 && (value != 0x102 || !matches!(self.observed, 0x100 | 0x101)) {
            self.observed = value;
            self.observed_at = now;
        }
    }
}
#[no_mangle]
pub extern "C" fn lh_read_result(
    s: &mut State,
    generation: u32,
    value: i32,
    now: u32,
    error: u8,
    ble_error: i32,
) {
    s.reading = false;
    if s.generation != generation {
        return;
    }
    s.last_read = now;
    if value >= 0 {
        if s.requested
            && s.sent
            && !s.pending
            && !s.busy
            && now.wrapping_sub(s.last_sent) < 30000
            && lh_target_confirmed(s.target, value)
        {
            s.confirmed = true;
        }
        s.failures = 0;
        s.reachable = true;
        s.observe(value, now);
    } else {
        s.failures = s.failures.saturating_add(1);
        if s.failures >= 2 || s.observed < 0 {
            s.reachable = false
        }
    }
    s.error = error;
    s.ble_error = ble_error;
}
#[no_mangle]
pub extern "C" fn lh_request_target(s: &mut State, target: u8, now: u32, group: bool) {
    if s.requested && s.target == target && (s.pending || s.busy) {
        if s.pending && !group {
            s.group = false
        }
        return;
    }
    s.target = target;
    s.requested = true;
    s.requested_at = now;
    s.pending = true;
    s.group = group;
    s.attempt = 0;
    s.sent = false;
    s.confirmed = false;
    s.error = 0;
    s.generation = s.generation.wrapping_add(1);
}
#[no_mangle]
pub extern "C" fn lh_defer_group(
    s: &mut State,
    generation: u32,
    attempt: u32,
    due: u32,
    recover: bool,
) -> bool {
    if s.generation != generation || !s.group || attempt >= 2 {
        return false;
    }
    s.attempt = (attempt + 1) as u8;
    s.retry_at = due;
    s.recover = recover;
    s.busy = false;
    s.pending = true;
    true
}
#[no_mangle]
pub extern "C" fn lh_write_result(
    s: &mut State,
    generation: u32,
    sent: bool,
    value: i32,
    now: u32,
    error: u8,
) {
    s.busy = false;
    s.last_read = now;
    s.reachable = value >= 0;
    s.failures = if s.reachable {
        0
    } else if sent {
        1
    } else {
        2
    };
    s.observe(value, now);
    if s.generation != generation {
        return;
    }
    s.attempt = 0;
    s.sent = sent;
    s.confirmed = sent && lh_target_confirmed(s.target, value);
    if sent {
        s.last_sent = now
    }
    s.error = error;
}

use crate::config::Station;
use crate::registry::Registry;
use crate::runtime::lh_measured_on;

#[no_mangle]
pub extern "C" fn lh_station_on(s: &State, v1: bool) -> bool {
    if v1 {
        s.observed == 0x100
    } else {
        lh_measured_on(s.observed)
    }
}
#[no_mangle]
pub extern "C" fn lh_station_reachable(s: &State, v1: bool, now: u32) -> bool {
    s.reachable
        && s.observed >= 0
        && now.wrapping_sub(s.observed_at) < 60000
        && (!v1 || matches!(s.observed, 0x100 | 0x101))
}
#[no_mangle]
pub extern "C" fn lh_station_occupied(states: &[State; 16], reads: bool) -> bool {
    states
        .iter()
        .any(|s| s.busy || s.pending || (reads && s.reading))
}

// The caller checks radio availability and holds the same lock for the
// complete batch. Use one timestamp for all members of a group.
#[no_mangle]
pub extern "C" fn lh_queue_target(
    configs: &[Station; 16],
    states: &mut [State; 16],
    slot: i32,
    target: u8,
    configured_off: bool,
    remote: bool,
    now: u32,
) -> bool {
    let mut accepted = false;
    for (c, s) in configs.iter().zip(states) {
        if c.mac[0] == 0 || (slot >= 0 && slot as u32 != c.id) {
            continue;
        }
        let goal = if configured_off { c.off } else { target };
        if c.bsid != 0 && goal == 2 {
            continue;
        }
        lh_request_target(s, goal, now, slot < 0 && !remote);
        accepted = true;
    }
    accepted
}
#[no_mangle]
pub extern "C" fn lh_matter_command(
    configs: &[Station; 16],
    states: &mut [State; 16],
    registry: &Registry,
    endpoint: u16,
    command: u32,
    now: u32,
    available: bool,
    on: &mut bool,
) -> u32 {
    *on = false;
    if !available || command > 2 || matches!(endpoint, 0 | 0xffff) {
        return 0;
    }
    for (c, s) in configs.iter().zip(states) {
        if c.id == 0 || c.mac[0] == 0 || registry.lookup(c) != Some(endpoint) {
            continue;
        }
        let v1 = c.bsid != 0;
        *on = match command {
            2 if !lh_station_reachable(s, v1, now) => return 0,
            2 => !lh_station_on(s, v1),
            1 => true,
            _ => false,
        };
        lh_request_target(s, if *on { 1 } else { c.off }, now, false);
        return c.id;
    }
    0
}

#[repr(C)]
#[derive(Default)]
pub struct ReadRetry {
    generation: u32,
    due: u32,
    pending: bool,
    recover: bool,
    memory: bool,
    manual: bool,
}
impl ReadRetry {
    fn matches(&self, s: &State) -> bool {
        (self.pending || self.memory) && self.generation == s.generation
    }
}
#[repr(C)]
#[derive(Default)]
pub struct WorkerJob {
    generation: u32,
    target: u8,
    attempt: u8,
    recover: bool,
    retry: bool,
    manual: bool,
    confirmation: bool,
}
const _: () =
    assert!(core::mem::size_of::<ReadRetry>() == 12 && core::mem::size_of::<WorkerJob>() == 12);

fn confirming(s: &State, now: u32) -> bool {
    s.requested
        && s.sent
        && !s.confirmed
        && !s.pending
        && !s.busy
        && now.wrapping_sub(s.last_sent) < 30000
}

// Only the copied job survives unlocking for radio access.
#[no_mangle]
#[inline(never)]
pub extern "C" fn lh_worker_take(
    s: &mut State,
    r: &ReadRetry,
    manual: &mut bool,
    now: u32,
    kind: u8,
    j: &mut WorkerJob,
) {
    *j = WorkerJob {
        generation: s.generation,
        ..Default::default()
    };
    match kind {
        1 => {
            j.target = s.target;
            j.attempt = s.attempt;
            j.recover = s.attempt != 0 && s.recover;
            s.pending = false;
            s.busy = true;
        }
        2 => {
            j.retry = r.pending && r.matches(s);
            j.recover = j.retry && r.recover;
            j.manual = *manual || (j.retry && r.manual);
            j.confirmation = confirming(s, now);
            *manual = false;
            s.reading = true;
        }
        _ => {}
    }
}
#[no_mangle]
pub extern "C" fn lh_worker_resume(
    s: &State,
    j: &WorkerJob,
    now: u32,
    blocked: bool,
    restricted: bool,
) -> bool {
    !blocked && s.generation == j.generation && (!restricted || confirming(s, now))
}
#[no_mangle]
pub extern "C" fn lh_worker_write_done(
    v1: bool,
    remote: bool,
    target: u8,
    sent: bool,
    value: i32,
) -> bool {
    sent && (remote || !v1 || !matches!(value, 0x100 | 0x101) || lh_target_confirmed(target, value))
}
#[no_mangle]
#[inline(never)]
pub extern "C" fn lh_worker_read_done(
    s: &mut State,
    r: &mut ReadRetry,
    j: &WorkerJob,
    now: u32,
    allowed: bool,
    ok: bool,
    value: i32,
    error: u8,
    ble: i32,
    recover: bool,
    defer: bool,
    random: u32,
) -> u8 {
    s.reading = false;
    if s.generation != j.generation {
        *r = ReadRetry::default();
        return 0;
    }
    if !allowed {
        return 0;
    }
    if !r.matches(s) {
        *r = ReadRetry::default();
    }
    // Postpone once without consuming an attempt or repeating an address scan.
    if defer && error == 1 && !j.manual && !j.confirmation && !r.memory {
        r.generation = j.generation;
        r.due = now.wrapping_add(750);
        r.memory = true;
        if j.retry {
            r.recover = false;
        }
        return 1;
    }
    if !j.retry && !ok {
        r.generation = j.generation;
        r.due = now.wrapping_add(crate::worker::lh_worker_backoff(false, 0, random));
        r.pending = true;
        r.recover = recover;
        r.manual = j.manual;
        return 0;
    }
    *r = ReadRetry::default();
    let before = s.confirmed;
    lh_read_result(s, j.generation, value, now, error, ble);
    if !before && s.confirmed {
        2
    } else {
        0
    }
}

// Called under the lock after radio I/O. A group retry yields the radio;
// an individual retry retains the job and waits outside the lock.
#[no_mangle]
#[inline(never)]
pub extern "C" fn lh_worker_after_write(
    s: &mut State,
    j: &mut WorkerJob,
    now: u32,
    random: u32,
    recover: bool,
    sent: bool,
    value: i32,
    error: u8,
    ble: i32,
    done: bool,
    confirmed: &mut bool,
) -> u32 {
    if !done && j.attempt < 2 && s.generation == j.generation {
        let delay = crate::worker::lh_worker_backoff(true, j.attempt, random);
        if lh_defer_group(
            s,
            j.generation,
            j.attempt.into(),
            now.wrapping_add(delay),
            recover,
        ) {
            return u32::MAX;
        }
        j.attempt += 1;
        j.recover = recover;
        return delay;
    }
    lh_write_result(s, j.generation, sent, value, now, error);
    s.ble_error = ble;
    *confirmed = s.generation == j.generation && s.confirmed;
    0
}
