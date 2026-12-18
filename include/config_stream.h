#pragma once
#include "status_api.h"
#include "json_stream.h"
#include "matter_config.h"

namespace bridge {
constexpr size_t kConfigRequestCapacity = JSON_OBJECT_SIZE(2) + JSON_ARRAY_SIZE(kStations) +
                                         kStations * JSON_OBJECT_SIZE(8);
struct CountSink {
  size_t size = 0;
  size_t write(const uint8_t*,size_t count) { size += count; return count; }
};
#ifdef LH_RUST_CONFIG
extern "C" bool lh_configuration(void*, bool (*)(void*,const uint8_t*,size_t),
                                  const StationConfig*,uint32_t,bool,bool);
template<class Writer> bool writeStations(Writer& writer, const StationConfig* configs,
                                          uint32_t nextId, bool storage, bool bundled) {
  return lh_configuration(&writer, [](void* ctx,const uint8_t* data,size_t n) {
    return static_cast<Writer*>(ctx)->write(data,n) == n;
  }, configs,nextId,storage,bundled) && writer.flush();
}
template<class Writer> bool streamStationRecord(Writer& writer, const JsonDocument& header,
                                               const StationConfig* configs, bool storage) {
  serializeJson(header,writer);
  return writer.dropLast('}') && writeStations(writer,configs,0,storage,true);
}
template<class Writer> bool streamConfiguration(Writer& writer, const StationConfig* configs,
                                               uint32_t nextId, bool response = false) {
  return writeStations(writer,configs,nextId,!response,false);
}
#else
template<class Writer> bool streamStationRecord(Writer& writer, const JsonDocument& header,
                                               const StationConfig* configs, bool storage) {
  serializeJson(header,writer);
  if (!writer.dropLast('}')) return false;
  writer.text(",\"stations\":["); bool first = true;
  StaticJsonDocument<JSON_OBJECT_SIZE(8) + 9> item;
  for (unsigned i = 0; i < kStations; ++i) {
    if (!configs[i].id) continue;
    item.clear(); writeStationConfig(item.to<JsonObject>(),configs[i],storage);
    if (item.overflowed()) return false;
    if (!first) writer.text(",");
    first = false;
    serializeJson(item,writer);
  }
  writer.text("]}"); return writer.flush();
}
template<class Writer> bool streamConfiguration(Writer& writer, const StationConfig* configs,
                                               uint32_t nextId, bool response = false) {
  StaticJsonDocument<JSON_OBJECT_SIZE(2)> header;
  if (response) { header["saved"] = true; header["restarting"] = true; }
  else header["next_id"] = nextId;
  return streamStationRecord(writer,header,configs,!response);
}
#endif
template<class Writer> bool streamRegistry(Writer& writer, const MatterRegistry& registry) {
  StaticJsonDocument<JSON_OBJECT_SIZE(2)> header;
  header["version"] = 1; header["next_endpoint"] = registry.nextEndpoint;
  serializeJson(header,writer);
  if (!writer.dropLast('}')) return false;
  writer.text(",\"bindings\":[");
  StaticJsonDocument<JSON_OBJECT_SIZE(3)> item;
  for (unsigned i = 0; i < registry.count; ++i) {
    if (i) writer.text(",");
    item.clear(); const auto& entry = registry.entries[i];
    item["hue_id"] = entry.hueId; item["mac"] = entry.mac; item["endpoint"] = entry.endpoint;
    serializeJson(item,writer);
  }
  writer.text("]}"); return writer.flush();
}
} // namespace bridge
