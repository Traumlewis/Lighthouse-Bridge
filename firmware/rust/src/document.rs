//! Native HTTP/NVS documents. The caller retains the mutable input and
//! fixed-size node pool until the final use of the document. Index zero
//! terminates a sibling list. The root is stored separately.
use crate::status::Json;
use core::{
    ffi::{c_void, CStr},
    slice,
};
const INVALID: u8 = 1;
const FULL: u8 = 2;
const OBJECT: u8 = 1;
const ARRAY: u8 = 2;
const TEXT: u8 = 3;
const UINT: u8 = 4;
const NEG: u8 = 5;
const BOOL: u8 = 6;

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct Node {
    key: *const u8,
    data: usize,
    len: u16,
    first: u16,
    next: u16,
    kind: u8,
    reserved: u8,
}

struct Reader<'a> {
    rest: &'a mut [u8],
    pool: &'a mut [Node],
    used: usize,
}

fn hex(bytes: &[u8]) -> Result<u32, u8> {
    let mut value = 0;
    for &byte in bytes.get(..4).ok_or(INVALID)? {
        value = value * 16 + (byte as char).to_digit(16).ok_or(INVALID)?;
    }
    Ok(value)
}
impl Reader<'_> {
    fn take(&mut self, c: u8) -> bool {
        if self.rest.first() == Some(&c) {
            self.rest = &mut core::mem::take(&mut self.rest)[1..];
            true
        } else {
            false
        }
    }
    fn space(&mut self) {
        while matches!(self.rest.first(), Some(b' ' | b'\t' | b'\r' | b'\n')) {
            self.rest = &mut core::mem::take(&mut self.rest)[1..];
        }
    }
    fn text(&mut self) -> Result<(*const u8, u16), u8> {
        if !self.take(b'"') {
            return Err(INVALID);
        }
        let s = core::mem::take(&mut self.rest);
        let (mut i, mut n) = (0, 0);
        while let Some(&c) = s.get(i) {
            i += 1;
            match c {
                b'"' => {
                    s[n] = 0;
                    let (head, tail) = s.split_at_mut(i);
                    core::str::from_utf8(&head[..n]).map_err(|_| INVALID)?;
                    self.rest = tail;
                    return Ok((head.as_ptr(), n as u16));
                }
                0..=31 => return Err(INVALID),
                b'\\' => {
                    let esc = *s.get(i).ok_or(INVALID)?;
                    i += 1;
                    if esc == b'u' {
                        let mut cp = hex(&s[i..])?;
                        i += 4;
                        if (0xd800..=0xdbff).contains(&cp) {
                            if !s[i..].starts_with(b"\\u") {
                                return Err(INVALID);
                            }
                            let low = hex(&s[i + 2..])?;
                            if !(0xdc00..=0xdfff).contains(&low) {
                                return Err(INVALID);
                            }
                            i += 6;
                            cp = 0x10000 + ((cp - 0xd800) << 10) + low - 0xdc00;
                        }
                        let ch = char::from_u32(cp).ok_or(INVALID)?;
                        n += ch.encode_utf8(&mut s[n..i]).len();
                        continue;
                    }
                    s[n] = match esc {
                        b'"' | b'/' | b'\\' => esc,
                        b'n' => 10,
                        b't' => 9,
                        b'r' => 13,
                        b'b' => 8,
                        b'f' => 12,
                        _ => return Err(INVALID),
                    };
                }
                _ => s[n] = c,
            }
            n += 1;
        }
        Err(INVALID)
    }
    fn read(&mut self, depth: u8, keep: bool, filter: Option<&[Node]>) -> Result<Node, u8> {
        self.space();
        let mut node = Node::default();
        match self.rest.first().copied().ok_or(INVALID)? {
            c @ (b'{' | b'[') => {
                if depth == 0 {
                    return Err(INVALID);
                }
                self.take(c);
                let object = c == b'{';
                node.kind = if object { OBJECT } else { ARRAY };
                let close = if object { b'}' } else { b']' };
                self.space();
                let mut last = 0;
                if !self.take(close) {
                    loop {
                        self.space();
                        let mut key = core::ptr::null();
                        let mut store = keep;
                        if object {
                            let (p, len) = self.text()?;
                            key = p;
                            // All keys point into disjoint terminated input spans.
                            let name = unsafe { CStr::from_ptr(p.cast()) };
                            if name.to_bytes().len() != len as usize {
                                return Err(INVALID);
                            }
                            if let Some(fields) = filter {
                                store = fields.iter().any(|f| {
                                    !f.key.is_null()
                                        && unsafe { CStr::from_ptr(f.key.cast()) } == name
                                });
                            }
                            let mut idx = node.first;
                            while idx != 0 {
                                let f = &self.pool[idx as usize - 1];
                                if unsafe { CStr::from_ptr(f.key.cast()) } == name {
                                    return Err(INVALID);
                                }
                                idx = f.next;
                            }
                            self.space();
                            if !self.take(b':') {
                                return Err(INVALID);
                            }
                        }
                        let mut child = self.read(depth - 1, store, None)?;
                        if store {
                            child.key = key;
                            *self.pool.get_mut(self.used).ok_or(FULL)? = child;
                            self.used += 1;
                            if last == 0 {
                                node.first = self.used as u16
                            } else {
                                self.pool[last - 1].next = self.used as u16
                            }
                            last = self.used;
                        }
                        self.space();
                        if self.take(close) {
                            break;
                        }
                        if !self.take(b',') {
                            return Err(INVALID);
                        }
                    }
                }
            }
            b'"' => {
                let (p, len) = self.text()?;
                node.kind = TEXT;
                node.data = p as usize;
                node.len = len;
            }
            c @ (b't' | b'f' | b'n') => {
                let word: &[u8] = match c {
                    b't' => b"true",
                    b'f' => b"false",
                    _ => b"null",
                };
                for &ch in word {
                    if !self.take(ch) {
                        return Err(INVALID);
                    }
                }
                if c != b'n' {
                    node.kind = BOOL;
                    node.data = (c == b't') as usize
                }
            }
            _ => {
                let neg = self.take(b'-');
                let mut num = 0u32;
                if !self.take(b'0') {
                    if !matches!(self.rest.first(), Some(b'1'..=b'9')) {
                        return Err(INVALID);
                    }
                    while let Some(&c @ b'0'..=b'9') = self.rest.first() {
                        num = num
                            .checked_mul(10)
                            .and_then(|v| v.checked_add((c - b'0') as u32))
                            .ok_or(INVALID)?;
                        self.take(c);
                    }
                }
                if neg && num > 0x80000000 {
                    return Err(INVALID);
                }
                node.kind = if neg && num != 0 { NEG } else { UINT };
                node.data = num as usize;
            }
        }
        Ok(node)
    }
}

