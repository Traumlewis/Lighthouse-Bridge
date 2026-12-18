#[path = "../firmware/rust/src/store.rs"]
mod store;
use std::sync::atomic::{AtomicI32, Ordering::SeqCst};
static COMMITS: AtomicI32 = AtomicI32::new(0);
static ERROR: AtomicI32 = AtomicI32::new(0);

#[no_mangle]
extern "C" fn nvs_commit(_: u32) -> i32 {
    COMMITS.fetch_add(1, SeqCst);
    ERROR.load(SeqCst)
}
#[no_mangle]
extern "C" fn nvs_set_u16(_: u32, _: *const u8, v: u16) -> i32 {
    if v == 1234 {
        0
    } else {
        -1
    }
}
#[no_mangle]
unsafe extern "C" fn nvs_get_u16(_: u32, _: *const u8, v: *mut u16) -> i32 {
    *v = 1234;
    ERROR.load(SeqCst)
}
#[no_mangle]
unsafe extern "C" fn nvs_get_str(_: u32, _: *const u8, p: *mut u8, len: *mut usize) -> i32 {
    let v = b"station\0";
    if !p.is_null() {
        if *len < v.len() {
            return -1;
        }
        std::ptr::copy_nonoverlapping(v.as_ptr(), p, v.len());
    }
    *len = v.len();
    0
}
extern "C" {
    fn lh_store_u16(h: u32, k: *const u8, fallback: u16) -> u16;
    fn lh_store_put16(h: u32, k: *const u8, v: u16) -> bool;
    fn lh_store_string(h: u32, k: *const u8, p: *mut u8, len: usize) -> usize;
}
#[test]
fn commit_and_fallback() {
    let key = b"discriminator\0".as_ptr();
    unsafe {
        assert_eq!(lh_store_u16(1, key, 42), 1234);
        assert!(lh_store_put16(1, key, 1234));
        assert!(!lh_store_put16(1, key, 0));
        assert_eq!(COMMITS.load(SeqCst), 1);
        ERROR.store(-1, SeqCst);
        assert!(!lh_store_put16(1, key, 1234));
        assert_eq!(COMMITS.load(SeqCst), 2);
        assert_eq!(lh_store_u16(1, key, 42), 42);
    }
}
#[test]
fn string_bounds() {
    let key = b"stations\0".as_ptr();
    let mut buffer = [0; 8];
    unsafe {
        assert_eq!(lh_store_string(1, key, std::ptr::null_mut(), 0), 8);
        assert_eq!(lh_store_string(1, key, buffer.as_mut_ptr(), 7), 0);
        assert_eq!(lh_store_string(1, key, buffer.as_mut_ptr(), 8), 8);
    }
    assert_eq!(&buffer, b"station\0");
}
