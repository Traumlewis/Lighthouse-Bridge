//! Pure input handling. Board pin masks and physical I/O stay in the adapter.
use core::ffi::{c_char, CStr};

const DEBOUNCE_MS: u32 = 40;

#[repr(C)]
pub struct Binding {
    pub(crate) pin: i8,
    pub(crate) action: u8,
}

// SAFETY: action is a borrowed, NUL-terminated JSON string.
#[no_mangle]
pub unsafe extern "C" fn lh_button_parse(
    pin: i32,
    action: *const c_char,
    out: &mut Binding,
) -> bool {
    if !(-1..=48).contains(&pin) || action.is_null() {
        return false;
    }
    let action = match CStr::from_ptr(action).to_bytes() {
        b"disabled" => 0,
        b"all_on" => 1,
        b"all_off" => 2,
        _ => return false,
    };
    *out = Binding {
        pin: pin as i8,
        action,
    };
    true
}

#[no_mangle]
pub extern "C" fn lh_buttons_valid(pair: &[Binding; 2], allowed: u8, remote: bool) -> bool {
    for (i, button) in pair.iter().enumerate() {
        match button.action {
            0 if !remote && button.pin == -1 => (),
            1 | 2 if allowed & (1 << i) != 0 => (),
            _ => return false,
        }
    }
    (pair[0].pin < 0 || pair[0].pin != pair[1].pin) && (!remote || pair[0].action != pair[1].action)
}

#[repr(C)]
pub struct Debouncer {
    sample: bool,
    stable: bool,
    armed: bool,
    initialized: bool,
    changed: u32,
}

#[no_mangle]
pub extern "C" fn lh_button_poll(s: &mut Debouncer, released: bool, now: u32) -> bool {
    if !s.initialized {
        s.initialized = true;
        s.stable = released;
        s.sample = released;
        s.changed = now;
        return false;
    }
    if released != s.sample {
        s.sample = released;
        s.changed = now;
    }
    if now.wrapping_sub(s.changed) < DEBOUNCE_MS {
        return false;
    }
    // A held input at boot must never issue a command.
    if s.sample {
        s.stable = true;
        s.armed = true;
        return false;
    }
    if !s.stable {
        return false;
    }
    s.stable = false;
    core::mem::take(&mut s.armed)
}

#[repr(C)]
pub struct Press {
    wake: u32,
    started: u32,
    changed: u32,
    sample: u32,
    chord: bool,
}

#[repr(u8)]
pub enum Gesture {
    Wait,
    Sleep,
    First,
    Second,
    Exit,
}

#[no_mangle]
pub extern "C" fn lh_remote_poll(s: &mut Press, pressed: u32, now: u32) -> Gesture {
    if pressed != s.sample {
        s.sample = pressed;
        s.changed = now;
    }
    let elapsed = now.wrapping_sub(s.changed);
    if pressed == 3 {
        // Even an aborted two-button hold suppresses both single actions.
        s.chord = true;
        if elapsed >= 5000 {
            return Gesture::Exit;
        }
    }
    if pressed != 0 || elapsed < DEBOUNCE_MS || now.wrapping_sub(s.started) < 200 {
        return Gesture::Wait;
    }
    match (s.chord, s.wake) {
        (false, 1) => Gesture::First,
        (false, 2) => Gesture::Second,
        _ => Gesture::Sleep,
    }
}
