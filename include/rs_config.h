#pragma once
#include <stddef.h>
#include <cstdint>

// Borrow NUL-terminated strings for one call. No ownership crosses the ABI.
extern "C" {
// All pointers refer to request-local staging state.
bool lh_reserve_slot(uint16_t*, uint32_t);
uint32_t lh_station_slot(uint16_t*);
uint32_t lh_station_identity(uint32_t*, uint32_t, bool, bool);
bool lh_valid_hostname(const char*);
bool lh_valid_station_name(const char*);
bool lh_valid_room_name(const char*);
bool lh_normalize_mac(const char*, char*); // 18-byte destination
bool lh_parse_bsid(const char*, uint32_t*);
}

struct RsNames { char ap[33],host[33]; };
extern "C" {
bool lh_bundle_names(const char*,const char*);
bool lh_device_names(const char*,const uint8_t*,RsNames*);
uint8_t lh_auth_record(size_t,size_t,size_t);
bool lh_reset_key(const char*);
uint8_t lh_device_action(const char*,size_t,size_t,bool,bool);
bool lh_preview_fresh(uint32_t,uint32_t);
bool lh_restart_ready(uint32_t,uint32_t,bool,bool);
bool lh_reset_boot(void*,uint8_t (*)(void*,uint8_t));
}
