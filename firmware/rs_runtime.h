#pragma once
#include <stddef.h>
#include <stdint.h>
struct RsStation { uint16_t endpoint; char name[41]; char unique[40]; };
struct RsConfig { uint32_t passcode; uint16_t discriminator, count; RsStation stations[16]; char serial[33]; };
extern "C" {
bool lh_rs_init_diagnostics();
uint32_t lh_rs_allocation_failures();
#if defined(CONFIG_IDF_TARGET_ESP32C3)
uint32_t lh_rs_failures_2312();
uint32_t lh_rs_failures_dma();
#endif
void lh_rs_emit_network_diagnostics();
bool lh_rs_begin(const RsConfig* configuration);
int lh_rs_pump();
#if !defined(CONFIG_IDF_TARGET_ESP32C3)
void lh_rs_stop();
void lh_rs_mdns_recovery(bool local);
#endif
bool lh_rs_open();
bool lh_rs_pending();
size_t lh_rs_stack_bytes();
size_t lh_rs_task_bytes();
size_t lh_rs_arena_bytes();
size_t lh_rs_arena_used();
bool lh_rs_info(char* code,size_t capacity,bool* paired,bool* open);
bool lh_queue_power(uint16_t endpoint,unsigned command);
uint32_t lh_rs_observed(uint16_t endpoint);
}
