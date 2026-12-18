//! One locked pass over the worker queue. Borrow one row at a time so the
//! worker need not copy all station states onto the BLE task stack.
use core::ffi::c_void;
#[repr(C)]
#[derive(Default)]
pub struct Row {
    age: u32,
    since_read: u32,
    observed: i32,
    attempt: u8,
    failures: u8,
    pending: bool,
    group: bool,
    command_due: bool,
    fresh: bool,
    confirm: bool,
    urgent: bool,
    eligible: bool,
    refresh: bool,
    retry: bool,
    due: bool,
    manual: bool,
    reachable: bool,
    never: bool,
}
impl Row {
    fn due(&self) -> bool {
        if !self.eligible {
            return false;
        }
        if self.retry {
            return self.due;
        }
        let interval = if self.confirm {
            2000
        } else if self.failures == 1 {
            5000
        } else if !self.reachable {
            30000
        } else if matches!(self.observed, 1 | 8 | 9) {
            2000
        } else {
            15000
        };
        self.manual || self.never || self.since_read >= interval
    }
}
#[repr(C)]
pub struct Plan {
    slot: i8,
    kind: u8,
    resume: bool,
}
const IDLE: u8 = 0;
const WRITE: u8 = 1;
const READ: u8 = 2;
const IDENTIFY: u8 = 3;
const SCAN: u8 = 4;

#[no_mangle]
pub unsafe extern "C" fn lh_worker_plan(
    ctx: *const c_void,
    load: unsafe extern "C" fn(*const c_void, u8, &mut Row),
    cursor: u8,
    quiet: bool,
    remote: bool,
    identify: i8,
    scan: bool,
    resume_slot: i8,
    read_cursor: &mut u8,
    out: &mut Plan,
) {
    let (mut command, mut priority) = (-1i8, 5u16);
    let (mut confirmation, mut oldest, mut normal) = (-1i8, -1i8, -1i8);
    let mut distance = 16;
    let mut age = 0;
    let (mut group_wait, mut urgent) = (false, false);
    let (mut can_refresh, mut confirming) = (false, false);
    for offset in 0..16 {
        let i = ((cursor + offset) % 16) as i8;
        let mut r = Row::default();
        load(ctx, i as u8, &mut r);
        if i == resume_slot {
            can_refresh = r.refresh;
            confirming = r.confirm
        }
        if r.pending && r.command_due {
            let rank = if !r.group {
                0
            } else if r.attempt != 0 {
                2 + u16::from(r.attempt)
            } else if r.fresh {
                1
            } else {
                2
            };
            if rank < priority {
                command = i;
                priority = rank
            }
        }
        if r.group && r.confirm {
            group_wait = true;
            urgent |= r.urgent
        }
        if !r.due() {
            continue;
        }
        if r.confirm && confirmation < 0 {
            confirmation = i
        }
        if r.refresh && r.age > age {
            oldest = i;
            age = r.age
        }
        // Preserve the ordinary read rotation across priority refreshes.
        let steps = (i as u8).wrapping_sub(*read_cursor) & 15;
        if steps < distance {
            distance = steps;
            normal = i
        }
    }
    let slow = command >= 0 && priority >= 2;
    let verify = command >= 0 && priority != 0 && (urgent || (slow && group_wait));
    // After a recovery scan a new command may have arrived under a new lock.
    out.resume =
        command < 0 || (slow && !remote && !quiet && can_refresh) || (verify && confirming);
    let preferred = if confirmation >= 0 {
        confirmation
    } else {
        oldest
    };
    (out.slot, out.kind) = if verify && confirmation >= 0 {
        (confirmation, READ)
    } else if verify && slow {
        (-1, IDLE)
    } else if slow && !quiet && preferred >= 0 {
        (preferred, READ)
    } else if command >= 0 {
        (command, WRITE)
    } else if identify >= 0 {
        (identify, IDENTIFY)
    } else if scan && !quiet {
        (-1, SCAN)
    } else if confirmation >= 0 {
        (confirmation, READ)
    } else if quiet || remote {
        (-1, IDLE)
    } else if oldest >= 0 {
        (oldest, READ)
    } else if normal >= 0 {
        *read_cursor = (normal as u8 + 1) & 15;
        (normal, READ)
    } else {
        (-1, IDLE)
    };
}

#[no_mangle]
pub extern "C" fn lh_worker_backoff(write: bool, attempt: u8, random: u32) -> u32 {
    let base = if write {
        600 * (u32::from(attempt) + 1)
    } else {
        350
    };
    base + random % 301
}

// One locked admission decision and one exit decision per worker turn.
#[no_mangle]
pub extern "C" fn lh_worker_admit(paused: bool, dashboard: bool, quiet: bool) -> u8 {
    if paused || dashboard {
        0
    } else if quiet {
        2
    } else {
        1
    }
}
#[no_mangle]
pub extern "C" fn lh_worker_exit(
    remote: bool,
    paused: bool,
    linked: bool,
    selected: i8,
    cursor: &mut u8,
) -> u32 {
    if selected >= 0 {
        *cursor = (selected as u8 + 1) & 15;
    }
    if remote && paused && !linked {
        0
    } else if selected >= 0 {
        150
    } else {
        20
    }
}
