#pragma once
#ifdef LH_RUST_CONFIG
#include "rs_config.h"
#endif
#include "lighthouse_v1.h"
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <cctype>

namespace bridge {
constexpr unsigned kStations = 16;
constexpr uint32_t kRetiredGroupId = 5;
constexpr uint32_t kMaxStationId = 0x7fffffffU;
inline uint32_t hueKey(uint32_t mac24, uint32_t stationId) {
  return ((mac24 << 7) + stationId - 1) & 0x7fffffffU;
}
inline uint32_t stationIdFromHue(uint32_t mac24, uint32_t key) {
  const uint32_t id = ((key - (mac24 << 7)) & 0x7fffffffU) + 1;
  return id == kRetiredGroupId || id > kMaxStationId ? 0 : id;
}
inline bool validDeviceName(const char* value) {
#ifdef LH_RUST_CONFIG
  return lh_valid_hostname(value);
#else
  if (!value || !*value || std::strlen(value) > 32) return false;
  const size_t length = std::strlen(value);
  for (size_t i = 0; i < length; ++i) {
    const char c = value[i];
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
          (c == '-' && i && i + 1 < length))) return false;
  }
  return true;
#endif
}
constexpr char kService[] = "00001523-1212-efde-1523-785feabcd124";
constexpr char kPower[] = "00001525-1212-efde-1523-785feabcd124";
enum class Target : uint8_t { Sleep = 0x00, On = 0x01, Standby = 0x02 };

inline bool isConnectableLegacyAdvertisement(uint8_t eventType) {
  // Legacy HCI reports use enum values, not extended-advertising bit flags:
  // ADV_IND = 0, ADV_DIRECT_IND = 1. Scan responses are not advertisements.
  return eventType == 0 || eventType == 1;
}

inline bool parseTarget(const char* text, Target& out, bool allowStandby = false) {
  if (text && std::strcmp(text, "on") == 0) { out = Target::On; return true; }
  if (text && std::strcmp(text, "sleep") == 0) { out = Target::Sleep; return true; }
  if (allowStandby && text && std::strcmp(text, "standby") == 0) { out = Target::Standby; return true; }
  return false;
}
inline const char* targetName(Target target) { return target == Target::On ? "on" : target == Target::Standby ? "standby" : "sleep"; }
inline const char* observedName(int value) {
  switch (value) {
    case 0x00: return "sleep";
    case 0x02: return "standby";
    case 0x0b: return "on";
    case 0x01: case 0x08: case 0x09: return "booting";
    default: return "unknown";
  }
}
inline bool normalizeMac(const char* input, char* out) {
#ifdef LH_RUST_CONFIG
  return lh_normalize_mac(input, out);
#else
  if (!input || std::strlen(input) != 17) return false;
  for (unsigned i = 0; i < 17; ++i) {
    const unsigned char c = input[i];
    if (i % 3 == 2) { if (c != ':') return false; }
    else if (!std::isxdigit(c)) return false;
    out[i] = std::toupper(c);
  }
  out[17] = '\0';
  return true;
#endif
}
// Espalexa interpolates names into JSON/XML; reject delimiters it doesn't escape.
inline bool validName(const char* name) {
#ifdef LH_RUST_CONFIG
  return lh_valid_station_name(name);
#else
  if (!name || !*name || std::strlen(name) > 40) return false;
  bool visible = false;
  for (const unsigned char* c = reinterpret_cast<const unsigned char*>(name); *c; ++c) {
    if (*c < 32 || *c == 127 || std::strchr("\"\\<>&", *c)) return false;
    visible |= *c != ' ';
  }
  return visible;
#endif
}

struct StationConfig {
  uint32_t id = 0; // Fixed local/API slot ID, 1..16; unchanged until removal.
  uint32_t hueId = 0; // Stable Alexa identity, independent of list numbering.
  uint32_t bsid = 0; // Nonzero only for HTC Lighthouse V1.
  char name[41] = {};
  char mac[18] = {};
  uint8_t addressType = 1;
  bool alexaCompat = false;
  Target offState = Target::Sleep;
};
inline bool matterStation(const StationConfig& config) {
  return config.id && config.mac[0];
}
inline Target offTarget(const StationConfig& config) {
  return config.offState;
}
enum class StationError : uint8_t {
  None, NoMemory, NoClient, ConnectFailed, PowerCharacteristicMissing,
  ReadFailed, WriteFailed, IdentifyUnsupported,
};
struct StationState {
  Target requested = Target::Sleep;
  bool hasRequest = false;
  bool pending = false;
  bool busy = false;
  bool sent = false;
  bool commandConfirmed = false;
  bool reading = false;
  bool reachable = false;
  uint8_t readFailures = 0;
  bool groupCommand = false;
  int bleError = 0;
  uint32_t lastReadAttemptMs = 0;
  uint32_t requestedMs = 0;
  uint32_t generation = 0;
  uint32_t lastSentMs = 0;
  uint32_t observedMs = 0;
  int observed = -1;

