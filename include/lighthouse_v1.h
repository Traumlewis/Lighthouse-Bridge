#pragma once
#ifdef LH_RUST_CONFIG
#include "rs_config.h"
#endif
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace bridge {
constexpr int kV1LastOn = 0x100;
constexpr int kV1LastOff = 0x101;
constexpr int kV1LastUnknown = 0x102;

inline bool parseBsid(const char* text, uint32_t& result) {
#ifdef LH_RUST_CONFIG
  return lh_parse_bsid(text, &result);
#else
  if (!text || std::strlen(text) != 8) return false;
  uint32_t value = 0;
  for (unsigned i = 0; i < 8; ++i) {
    const unsigned c = static_cast<unsigned char>(text[i]);
    unsigned digit;
    if (c >= '0' && c <= '9') digit = c - '0';
    else if ((c | 32) >= 'a' && (c | 32) <= 'f') digit = (c | 32) - 'a' + 10;
    else return false;
    value = value * 16 + digit;
  }
  result = value;
  return value != 0;
#endif
}

// Wire layout cross-checked against ShayBox/Lighthouse (MIT).
#ifdef LH_RUST_CONFIG
extern "C" void lh_v1_command(uint8_t*,uint32_t,bool);
#endif
inline void v1PowerCommand(uint8_t (&command)[20], uint32_t bsid, bool on) {
#ifdef LH_RUST_CONFIG
  lh_v1_command(command,bsid,on);
#else
  std::memset(command, 0, sizeof(command));
  command[0] = 0x12;
  if (!on) { command[1] = 2; command[3] = 1; }
  for (unsigned i = 0; i < 4; ++i) command[4 + i] = bsid >> (8 * i);
#endif
}

// This characteristic echoes a received command, never the motor state.
#ifdef LH_RUST_CONFIG
extern "C" int32_t lh_v1_echo(const uint8_t*);
#endif
inline int v1Readback(const uint8_t* value, size_t size) {
#ifdef LH_RUST_CONFIG
  return size<4 ? -1 : lh_v1_echo(value);
#else
  if (size < 4) return -1;
  if (value[0] == 0 && value[1] == 0x12 && value[2] == 0) {
    if (value[3] == 0) return kV1LastOn;
    if (value[3] == 1) return kV1LastOff;
  }
  return kV1LastUnknown;
#endif
}
}
