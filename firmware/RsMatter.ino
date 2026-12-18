#define LH_FIRMWARE_VERSION "0.1.129"
#include <Arduino.h>
// Owner 0.1.7 commissioning left only 692 bytes of the 16-KiB task stack.
// Move 2 KiB here from the compile-checked Rust future arena; their sum stays 32 KiB.
SET_LOOP_TASK_STACK_SIZE(18432);
#define LH_RUST_CONFIG 1
#define LH_RUST_STATUS 1
#define LH_RUST_HTTP 1
#define LH_RUST_SCAN 1
#include "main.cpp"
