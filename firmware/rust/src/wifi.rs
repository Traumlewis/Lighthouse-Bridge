//! Boot and portal state live in the foreground loop. The adapter owns
//! radio operations, DNS, HTTP dispatch and writes to persistent storage.
use super::runtime::NetworkStart;

#[repr(u8)]
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Phase {
    Home,
    Local,
    Portal,
    Joining,
    Failed,
}

#[repr(C)]
pub struct State {
    started: u32,
    opened: u32,
    phase: Phase,
    timed: bool,
}

#[repr(u8)]
#[derive(Debug, PartialEq)]
pub enum Action {
    Wait,
    Serve,
    Setup,
    Restart,
    Retry,
    Exit,
    Handle,
}

#[repr(u8)]
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Operation {
    ConnectSaved,
    StartLocal,
    SaveCredentials,
    SaveHome,
}

type Run = extern "C" fn(Operation) -> bool;

#[no_mangle]
pub extern "C" fn lh_wifi_begin(
    state: &mut State,
    mode: NetworkStart,
    now: u32,
    run: Run,
) -> Action {
    state.started = now;
    state.timed = matches!(mode, NetworkStart::Setup);
    state.phase = match mode {
        NetworkStart::Home if run(Operation::ConnectSaved) => Phase::Home,
        NetworkStart::Local if run(Operation::StartLocal) => Phase::Local,
        _ => Phase::Portal,
    };
    if state.phase == Phase::Portal {
        Action::Setup
    } else {
        Action::Wait
    }
}

#[no_mangle]
pub extern "C" fn lh_wifi_join(state: &mut State, now: u32) {
    state.started = now;
    state.phase = Phase::Joining;
}