  StationError error = StationError::None;
  uint32_t commandRetryDueMs = 0;
  uint8_t commandAttempt = 0;
  bool commandRecoverAddress = false;
};
using StationReading = StationState;
inline const char* stationErrorName(StationError error) {
  switch (error) {
    case StationError::NoMemory: return "BLE_NO_MEMORY";
    case StationError::NoClient: return "BLE_NO_CLIENT";
    case StationError::ConnectFailed: return "BLE_CONNECT_FAILED";
    case StationError::PowerCharacteristicMissing: return "POWER_CHARACTERISTIC_MISSING";
    case StationError::ReadFailed: return "BLE_READ_FAILED";
    case StationError::WriteFailed: return "BLE_WRITE_FAILED";
    case StationError::IdentifyUnsupported: return "IDENTIFY_UNSUPPORTED";
    case StationError::None: return "";
  }
  return "";
}
#ifdef LH_RUST_CONFIG
extern "C" bool lh_measured_on(int32_t);
#endif
inline bool measuredOn(const StationState& state) {
#ifdef LH_RUST_CONFIG
  return lh_measured_on(state.observed);
#else
  return state.observed == 0x0b || state.observed == 0x01 ||
         state.observed == 0x08 || state.observed == 0x09;
#endif
}
constexpr uint32_t kMeasurementLifetimeMs = 60000;
inline bool freshMeasurement(const StationReading& state, uint32_t now) {
  return state.reachable && state.observed >= 0 && now - state.observedMs < kMeasurementLifetimeMs;
}
inline bool knownV1Command(int observed) {
  return observed == kV1LastOn || observed == kV1LastOff;
}
#ifdef LH_NATIVE_IDF
static_assert(kMeasurementLifetimeMs==60000 && kStations==16, "Rust station limits");
extern "C" bool lh_station_on(const StationState*,bool);
extern "C" bool lh_station_reachable(const StationState*,bool,uint32_t);
extern "C" bool lh_station_occupied(const StationState*,bool);
extern "C" bool lh_queue_target(const StationConfig*,StationState*,int,Target,bool,bool,uint32_t);
inline bool matterOn(const StationConfig& config,const StationState& state) {
  return lh_station_on(&state,config.bsid!=0);
}
inline bool matterReachable(const StationConfig& config,const StationState& state,uint32_t now) {
  return lh_station_reachable(&state,config.bsid!=0,now);
}
#else
inline bool matterOn(const StationConfig& config, const StationState& state) {
  return config.bsid ? state.observed == kV1LastOn : measuredOn(state);
}
inline bool matterReachable(const StationConfig& config, const StationState& state, uint32_t now) {
  return freshMeasurement(state, now) && (!config.bsid || knownV1Command(state.observed));
}
#endif
constexpr uint32_t kHueTargetWindowMs = 30000;
inline bool hueTargetPending(const StationReading& state, uint32_t now) {
  // Owner-approved Alexa compatibility window. Never change measured data or
  // reachability; expiry/command completion immediately restores measured ON.
  return state.hasRequest && (state.pending || state.busy) &&
         now - state.requestedMs < kHueTargetWindowMs;
}
inline bool hueOn(const StationState& state, uint32_t now) {
  return hueTargetPending(state, now) ? state.requested == Target::On : measuredOn(state);
}
constexpr uint32_t kCommandConfirmationWindowMs = 30000;
#ifdef LH_RUST_CONFIG
extern "C" bool lh_target_confirmed(uint8_t,int32_t);
#endif
inline bool matchesTarget(Target target, int observed) {
#ifdef LH_RUST_CONFIG
  return lh_target_confirmed(uint8_t(target),observed);
#else
  if (observed >= kV1LastOn)
    return (target == Target::On && observed == kV1LastOn) ||
           (target == Target::Sleep && observed == kV1LastOff);
  return observed == (target == Target::On ? 0x0b : static_cast<int>(target));
#endif
}
inline bool v1WriteNeedsRetry(const StationConfig& config, Target target, bool sent, int observed) {
  return config.bsid && sent && knownV1Command(observed) && !matchesTarget(target, observed);
}
inline bool awaitingConfirmation(const StationReading& state, uint32_t now) {
  return state.hasRequest && state.sent && !state.commandConfirmed &&
         !state.pending && !state.busy && now - state.lastSentMs < kCommandConfirmationWindowMs;
}
inline bool slowGroupCommand(const StationState& state, uint32_t now) {
  return state.groupCommand && (state.commandAttempt || !freshMeasurement(state, now));
}
constexpr unsigned kCommandAttempts = 3;
inline int selectStationCommand(const StationState* states, unsigned cursor, uint32_t now) {
  int next = -1;
  unsigned bestPriority = kCommandAttempts + 1;
  for (unsigned offset = 0; offset < kStations; ++offset) {
    const unsigned i = (cursor + offset) % kStations;
    const auto& state = states[i];
    if (!state.pending) continue;
    if (state.commandAttempt && now - state.commandRetryDueMs >= 0x80000000U) continue;
    if (!state.groupCommand) return i;
    const unsigned priority = state.commandAttempt ? state.commandAttempt + 1 : slowGroupCommand(state, now);
    if (priority < bestPriority) { next = i; bestPriority = priority; }
  }
  return next;
}
inline bool refreshBeforeSlowGroup(const StationReading& state, uint32_t now) {
  return state.reachable && state.observed >= 0 && !state.pending && !state.busy &&
         now - state.observedMs >= kMeasurementLifetimeMs / 2;
}
inline bool preferGroupConfirmation(const StationState* states, const StationState& command,
                                    uint32_t now) {
  if (!command.groupCommand) return false;
  const bool slowCommand = slowGroupCommand(command, now);
  for (unsigned i = 0; i < kStations; ++i)
    if (states[i].groupCommand && awaitingConfirmation(states[i], now) &&
        (slowCommand || now - states[i].lastSentMs >= kCommandConfirmationWindowMs / 2)) return true;
  return false;
}
inline const char* commandStatus(const StationReading& state, uint32_t now) {
  if (!state.hasRequest) return "none";
  if (state.pending) return "queued";
  if (state.busy) return "sending";
  if (!state.sent) return "failed";
  if (state.commandConfirmed) return "confirmed";
  return awaitingConfirmation(state, now) ? "verifying" : "unconfirmed";
}
inline uint32_t readInterval(const StationState& state, uint32_t now) {
  if (awaitingConfirmation(state, now)) return 2000; // Read-only, never resend power.
  if (state.readFailures == 1) return 5000; // Quickly verify a transient failure.
  if (!state.reachable) return 30000;
  return state.observed == 1 || state.observed == 8 || state.observed == 9 ? 2000 : 15000;
}

