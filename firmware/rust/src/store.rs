//! Typed ESP-IDF NVS operations. Handles belong to the calling RAII object.
//! Every key/value pointer stays valid for the duration of a synchronous call.
extern "C" {
    fn nvs_open(name: *const u8, mode: i32, h: *mut u32) -> i32;
    fn nvs_close(h: u32);
    fn nvs_commit(h: u32) -> i32;
    fn nvs_find_key(h: u32, key: *const u8, ty: *mut i32) -> i32;
    fn nvs_erase_key(h: u32, key: *const u8) -> i32;
    fn nvs_get_str(h: u32, key: *const u8, out: *mut u8, len: *mut usize) -> i32;
    fn nvs_set_str(h: u32, key: *const u8, data: *const u8) -> i32;
}
#[no_mangle]
unsafe extern "C" fn lh_store_open(name: *const u8, h: *mut u32) -> bool {
    nvs_open(name, 1, h) == 0
}
#[no_mangle]
unsafe extern "C" fn lh_store_close(h: u32) {
    nvs_close(h)
}
#[no_mangle]
unsafe extern "C" fn lh_store_has(h: u32, k: *const u8) -> bool {
    let mut ty = 0;
    nvs_find_key(h, k, &mut ty) == 0
}
unsafe fn save(h: u32, err: i32) -> bool {
    err == 0 && nvs_commit(h) == 0
}
#[no_mangle]
unsafe extern "C" fn lh_store_remove(h: u32, k: *const u8) -> bool {
    save(h, nvs_erase_key(h, k))
}
#[no_mangle]
unsafe extern "C" fn lh_store_string(h: u32, k: *const u8, out: *mut u8, mut len: usize) -> usize {
    if nvs_get_str(h, k, out, &mut len) == 0 {
        len
    } else {
        0
    }
}
#[no_mangle]
unsafe extern "C" fn lh_store_put(h: u32, k: *const u8, v: *const u8) -> bool {
    save(h, nvs_set_str(h, k, v))
}
macro_rules! number {
    ($t:ty,$get:ident,$put:ident,$read:ident,$write:ident) => {
        extern "C" {
            fn $get(h: u32, k: *const u8, v: *mut $t) -> i32;
            fn $put(h: u32, k: *const u8, v: $t) -> i32;
        }
        #[no_mangle]
        unsafe extern "C" fn $read(h: u32, k: *const u8, default: $t) -> $t {
            let mut v = 0;
            if $get(h, k, &mut v) == 0 {
                v
            } else {
                default
            }
        }
        #[no_mangle]
        unsafe extern "C" fn $write(h: u32, k: *const u8, v: $t) -> bool {
            save(h, $put(h, k, v))
        }
    };
}
number!(u8, nvs_get_u8, nvs_set_u8, lh_store_u8, lh_store_put8);
number!(u16, nvs_get_u16, nvs_set_u16, lh_store_u16, lh_store_put16);
number!(u32, nvs_get_u32, nvs_set_u32, lh_store_u32, lh_store_put32);
