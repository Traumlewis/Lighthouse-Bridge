#pragma once
#include "ota_format.h"

namespace bridge {
struct LegacyDashboard { const char* version; const char* etag; };
struct SlotVersion { char text[18] = {}; }; // Up to three five-digit numbers.

#ifdef LH_RUST_CONFIG
extern "C" bool lh_slot_chunk(const uint8_t*, size_t, const char*, const LegacyDashboard*,
                              size_t, SlotVersion*, bool*, const char**);
extern "C" bool lh_slot_version(const char*);
#endif
inline bool slotVersionValid(const char* value) {
#ifdef LH_RUST_CONFIG
  return lh_slot_version(value);
#else
  for (int field = 0; field < 3; ++field) {
    unsigned digits = 0;
    while (*value >= '0' && *value <= '9') {
      if (++digits > 5) return false;
      ++value;
    }
    if (!digits || *value++ != (field == 2 ? '\0' : '.')) return false;
  }
  return true;
#endif
}

// The SDK app descriptor contains the Arduino SDK revision. Look only in
// the verified image, never in the erased or leftover bytes after it.
template<class Read, unsigned N>
bool readSlotVersion(Read read, uint32_t length, const char* prefix,
                     const LegacyDashboard (&legacy)[N], SlotVersion& version) {
  constexpr unsigned step = 1024, overlap = 96;
  uint8_t bytes[step + overlap];
  const unsigned prefixLen = strlen(prefix);
  if (length < 288 || prefixLen + sizeof(version.text) > overlap) return false;
  bool product = false;
  const char* oldVersion = nullptr;
  for (uint32_t pos = 0; pos < length && pos < 0x40000; pos += step) {
    const unsigned size = length - pos < sizeof(bytes) ? length - pos : sizeof(bytes);
    if (!read(pos, bytes, size)) return false;
    if (!pos && (!classicEsp32Image(bytes) || bytes[23] != 1)) return false;
#ifdef LH_RUST_CONFIG
    if (!lh_slot_chunk(bytes, size, prefix, legacy, N, &version, &product, &oldVersion)) return false;
#else
    for (unsigned i = 0; i < size && i < step; ++i) {
      const auto* p = reinterpret_cast<const char*>(bytes + i);
      const unsigned left = size - i;
      if (*p == 'L') {
        if (left >= sizeof(kOtaProduct) && !memcmp(p,kOtaProduct,sizeof(kOtaProduct))) product = true;
        if (left >= prefixLen + sizeof(version.text) && !memcmp(p,prefix,prefixLen) &&
            slotVersionValid(p + prefixLen)) {
          if (version.text[0]) return false;
          strcpy(version.text,p + prefixLen);
        }
      } else if (*p == '"' && left >= 66 && p[65] == '"') {
        // Older firmware embeds a quoted SHA-256 ETag for its board-specific dashboard.
        for (const auto& entry : legacy)
          if (!memcmp(p + 1, entry.etag, 64)) oldVersion = entry.version;
      }
    }
#endif
  }
  if (!version.text[0] && oldVersion && slotVersionValid(oldVersion)) strcpy(version.text,oldVersion);
  return product && version.text[0];
}
} // namespace bridge