struct StationReadRetry {
  uint32_t generation = 0;
  uint32_t dueMs = 0;
  bool pending = false;
  bool recoverAddress = false;
  bool memoryDeferred = false;
  bool manuallyRequested = false;

  bool matches(const StationState& state) const {
    return (pending || memoryDeferred) && generation == state.generation;
  }
  bool due(uint32_t now) const { return now - dueMs < 0x80000000U; }
  bool deferForMemory(const StationState& state, uint32_t now) {
    if (!matches(state)) *this = StationReadRetry{};
    if (memoryDeferred) return false;
    generation = state.generation;
    dueMs = now + 750;
    memoryDeferred = true;
    return true;
  }
};

inline int selectStationRead(const StationConfig* configs, const StationState* states,
                             const bool* refresh, const StationReadRetry* retries,
                             unsigned cursor, uint32_t now, bool confirmationOnly,
                             bool preserveFreshness = false) {
  int next = -1;
  uint32_t oldest = 0;
  for (unsigned offset = 0; offset < kStations; ++offset) {
    const unsigned i = (cursor + offset) % kStations;
    const auto& state = states[i];
    const auto& retry = retries[i];
    const bool confirming = awaitingConfirmation(state, now);
    if (!configs[i].mac[0] || state.pending || state.busy ||
        (confirmationOnly && !confirming) ||
        (preserveFreshness && !confirming && !refreshBeforeSlowGroup(state, now))) continue;
    if (retry.matches(state)) {
      if (!retry.due(now)) continue;
    } else if (!refresh[i] && state.lastReadAttemptMs &&
               now - state.lastReadAttemptMs < readInterval(state, now)) continue;
    if (confirming) return i;
    const uint32_t age = now - state.observedMs;
    // Reserve half the freshness window for radio delays and other stations.
    if (refreshBeforeSlowGroup(state, now)) {
      if (age > oldest) { next = i; oldest = age; }
    } else if (next < 0) next = i;
  }
  return next;
}
#ifdef LH_NATIVE_IDF
static_assert(sizeof(StationState)==52 && offsetof(StationState,bleError)==12 &&
              offsetof(StationState,observed)==36 && offsetof(StationState,error)==40 &&
              offsetof(StationState,commandRetryDueMs)==44 && offsetof(StationState,commandAttempt)==48,
              "Rust station state layout");
