#pragma once
#ifdef LH_RUST_STATUS
#include "rs_status.h"
#endif
#include "bridge_json.h"
#include "station_config.h"
#include <algorithm>
#include <cstdlib>
#include <new>
#include <type_traits>

namespace bridge {
struct StatusDiscovery {
  char name[48]{};
  char mac[18]{};
  uint8_t type = 1;
  int rssi = 0;
};
struct StatusStation {
  StationConfig config;
  int observed;
  Target requested;
  StationError error;
  bool hasRequest, pending, busy, reachable;

  StatusStation(const StationConfig& config, const StationState& state, uint32_t now)
    : config(config), observed(state.observed), requested(state.requested),
      error(state.error), hasRequest(state.hasRequest), pending(state.pending),
      busy(state.busy), reachable(freshMeasurement(state,now)) {}
};
struct StatusStationDetails : StatusStation {
  uint32_t lastReadAttemptMs, requestedMs, lastSentMs, observedMs;
  const char* command;
  int bleError;
  uint8_t readFailures;
  bool reading, readQueued, huePending, sent, commandConfirmed;

  StatusStationDetails(const StationConfig& config, const StationState& state,
                       bool queued, uint32_t now)
    : StatusStation(config,state,now), lastReadAttemptMs(state.lastReadAttemptMs),
      requestedMs(state.requestedMs), lastSentMs(state.lastSentMs), observedMs(state.observedMs),
      command(commandStatus(state,now)), bleError(state.bleError), readFailures(state.readFailures),
      reading(state.reading), readQueued(queued), huePending(hueTargetPending(state,now)),
      sent(state.sent), commandConfirmed(state.commandConfirmed) {}
};
struct StatusAllocator {
  void* (*allocate)(size_t) = std::malloc;
  void (*release)(void*) = std::free;
};
// Optional request-local storage. Discovery results still use the allocator.
struct StatusStationBuffer {
  alignas(StatusStationDetails) unsigned char bytes[sizeof(StatusStationDetails)];
};
static_assert(std::is_trivially_destructible<StatusStationDetails>::value,
              "Placement-constructed snapshots must not own resources");
struct StatusSnapshot {
  StatusStation* stations[kStations]{};
  StatusDiscovery* found[kStations]{};
  unsigned foundCount = 0;
  uint32_t now = 0, scanFinishedMs = 0;
  bool scanning = false, foundTruncated = false, maintenance = false;
  bool valid = true, details = true;
  StatusAllocator allocator;
  StatusStationBuffer* const local;
  explicit StatusSnapshot(StatusAllocator memory = {}) : allocator(memory), local(nullptr) {}
  explicit StatusSnapshot(StatusStationBuffer (&storage)[kStations], StatusAllocator memory = {})
    : allocator(memory), local(storage) {}
  StatusSnapshot(const StatusSnapshot&) = delete;
  StatusSnapshot& operator=(const StatusSnapshot&) = delete;
  ~StatusSnapshot() { clear(); }
  void clear() {
    for (unsigned i = 0; i < kStations; ++i) {
      if (!local) allocator.release(stations[i]);
      allocator.release(found[i]);
      stations[i] = nullptr; found[i] = nullptr;
    }
    foundCount = 0; valid = false;
  }
  template<class T, class... Args> T* makeStation(unsigned i, const Args&... args) {
    void* storage = local ? local[i].bytes : allocator.allocate(sizeof(T));
    return storage ? new(storage) T(args...) : nullptr;
  }
  // Caller holds the state lock. No IO or borrowed mutable strings.
  bool capture(const StationConfig* configs, const StationState* states,
               const bool* queued, const StatusDiscovery* discovered,
               unsigned count, uint32_t uptime, bool includeDetails = true) {
    clear();
    if (count > kStations) return false;
    now = uptime; foundCount = count; details = includeDetails;
    for (unsigned i = 0; i < kStations; ++i) {
      if (configs[i].id) {
        if (details) stations[i] = makeStation<StatusStationDetails>(i,configs[i],states[i],queued[i],now);
        else stations[i] = makeStation<StatusStation>(i,configs[i],states[i],now);
        if (!stations[i]) { clear(); return false; }
      }
      if (i < count) {
        void* storage = allocator.allocate(sizeof(StatusDiscovery));
        if (!storage) { clear(); return false; }
        found[i] = new(storage) StatusDiscovery(discovered[i]);
      }
    }
    valid = true; return true;
  }
};
constexpr size_t kMaxStatusStationBytes = sizeof(StatusStationDetails);
static_assert(kMaxStatusStationBytes <= 256, "Bound each data-heap allocation");
static_assert(sizeof(StatusDiscovery) <= 256, "Bound discovery allocation");
static_assert(sizeof(StatusSnapshot) <= 512, "Keep snapshot metadata on stack");
static_assert(sizeof(StatusSnapshot) + kStations * (kMaxStatusStationBytes + sizeof(StatusDiscovery)) <= 6144,
              "Bound the complete snapshot, including full station/discovery capacity");

// The sink receives bounded blocks, never a whole response String. Keep the last
// block until the next write so an object's final brace can be removed safely,
// including when the serialized header ends exactly at a block boundary.
template<class Sink, size_t Capacity = 256> class StatusWriter {
  Sink& sink;
  uint8_t buffer[Capacity];
  size_t used = 0;
  bool good = true;
public:
  explicit StatusWriter(Sink& output) : sink(output) {}
  bool flush() {
    if (!good) return false;
    if (used && sink.write(buffer,used) != used) good = false;
    used = 0; return good;
  }
  size_t write(uint8_t value) { return write(&value,1); }
  size_t write(const uint8_t* bytes, size_t count) {
    size_t offset = 0;
    while (offset < count && good) {
      if (used == Capacity && !flush()) break;
      const size_t take = std::min(count-offset,Capacity-used);
      std::memcpy(buffer+used,bytes+offset,take); used += take; offset += take;
    }
    return offset;
  }
  size_t text(const char* value) { return write(reinterpret_cast<const uint8_t*>(value),std::strlen(value)); }
  bool dropLast(uint8_t expected) {
    if (!good || !used || buffer[used-1] != expected) return false;
    --used; return true;
  }
};
inline void writeStatusStation(JsonObject item, const StatusStation& station) {
  const auto& config = station.config;
  item["id"] = config.id; item["name"] = config.name; item["mac"] = config.mac;
  item["alexa_compat"] = config.alexaCompat;
  item["off_state"] = targetName(config.offState);
  item["configured"] = config.mac[0] != '\0';
  if (station.hasRequest) item["requested"] = targetName(station.requested);
  else item["requested"] = nullptr;
  item["pending"] = station.pending; item["busy"] = station.busy;
  item["reachable"] = station.reachable;
  item["observed"] = config.bsid ? "unknown" : observedName(station.observed);
  item["observed_raw"] = config.bsid ? -1 : station.observed;
  if (config.bsid) {
    writeStationBsid(item,config.bsid);
    item["last_command"] = station.observed == kV1LastOn ? "on" :
                           station.observed == kV1LastOff ? "off" : "unknown";
    item["address_type"] = config.addressType;
  }
  item["error"] = stationErrorName(station.error);
}
inline void writeStatusDetails(JsonObject item, const StatusStationDetails& details, bool matter) {
  item["address_type"] = details.config.addressType;
  item["reading"] = details.reading || details.readQueued;
  item["read_active"] = details.reading; item["read_queued"] = details.readQueued;
  item["read_failures"] = details.readFailures;
  item["ble_error"] = details.bleError; item["last_read_attempt_ms"] = details.lastReadAttemptMs;
  item["requested_ms"] = details.requestedMs; item["alexa_target_pending"] = !matter && details.huePending;
  item["command_sent"] = details.sent; item["command_confirmed"] = details.commandConfirmed;
  item["command_status"] = details.command; item["last_sent_ms"] = details.lastSentMs;
  item["observed_ms"] = details.observedMs;
}
#ifdef LH_RUST_STATUS
template<class Writer> bool streamRustStation(const StatusStation& station, bool details,
                                              bool matter, Writer& writer) {
  const auto& c = station.config;
  RsStatusRow row{};
  row.id = c.id; row.name = c.name; row.mac = c.mac; row.bsid = c.bsid;
  row.addressType = c.addressType; row.compat = c.alexaCompat;
  row.offState = targetName(c.offState);
  row.requested = station.hasRequest ? targetName(station.requested) : nullptr;
  row.pending = station.pending; row.busy = station.busy; row.reachable = station.reachable;
  row.observed = station.observed; row.error = stationErrorName(station.error);
  if (details) {
    const auto& d = static_cast<const StatusStationDetails&>(station);
    row.command = d.command; row.lastReadAttempt = d.lastReadAttemptMs;
    row.requestedMs = d.requestedMs; row.lastSent = d.lastSentMs; row.observedMs = d.observedMs;
    row.bleError = d.bleError; row.failures = d.readFailures;
    row.reading = d.reading; row.queued = d.readQueued; row.huePending = !matter && d.huePending;
    row.sent = d.sent; row.confirmed = d.commandConfirmed;
  }
  return lh_status_row(&row,&writer,rsStatusWrite<Writer>);
}
#endif

template<class Writer> bool statusPrefix(const JsonDocument& header, Writer& writer) {
  if (header.overflowed()) return false;
  serializeJson(header,writer);
  if (!writer.dropLast('}')) return false;
  if (header.size()) writer.text(",");
  return true;
}
#ifdef LH_RUST_STATUS
template<class Writer> bool statusPrefix(const RsStatusHeader& header, Writer& writer) {
  return lh_status_prefix(&header,&writer,rsStatusWrite<Writer>);
}
#endif

// Both passes use the same frozen header and snapshot, without a lock during IO.
template<class Writer, class Header> bool streamStatus(const Header& header,
    const StatusSnapshot& view, Writer& writer, bool matter) {
  if (!view.valid || !statusPrefix(header,writer)) return false;
  writer.text("\"stations\":[");
#ifndef LH_RUST_STATUS
  StaticJsonDocument<JSON_OBJECT_SIZE(33)+128> item;
#endif
  bool first = true;
  for (unsigned i = 0; i < kStations; ++i) {
    if (!view.stations[i]) continue;
    const auto& station = *view.stations[i];
    if (!first) writer.text(",");
    first = false;
#ifdef LH_RUST_STATUS
    if (!streamRustStation(station,view.details,matter,writer)) return false;
#else
    item.clear();
    auto row = item.to<JsonObject>();
    writeStatusStation(row,station);
    if (view.details) writeStatusDetails(row,static_cast<const StatusStationDetails&>(station),matter);
    if (item.overflowed()) return false;
    serializeJson(item,writer);
#endif
  }
  writer.text("],\"discovered\":[");
  if (view.foundCount > kStations) return false;
  for (unsigned i = 0; i < view.foundCount; ++i) {
    if (i) writer.text(",");
    if (!view.found[i]) return false;
    const auto& found = *view.found[i];
#ifdef LH_RUST_STATUS
    if (!lh_status_discovery(found.name,found.mac,found.type,found.rssi,&writer,rsStatusWrite<Writer>)) return false;
#else
    item.clear();
    item["name"] = found.name; item["mac"] = found.mac;
    item["address_type"] = found.type; item["rssi"] = found.rssi;
    serializeJson(item,writer);
#endif
  }
  writer.text("]}"); return writer.flush();
}
} // namespace bridge