#[no_mangle]
pub extern "C" fn lh_wifi_step(state: &mut State, now: u32, online: bool, run: Run) -> Action {
    use Action::*;
    let timeout = now.wrapping_sub(state.started) >= 20_000;
    match state.phase {
        Phase::Local => Serve,
        Phase::Home if online => Serve,
        Phase::Home if timeout => {
            state.phase = Phase::Portal;
            Setup
        }
        Phase::Home => Wait,
        // A running join always finishes before the portal deadline is applied.
        Phase::Joining if online || timeout => {
            if online && run(Operation::SaveCredentials) && run(Operation::SaveHome) {
                Restart
            } else {
                state.phase = Phase::Failed;
                Retry
            }
        }
        Phase::Joining => Handle,
        Phase::Portal | Phase::Failed
            if state.timed && now.wrapping_sub(state.opened) >= 180_000 =>
        {
            Exit
        }
        Phase::Portal | Phase::Failed => Handle,
    }
}
#[repr(C)]
pub struct Credentials {
    ssid: [u8; 33],
    password: [u8; 65],
}
fn decode(mut s: &[u8], out: &mut [u8]) -> Option<usize> {
    let mut n = 0;
    while let Some((&c, rest)) = s.split_first() {
        s = rest;
        let byte = match c {
            b'+' => b' ',
            b'%' => {
                let a = (*s.first()? as char).to_digit(16)?;
                let b = (*s.get(1)? as char).to_digit(16)?;
                s = &s[2..];
                (a * 16 + b) as u8
            }
            c => c,
        };
        if byte == 0 || n + 1 >= out.len() {
            return None;
        }
        out[n] = byte;
        n += 1;
    }
    out[n] = 0;
    Some(n)
}
fn parse(body: &[u8], token: &[u8], out: &mut Credentials, home: bool) -> Option<()> {
    if token.len() != 32 || body.len() > 512 {
        return None;
    }
    let mut seen = 0;
    for field in body.split(|c| *c == b'&') {
        let i = field.iter().position(|c| *c == b'=')?;
        let v = &field[i + 1..];
        let flag = match &field[..i] {
            b"token" if v == token => 1,
            b"s" if home && decode(v, &mut out.ssid)? > 0 => 2,
            b"p" if home => {
                let n = decode(v, &mut out.password)?;
                if !(n == 0
                    || (8..=63).contains(&n)
                    || (n == 64 && out.password[..64].iter().all(u8::is_ascii_hexdigit)))
                {
                    return None;
                }
                4
            }
            _ => return None,
        };
        if seen & flag != 0 {
            return None;
        }
        seen |= flag;
    }
    (seen == if home { 7 } else { 1 }).then_some(())
}
// Inputs are borrowed until return. Caller wipes the output even on failure.
#[no_mangle]
pub unsafe extern "C" fn lh_wifi_form(
    body: *const u8,
    len: usize,
    token: *const u8,
    n: usize,
    out: &mut Credentials,
    home: bool,
) -> bool {
    if body.is_null() || token.is_null() {
        return false;
    }
    parse(
        core::slice::from_raw_parts(body, len),
        core::slice::from_raw_parts(token, n),
        out,
        home,
    )
    .is_some()
}
#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn transitions() {
        use Action::*;
        extern "C" fn ok(_: Operation) -> bool {
            true
        }
        extern "C" fn fail(_: Operation) -> bool {
            false
        }
        extern "C" fn no_mode(op: Operation) -> bool {
            op != Operation::SaveHome
        }
        let mut s = State {
            started: 0,
            opened: 0,
            phase: Phase::Home,
            timed: false,
        };
        let start = u32::MAX - 1000;
        assert_eq!(lh_wifi_begin(&mut s, NetworkStart::Home, start, ok), Wait);
        assert_eq!(lh_wifi_step(&mut s, 18998, false, ok), Wait);
        assert_eq!(lh_wifi_step(&mut s, 18999, true, ok), Serve);
        assert_eq!(lh_wifi_step(&mut s, 18999, false, ok), Setup);
        assert_eq!(lh_wifi_step(&mut s, 500000, true, ok), Handle);
        assert_eq!(lh_wifi_begin(&mut s, NetworkStart::Home, 0, fail), Setup);
        assert_eq!(lh_wifi_begin(&mut s, NetworkStart::Local, 0, fail), Setup);
        assert_eq!(lh_wifi_step(&mut s, 500000, false, ok), Handle);
        assert_eq!(lh_wifi_begin(&mut s, NetworkStart::Local, 0, ok), Wait);
        assert_eq!(lh_wifi_step(&mut s, 1, false, ok), Serve);
        assert_eq!(lh_wifi_begin(&mut s, NetworkStart::Setup, 0, ok), Setup);
        s.opened = start;
        assert_eq!(lh_wifi_step(&mut s, 178998, false, ok), Handle);
        assert_eq!(lh_wifi_step(&mut s, 178999, false, ok), Exit);
        lh_wifi_join(&mut s, 178998);
        assert_eq!(lh_wifi_step(&mut s, 198997, false, ok), Handle);
        assert_eq!(lh_wifi_step(&mut s, 198998, false, ok), Retry);
        assert_eq!(lh_wifi_step(&mut s, 198999, false, ok), Exit);
        for save in [fail as Run, no_mode] {
            lh_wifi_join(&mut s, 0);
            assert_eq!(lh_wifi_step(&mut s, 1, true, save), Retry);
            assert_eq!(s.phase, Phase::Failed);
        }
        lh_wifi_join(&mut s, 0);
        assert_eq!(lh_wifi_step(&mut s, 20000, true, ok), Restart);
    }
    #[test]
    fn forms() {
        let mut out = Credentials {
            ssid: [0; 33],
            password: [0; 65],
        };
        let token = b"0123456789abcdef0123456789abcdef";
        let local = b"token=0123456789abcdef0123456789abcdef";
        assert!(parse(local, token, &mut out, false).is_some());
        assert!(parse(local, token, &mut out, true).is_none());
        assert!(parse(
            b"token=0123456789abcdef0123456789abcdef&s=A%2BB+C&p=%26%3D%25abcde",
            token,
            &mut out,
            true
        )
        .is_some());
        assert_eq!(&out.ssid[..6], b"A+B C\0");
        assert_eq!(&out.password[..9], b"&=%abcde\0");
        for bad in [
            b"token=0123456789abcdef0123456789abcdef&s=a&s=b&p=".as_slice(),
            b"token=0123456789abcdef0123456789abcdef&s=%00&p=",
            b"token=0123456789abcdef0123456789abcdef&s=a&p=short",
            b"token=bad&s=a&p=",
        ] {
            assert!(parse(bad, token, &mut out, true).is_none());
        }
    }
}
