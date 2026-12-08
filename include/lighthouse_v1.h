#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace bridge {
constexpr int kV1LastOn = 0x100;
constexpr int kV1LastOff = 0x101;
constexpr int kV1LastUnknown = 0x102;

inline bool parseBsid(const char* text, uint32_t& result) {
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
}

// Wire layout cross-checked against ShayBox/Lighthouse (MIT).
inline void v1PowerCommand(uint8_t (&command)[20], uint32_t bsid, bool on) {
  std::memset(command, 0, sizeof(command));
  command[0] = 0x12;
  if (!on) { command[1] = 2; command[3] = 1; }
  for (unsigned i = 0; i < 4; ++i) command[4 + i] = bsid >> (8 * i);
}

// This characteristic echoes a received command, never the motor state.
inline int v1Readback(const uint8_t* value, size_t size) {
  if (size < 4) return -1;
  if (value[0] == 0 && value[1] == 0x12 && value[2] == 0) {
    if (value[3] == 0) return kV1LastOn;
    if (value[3] == 1) return kV1LastOff;
  }
  return kV1LastUnknown;
}
}
