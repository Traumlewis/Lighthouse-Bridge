#pragma once
#include "bridge_core.h"
#include "bridge_json.h"
#include <string>
#include <algorithm>
#include <cstdio>
#include <cstddef>

namespace bridge {
#ifdef LH_RUST_CONFIG
static_assert(sizeof(StationConfig)==76 && alignof(StationConfig)==4 &&
              offsetof(StationConfig,id)==0 && offsetof(StationConfig,hueId)==4 &&
              offsetof(StationConfig,bsid)==8 && offsetof(StationConfig,name)==12 &&
              offsetof(StationConfig,mac)==53 && offsetof(StationConfig,addressType)==71 &&
              offsetof(StationConfig,alexaCompat)==72 && offsetof(StationConfig,offState)==73 &&
              uint8_t(Target::Sleep)==0 && uint8_t(Target::Standby)==2, "Rust Station layout");
struct StationFields {
  const char *name, *mac, *bsid, *off;
  int8_t address, compat; // -1 omitted, 0/1 explicit, 2 invalid
  bool hasBsid, hasOff;
};
extern "C" uint8_t lh_station_fields(StationConfig*, size_t, const uint32_t*, uint32_t,
                                      const StationConfig*, const StationFields*);
#endif
// Bounded JSON storage for all 16 assignments, including legacy address_type,
// copied names/MACs and interned field names. Independent of request body length.
constexpr size_t kStationJsonCapacity = JSON_OBJECT_SIZE(2) + JSON_ARRAY_SIZE(kStations) +
  kStations * (JSON_OBJECT_SIZE(8) + 41 + 18 + 9) + 256;

inline int stationIndex(const StationConfig* stations, uint32_t id) {
  for (unsigned i = 0; i < kStations; ++i) if (id && stations[i].id == id) return i;
  return -1;
}
inline int stationHueIndex(const StationConfig* stations, uint32_t hueId) {
  for (unsigned i = 0; i < kStations; ++i) if (hueId && stations[i].id && stations[i].hueId == hueId) return i;
  return -1;
}
inline int stationIdForHue(const StationConfig* stations, uint32_t hueId) {
  const int index = stationHueIndex(stations, hueId);
  return index < 0 ? 0 : static_cast<int>(stations[index].id);
}
inline bool parseStationList(JsonVariantConst input, StationConfig* out,
                             const StationConfig* current, uint32_t& nextId,
                             bool restoring, bool legacy, std::string& error) {
  if (!input.is<JsonArrayConst>() || input.size() > kStations) { error = "CONFIG_LIMIT"; return false; }
  for (unsigned i = 0; i < kStations; ++i) out[i] = StationConfig{};
  if (legacy && nextId < 6) nextId = 6;
  if (!nextId) nextId = 1;
  // Reserve all retained slots before allocating new entries, regardless of input order.
#ifdef LH_RUST_CONFIG
  static_assert(kStations == 16 && kRetiredGroupId == 5 && kMaxStationId == 0x7fffffffU,
                "Rust station identity limits");
  uint16_t used = 0;
#else
  bool used[kStations + 1]{};
#endif
  unsigned sourcePosition = 0;
  for (JsonVariantConst item : input.as<JsonArrayConst>()) {
    ++sourcePosition;
    if (legacy && item["mac"].is<const char*>() && !*item["mac"].as<const char*>()) continue;
    if (!legacy && item.containsKey("id") && !item["id"].is<uint32_t>()) { error = "CONFIG_IDS"; return false; }
    const uint32_t id = legacy ? sourcePosition : item["id"].as<uint32_t>();
    const bool retain = restoring ? (legacy || item.containsKey("hue_id")) : id != 0;
    if (!retain) continue;
#ifdef LH_RUST_CONFIG
    if (!lh_reserve_slot(&used,id) || (!restoring && stationIndex(current,id) < 0)) { error = "CONFIG_IDS"; return false; }
#else
    if (!id || id > kStations || used[id] || (!restoring && stationIndex(current,id) < 0)) { error = "CONFIG_IDS"; return false; }
    used[id] = true;
#endif
  }
  uint32_t seenIds[kStations]{};
  unsigned count = 0, position = 0;
  for (JsonVariantConst item : input.as<JsonArrayConst>()) {
    ++position;
    if (!item["name"].is<const char*>() || !validName(item["name"].as<const char*>())) { error = "CONFIG_NAME"; return false; }
    if (!item["mac"].is<const char*>()) { error = "CONFIG_MAC"; return false; }
    const char* mac = item["mac"];
    if (legacy && !*mac) continue;
    if (!legacy && item.containsKey("id") && !item["id"].is<uint32_t>()) { error = "CONFIG_IDS"; return false; }
    const uint32_t inputId = legacy ? position : (item["id"].is<uint32_t>() ? item["id"].as<uint32_t>() : 0);
    uint32_t hueId = 0;
    if (restoring) {
      if (!inputId) { error = "CONFIG_IDS"; return false; }
      // Pre-0.3.6 records used the Hue identity directly as the local station ID.
      if (item.containsKey("hue_id")) {
        if (!item["hue_id"].is<uint32_t>()) { error = "CONFIG_IDS"; return false; }
        hueId = item["hue_id"].as<uint32_t>();
      } else hueId = inputId;
    } else if (inputId) {
      const int existing = stationIndex(current, inputId);
      if (existing < 0) { error = "CONFIG_IDS"; return false; }
      hueId = current[existing].hueId; // Client fields cannot replace Alexa identity.
    }
#ifdef LH_RUST_CONFIG
    hueId = lh_station_identity(&nextId,hueId,restoring,!restoring && !inputId);
    if (!hueId) { error = "CONFIG_IDS"; return false; }
#else
    else {
      if (nextId == kRetiredGroupId) ++nextId;
      if (!nextId || nextId > kMaxStationId) { error = "CONFIG_IDS"; return false; }
      hueId = nextId++;
    }
    if (!hueId || hueId == kRetiredGroupId || hueId > kMaxStationId) { error = "CONFIG_IDS"; return false; }
    if (restoring && nextId <= hueId) nextId = hueId + 1;
#endif
    auto& value = out[count];
    const bool retain = restoring ? (legacy || item.containsKey("hue_id")) : inputId != 0;
#ifdef LH_RUST_CONFIG
    const uint32_t localId = retain ? inputId : lh_station_slot(&used);
    if (!localId) { error = "CONFIG_LIMIT"; return false; }
#else
    uint32_t localId = inputId;
    if (!retain) { for (localId = 1; localId <= kStations && used[localId]; ++localId) {} }
    if (!localId || localId > kStations) { error = "CONFIG_LIMIT"; return false; }
    used[localId] = true;
#endif
    value.id = localId;
    value.hueId = hueId;
#ifdef LH_RUST_CONFIG
    const int existing = restoring ? -1 : stationIndex(current,inputId);
    const auto address = item["address_type"];
    const auto compat = item["alexa_compat"];
    const StationFields fields{
      item["name"].as<const char*>(),mac,item["bsid"].as<const char*>(),item["off_state"].as<const char*>(),
      int8_t(!item.containsKey("address_type") ? -1 :
             address.is<uint8_t>() && address.as<uint8_t>() <= 1 ? address.as<uint8_t>() : 2),
      int8_t(!item.containsKey("alexa_compat") ? -1 : compat.is<bool>() ? int(compat.as<bool>()) : 2),
      item.containsKey("bsid"),item.containsKey("off_state")
    };
    const auto result = lh_station_fields(out,count,seenIds,inputId,
                                           existing < 0 ? nullptr : &current[existing],&fields);
    if (result) {
      static const char* const errors[] = {"CONFIG_IDS","CONFIG_MAC","CONFIG_BSID",
                                          "CONFIG_NAME","CONFIG_PROFILE","CONFIG_OFF_STATE"};
      error = result <= 6 ? errors[result-1] : "CONFIG_IDS";
      return false;
    }
#else
    std::strcpy(value.name, item["name"].as<const char*>());
    if (*mac && !normalizeMac(mac, value.mac)) { error = "CONFIG_MAC"; return false; }
    const int existing = !restoring ? stationIndex(current,inputId) : -1;
    if (item.containsKey("bsid")) {
      const char* bsid = item["bsid"].as<const char*>();
      if (!bsid || (*bsid && !parseBsid(bsid,value.bsid))) { error = "CONFIG_BSID"; return false; }
    } else if (existing >= 0) value.bsid = current[existing].bsid;
    if (value.bsid) {
      value.addressType = existing >= 0 && current[existing].bsid && !std::strcmp(current[existing].mac,value.mac)
                          ? current[existing].addressType : 0;
      if (item.containsKey("address_type")) {
        if (!item["address_type"].is<uint8_t>() || item["address_type"].as<uint8_t>() > 1) {
          error = "CONFIG_MAC"; return false;
        }
        value.addressType = item["address_type"].as<uint8_t>();
      }
    }
    if (item.containsKey("alexa_compat")) {
      if (!item["alexa_compat"].is<bool>()) { error = "CONFIG_PROFILE"; return false; }
      value.alexaCompat = item["alexa_compat"].as<bool>();
    } else if (!restoring && inputId) value.alexaCompat = current[stationIndex(current,inputId)].alexaCompat;
    if (item.containsKey("off_state")) {
      Target off;
      if (!item["off_state"].is<const char*>() ||
          !parseTarget(item["off_state"],off,true) || off == Target::On) { error = "CONFIG_OFF_STATE"; return false; }
      value.offState = off;
    } else if (!restoring && inputId) value.offState = current[stationIndex(current,inputId)].offState;
    if (value.bsid) value.offState = Target::Sleep;
    for (unsigned j = 0; j < count; ++j) {
      if ((inputId && seenIds[j] == inputId) || out[j].hueId == hueId) { error = "CONFIG_IDS"; return false; }
      if (*mac && !std::strcmp(out[j].mac, value.mac)) { error = "CONFIG_MAC"; return false; }
      if (value.bsid && value.bsid == out[j].bsid) { error = "CONFIG_BSID"; return false; }
      if (!std::strcmp(out[j].name, value.name)) { error = "CONFIG_NAME"; return false; }
    }
#endif
    seenIds[count++] = inputId;
  }
  std::sort(out,out+count,[](const StationConfig& a,const StationConfig& b){return a.id<b.id;});
  return true;
}
// History follows stable Alexa identity + MAC; invalidate reads at the old index.
inline void reconcileStationStates(const StationConfig* next, const StationConfig* current,
                                   const StationState* states, StationState* out) {
  for (unsigned i = 0; i < kStations; ++i) {
    out[i] = StationState{};
    const int old = stationHueIndex(current, next[i].hueId);
    if (old >= 0 && !std::strcmp(current[old].mac, next[i].mac) && current[old].bsid == next[i].bsid)
      out[i] = states[old];
    out[i].generation = states[i].generation + 1;
    out[i].reading = false;
  }
}
inline void writeStationBsid(JsonObject item, uint32_t value) {
  char bsid[9];
  std::snprintf(bsid,sizeof(bsid),"%08lX",static_cast<unsigned long>(value));
  item["bsid"] = bsid;
}
inline void writeStationConfig(JsonObject item, const StationConfig& station, bool storage) {
  item["id"] = station.id;
  if (storage) item["hue_id"] = station.hueId;
  item["name"] = station.name; item["mac"] = station.mac;
  // The reader restores omitted defaults. Keep the NVS string small enough
  // to fit alongside the previous record during an update.
  if (!storage || station.alexaCompat) item["alexa_compat"] = station.alexaCompat;
  if (!storage || station.offState != Target::Sleep) item["off_state"] = targetName(station.offState);
  if (station.bsid) {
    writeStationBsid(item,station.bsid);
    item["address_type"] = station.addressType;
  }
}
inline void writeStationList(JsonArray array, const StationConfig* stations, bool storage = false) {
  for (unsigned i = 0; i < kStations; ++i) {
    if (!stations[i].id) continue;
    auto item = array.createNestedObject();
    writeStationConfig(item,stations[i],storage);
  }
}
} // namespace bridge