static_assert(kCommandAttempts==3 && kCommandConfirmationWindowMs==30000 && kV1LastUnknown==0x102,
              "Rust station retry and confirmation constants");
extern "C" void lh_read_result(StationState*,uint32_t,int,uint32_t,StationError,int);
extern "C" void lh_request_target(StationState*,Target,uint32_t,bool);
extern "C" bool lh_defer_group(StationState*,uint32_t,unsigned,uint32_t,bool);
extern "C" void lh_write_result(StationState*,uint32_t,bool,int,uint32_t,StationError);
inline void recordRead(StationState& s,int observed,uint32_t now,StationError error){
  lh_read_result(&s,s.generation,observed,now,error,s.bleError);
}
inline void finishRead(StationState& s,uint32_t generation,int observed,uint32_t now,StationError error,int code){
  lh_read_result(&s,generation,observed,now,error,code);
}
inline void request(StationState& s,Target target,uint32_t now=0,bool group=false){
  lh_request_target(&s,target,now,group);
}
inline bool deferGroupCommandRetry(StationState& s,uint32_t generation,unsigned attempt,uint32_t due,bool recover){
  return lh_defer_group(&s,generation,attempt,due,recover);
}
inline void finish(StationState& s,uint32_t generation,bool sent,int observed,uint32_t now,StationError error){
  lh_write_result(&s,generation,sent,observed,now,error);
}
#else
inline void recordRead(StationState& state, int observed, uint32_t now, StationError error) {
  state.reading = false;
  state.lastReadAttemptMs = now;
  if (observed >= 0) {
    if (awaitingConfirmation(state, now) && matchesTarget(state.requested, observed))
      state.commandConfirmed = true;
    state.readFailures = 0; state.reachable = true;
    if (observed != kV1LastUnknown || !knownV1Command(state.observed)) {
      state.observed = observed; state.observedMs = now;
    }
  } else {
    if (state.readFailures < 255) ++state.readFailures;
    // Keep a recent measurement usable after one failed read cycle, but never
    // invent a measurement or refresh its timestamp. The UI labels this retry.
    if (state.readFailures >= 2 || state.observed < 0) state.reachable = false;
  }
  state.error = error;
}
inline void finishRead(StationState& state, uint32_t generation, int observed,
                       uint32_t now, StationError error, int bleError) {
  state.reading = false;
  if (state.generation != generation) return;
  recordRead(state, observed, now, error);
  state.bleError = bleError;
}
inline void request(StationState& state, Target target, uint32_t now = 0, bool group = false) {
  // Alexa may address both the virtual group and its individual stations.
  // A duplicate of the active goal must not invalidate or repeat that work.
  if (state.hasRequest && state.requested == target && (state.pending || state.busy)) {
    if (state.pending && !group) state.groupCommand = false;
    return;
  }
  state.requested = target;
  state.hasRequest = true;
  state.requestedMs = now;
  state.pending = true;
  state.groupCommand = group;
  state.commandAttempt = 0;
  state.sent = false;
  state.commandConfirmed = false;
  state.error = StationError::None;
  ++state.generation;
}
inline bool deferGroupCommandRetry(StationState& state, uint32_t generation, unsigned attempt,
                                   uint32_t dueMs, bool recoverAddress) {
  if (state.generation != generation || !state.groupCommand || attempt + 1 >= kCommandAttempts)
    return false;
  state.commandAttempt = attempt + 1;
  state.commandRetryDueMs = dueMs;
  state.commandRecoverAddress = recoverAddress;
  state.busy = false;
  state.pending = true;
  return true;
}
// A result from an older command must not clear a newer pending request.
inline void finish(StationState& state, uint32_t generation, bool sent,
                   int observed, uint32_t now, StationError error) {
  state.busy = false;
  state.lastReadAttemptMs = now;
  state.reachable = observed >= 0;
  state.readFailures = observed >= 0 ? 0 : (sent ? 1 : 2);
  if (observed >= 0 && (observed != kV1LastUnknown || !knownV1Command(state.observed))) {
    state.observed = observed; state.observedMs = now;
  }
  if (generation != state.generation) return;
  state.commandAttempt = 0;
  state.sent = sent;
  state.commandConfirmed = sent && matchesTarget(state.requested, observed);
  if (sent) state.lastSentMs = now;
  state.error = error;
}
#endif
} // namespace bridge

