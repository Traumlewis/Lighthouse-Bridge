#pragma once
#include "ota_format.h"
#include <algorithm>
#include <cstddef>

namespace bridge {
#ifdef LH_RUST_CONFIG
struct OtaState {
  bool prepared, uploading, succeeded, candidate;
};
static_assert(sizeof(OtaState) == 4, "Rust OTA state layout");
enum class UploadEvent : uint8_t { Start, Data, End, Abort, Commit };
enum class UploadAction : uint8_t { Ignore, Begin, Feed, Finish, Cancel, Invalid, Commit, Denied };
extern "C" UploadAction lh_upload_event(const OtaState&, UploadEvent, bool, bool, bool, bool, bool);
extern "C" bool lh_upload_raw_valid(bool, size_t, size_t, size_t);
extern "C" bool lh_ota_ready(const OtaState&, bool);
extern "C" bool lh_ota_can_cancel(const OtaState&);
extern "C" bool lh_ota_expired(const OtaState&, uint32_t, uint32_t);
extern "C" bool lh_ota_can_switch(const OtaState&, bool, bool, bool, bool, bool, bool);
extern "C" bool lh_ota_chunk(const uint8_t*, size_t, uint32_t, uint32_t, uint32_t*, bool*);
#endif
// IO supplies inactive-slot writes and incremental SHA-256. finish() validates
// the stream only; the HTTP handler must authorize the full request before commit.
template <typename IO> class OtaReceiver {
 public:
  explicit OtaReceiver(IO& io) : io(io) {}
  bool started = false, ready = false;
  void abort() { if (started) io.abort(); started = ready = false; }
  void reset() { abort(); prefixCount = expected = received = match = 0; product = false; }
  const char* feed(uint8_t* bytes, size_t count, uint32_t capacity) {
    if (ready) return reject("OTA_INVALID");
    if (prefixCount < sizeof(prefix)) {
      const size_t take = std::min(count, sizeof(prefix) - prefixCount);
      std::memcpy(prefix + prefixCount, bytes, take);
      prefixCount += take; bytes += take; count -= take;
      if (prefixCount < sizeof(prefix)) return nullptr;
      if (!parseOtaHeader(prefix, capacity, expected, digest) || !classicEsp32Image(prefix + kOtaHeaderSize))
        return reject("OTA_INVALID");
      if (!io.begin(expected)) return reject("OTA_WRITE_FAILED");
      started = true;
      const char* error = feed(prefix + kOtaHeaderSize, 288, capacity);
      if (error) return error;
    }
    if (!count) return nullptr;
#ifdef LH_RUST_CONFIG
    if (!started || !lh_ota_chunk(bytes, count, expected, received, &match, &product))
      return reject("OTA_INVALID");
#else
    if (!started || count > expected - received) return reject("OTA_INVALID");
    for (size_t i = 0; i < count; ++i) {
      if (bytes[i] == static_cast<uint8_t>(kOtaProduct[match])) {
        if (++match == sizeof(kOtaProduct) - 1) { product = true; match = 0; }
      } else match = bytes[i] == static_cast<uint8_t>(kOtaProduct[0]) ? 1 : 0;
    }
#endif
    if (!io.write(bytes, count)) return reject("OTA_WRITE_FAILED");
    received += count;
    return nullptr;
  }
  const char* finish() {
    if (!started || ready || received != expected || !product) return reject("OTA_INVALID");
    uint8_t actual[32];
    if (!io.finishHash(actual) || std::memcmp(actual, digest, 32)) return reject("OTA_INVALID");
    ready = true;
    return nullptr;
  }
  // Called only after the firmware writer successfully selects the next boot slot.
  void committed() { started = ready = false; }
 private:
  IO& io;
  uint8_t prefix[kOtaHeaderSize + 288]{}, digest[32]{};
  size_t prefixCount = 0;
  uint32_t expected = 0, received = 0;
  uint32_t match = 0;
  bool product = false;
  const char* reject(const char* error) { abort(); return error; }
};
} // namespace bridge