// Input, root, used and pool must be disjoint, caller-owned storage.
#[no_mangle]
pub unsafe extern "C" fn lh_document_parse(
    input: *mut u8,
    len: usize,
    root: &mut Node,
    pool: *mut Node,
    capacity: u16,
    used: &mut u16,
    filter: *const Node,
    count: u16,
) -> u8 {
    if input.is_null() || pool.is_null() || len == 0 || len > u16::MAX as usize {
        return INVALID;
    }
    let mut r = Reader {
        rest: slice::from_raw_parts_mut(input, len),
        pool: slice::from_raw_parts_mut(pool, capacity as usize),
        used: 0,
    };
    let fields = if filter.is_null() {
        None
    } else {
        Some(slice::from_raw_parts(filter, count as usize))
    };
    match r.read(8, true, fields) {
        Ok(value) => {
            r.space();
            if !r.rest.is_empty() {
                return INVALID;
            }
            *root = value;
            *used = r.used as u16;
            0
        }
        Err(e) => e,
    }
}
impl Node {
    unsafe fn write(&self, j: &Json, pool: &[Node]) -> Result<(), ()> {
        match self.kind {
            OBJECT | ARRAY => {
                let obj = self.kind == OBJECT;
                j.emit(if obj { b"{" } else { b"[" })?;
                let mut idx = self.first;
                while idx != 0 {
                    let field = pool.get(idx as usize - 1).ok_or(())?;
                    if obj {
                        j.quoted(CStr::from_ptr(field.key.cast()).to_bytes())?;
                        j.emit(b":")?
                    }
                    field.write(j, pool)?;
                    idx = field.next;
                    if idx != 0 {
                        j.emit(b",")?
                    }
                }
                j.emit(if obj { b"}" } else { b"]" })
            }
            TEXT => j.quoted(slice::from_raw_parts(
                self.data as *const u8,
                self.len as usize,
            )),
            UINT => j.number(b"", self.data as u32),
            NEG => j.signed(b"", (self.data as i32).wrapping_neg()),
            BOOL => j.flag(b"", self.data != 0),
            _ => j.emit(b"null"),
        }
    }
}
#[no_mangle]
pub unsafe extern "C" fn lh_document_write(
    root: &Node,
    pool: *const Node,
    used: u16,
    ctx: *mut c_void,
    sink: crate::status::Sink,
) -> bool {
    root.write(
        &Json { ctx, sink },
        slice::from_raw_parts(pool, used as usize),
    )
    .is_ok()
}
