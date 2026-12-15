#include "status_api.h"
#include "matter_config.h"
#include <cassert>
#include <iostream>
#include <string>
using namespace bridge;
struct Sink {
  char data[49152]{};
  size_t used = 0, calls = 0, maxChunk = 0;
  bool fail = false;
  size_t write(const uint8_t* bytes,size_t count) {
    ++calls; maxChunk = std::max(maxChunk,count);
    if (fail || used + count >= sizeof(data)) return 0;
    std::memcpy(data+used,bytes,count); used += count; return count;
  }
};
template<size_t Chunk> void check() {
  StatusSnapshot snapshot, compactSnapshot;
  StationConfig sourceConfigs[kStations]; StationState sourceStates[kStations];
  StatusDiscovery sourceFound[kStations]; bool sourceQueued[kStations]{};
  for (unsigned i = 0; i < kStations; ++i) {
    auto& cfg = sourceConfigs[i]; cfg.id = i+1; cfg.hueId = i+6;
    std::strcpy(cfg.name,"Station \"quote\" \\ path \xe2\x82\xac");
    std::strcpy(cfg.mac,"AA:BB:CC:DD:EE:01");
    auto& state = sourceStates[i]; state.observed = i%2 ? 0 : 11;
    state.observedMs = 89000; state.reachable = true;
    state.hasRequest = true; state.pending = true; state.requested = Target::On; state.requestedMs = 89900;
    sourceQueued[i] = i%2;
    state.error = StationError::ConnectFailed;
    std::strcpy(sourceFound[i].name,"LHB-\"device\" \\ \xe2\x82\xac");
    std::strcpy(sourceFound[i].mac,cfg.mac); sourceFound[i].rssi = -60;
  }
  assert(snapshot.capture(sourceConfigs,sourceStates,sourceQueued,sourceFound,kStations,90000));
  assert(compactSnapshot.capture(sourceConfigs,sourceStates,sourceQueued,sourceFound,kStations,90000,false));
  StatusStationBuffer local[kStations];
  StatusSnapshot buffered(local);
  for (bool details : {false,true,false}) {
    assert(buffered.capture(sourceConfigs,sourceStates,sourceQueued,sourceFound,kStations,90000,details));
    StaticJsonDocument<64> meta;
    meta.to<JsonObject>();
    Sink a,b;
    StatusWriter<Sink,Chunk> left(a), right(b);
    assert(streamStatus(meta,buffered,left,true));
    assert(streamStatus(meta,details ? snapshot : compactSnapshot,right,true));
    assert(a.used==b.used && !std::memcmp(a.data,b.data,a.used));
  }
  sourceStates[0].observedMs = 99999; // Snapshot owns the earlier coherent measurement.
  sourceStates[0].error = StationError::NoMemory;
  static_assert(sizeof(StatusSnapshot) <= 512,"small snapshot metadata");
  StaticJsonDocument<1024> header;
  header["version"] = "test"; header["uptime_ms"] = snapshot.now;
  Sink sink; StatusWriter<Sink,Chunk> writer(sink);
  assert(streamStatus(header,snapshot,writer,true));
  assert(sink.maxChunk <= Chunk);
  DynamicJsonDocument parsed(65536);
  assert(!deserializeJson(parsed,sink.data,sink.used));
  assert(parsed["stations"].size() == 16 && parsed["discovered"].size() == 16);
  assert(parsed["uptime_ms"] == 90000);
  for (unsigned i = 0; i < kStations; ++i) {
    const auto item = parsed["stations"][i];
    assert(item.size() == 27); // Preserve the existing station status contract.
    assert(item["off_state"] == "sleep");
    assert(item["id"] == i+1 && item["observed_ms"] == 89000);
    assert(item["observed_raw"] == (i%2 ? 0 : 11));
    assert(item["alexa_target_pending"] == false);
    assert(item["requested"] == "on" && item["pending"] == true);
    assert(item["reading"].as<bool>() == static_cast<bool>(i%2));
    assert(item["read_active"] == false && item["reachable"] == true);
    assert(std::strcmp(item["name"],snapshot.stations[i]->config.name) == 0);
    assert(item["error"] == "BLE_CONNECT_FAILED");
    assert(std::strcmp(parsed["discovered"][i]["name"],snapshot.found[i]->name) == 0);
  }
  Sink compact; StatusWriter<Sink,Chunk> compactWriter(compact);
  assert(streamStatus(header,compactSnapshot,compactWriter,true));
  assert(sink.used - compact.used > 3000);
  DynamicJsonDocument compactJson(16384);
  assert(!deserializeJson(compactJson,compact.data,compact.used));
  assert(compactJson["stations"].size() == 16 && compactJson["discovered"].size() == 16);
  unsigned rowIndex = 0;
  for (const auto row : compactJson["stations"].as<JsonArrayConst>()) {
    const auto full = parsed["stations"][rowIndex++].as<JsonObjectConst>();
    for (const auto field : row.as<JsonObjectConst>()) assert(full[field.key()] == field.value());
    assert(row.size() == 13 && row["configured"] == true && row["reachable"] == true);
    assert(row["observed_raw"].is<int>() && row["error"].is<const char*>());
    assert(!row.containsKey("read_failures") && !row.containsKey("command_status"));
  }
  // Exactly one closing brace is removed, including chunk-size boundaries and {}.
  StaticJsonDocument<32> empty;
  empty.to<JsonObject>(); StatusSnapshot none;
  Sink tiny; StatusWriter<Sink,Chunk> tinyWriter(tiny);
  assert(streamStatus(empty,none,tinyWriter,true));
  assert(std::string(tiny.data,tiny.used) == "{\"stations\":[],\"discovered\":[]}");
  Sink failed; failed.fail = true; StatusWriter<Sink,Chunk> failedWriter(failed);
  assert(!streamStatus(header,snapshot,failedWriter,true));
  assert(failed.calls == 1); // Never continue writing after a failed block.
}
size_t liveBlocks = 0, allocationCalls = 0, allocatedBytes = 0, failAfter = 1000;
void* smallAllocate(size_t bytes) {
  assert(bytes <= 256); // Reproduce a heap that cannot supply a 4512-byte block.
  if (allocationCalls++ >= failAfter) return nullptr;
  void* result = std::malloc(bytes);
  if (result) { ++liveBlocks; allocatedBytes += bytes; }
  return result;
}
void smallRelease(void* ptr) {
  if (ptr) { assert(liveBlocks); --liveBlocks; std::free(ptr); }
}
void allocationChecks() {
  StatusAllocator memory; memory.allocate = smallAllocate; memory.release = smallRelease;
  StationConfig configs[kStations]; StationState states[kStations];
  bool queued[kStations]{}; StatusDiscovery found[kStations];
  { StatusSnapshot empty(memory);
    assert(empty.capture(configs,states,queued,found,0,100));
    assert(allocationCalls == 0); }
  configs[15].id = 16;
  { StatusSnapshot sparse(memory);
    assert(sparse.capture(configs,states,queued,found,0,100));
    assert(allocationCalls == 1 && sparse.stations[15] && !sparse.stations[0]); }
  assert(liveBlocks == 0);
  for (unsigned i = 0; i < kStations; ++i) configs[i].id = i+1;
  {
    StatusStationBuffer storage[kStations];
    StatusSnapshot local(storage,memory);
    failAfter = allocationCalls = 0;
    assert(local.capture(configs,states,queued,found,0,100,false));
    assert(local.capture(configs,states,queued,found,0,100,true));
    assert(allocationCalls == 0 && liveBlocks == 0);
    failAfter = 4;
    assert(!local.capture(configs,states,queued,found,16,101));
    assert(!local.valid && liveBlocks == 0);
    failAfter = 1000;
    assert(local.capture(configs,states,queued,found,16,102));
    assert(liveBlocks == 16);
  }
  assert(liveBlocks == 0);
  allocatedBytes = 0;
  { StatusSnapshot compact(memory);
    assert(compact.capture(configs,states,queued,found,0,100,false));
    assert(allocatedBytes == kStations * sizeof(StatusStation));
    assert(compact.stations[0]->error == StationError::None);
    states[2].error = StationError::ReadFailed;
    allocatedBytes = 0;
    assert(compact.capture(configs,states,queued,found,0,200));
    assert(allocatedBytes == kStations * sizeof(StatusStationDetails));
    assert(compact.stations[2]->error == StationError::ReadFailed);
  }
  for (size_t failure = 0; failure <= 32; ++failure) {
    allocationCalls = 0; failAfter = failure;
    { StatusSnapshot snapshot(memory);
      assert(snapshot.capture(configs,states,queued,found,16,100) == (failure == 32));
      if (!snapshot.valid) {
        assert(liveBlocks == 0); // Free before trying to send an OOM reply.
        StaticJsonDocument<32> header; header.to<JsonObject>();
        Sink sink; StatusWriter<Sink> writer(sink);
        assert(!streamStatus(header,snapshot,writer,true) && sink.calls == 0);
      }
    }
    assert(liveBlocks == 0); // Every partially captured snapshot is released.
  }
  failAfter = 1000;
  for (unsigned request = 0; request < 100; ++request) {
    allocationCalls = 0;
    { StatusSnapshot snapshot(memory);
      assert(snapshot.capture(configs,states,queued,found,16,100));
      assert(snapshot.capture(configs,states,queued,found,0,200));
      assert(liveBlocks == 16 && snapshot.now == 200);
      assert(!snapshot.capture(configs,states,queued,found,17,300));
      assert(liveBlocks == 0 && !snapshot.valid);
    }
    assert(liveBlocks == 0);
  }
}
int main() {
  allocationChecks();
  check<1>(); check<2>(); check<7>(); check<16>(); check<256>(); check<512>(); check<768>(); check<4096>();
  uint32_t now = 500; StationConfig single; StationState state;
  single.id = 1; state.observed = 0; state.reachable = true;
  state.observedMs = 0xfffffff0U;
  StaticJsonDocument<1024> item;
  auto write = [&](bool queued) {
    auto row = item.to<JsonObject>();
    const StatusStationDetails station(single,state,queued,now);
    writeStatusStation(row,station);
    writeStatusDetails(row,station,true);
  };
  write(true);
  assert(item["reachable"] == true && item["read_queued"] == true);
  state.reading = true;
  write(false);
  assert(item["reading"] == true && item["read_active"] == true && item["read_queued"] == false);
  now = 60000;
  write(false);
  assert(item["reachable"] == false);
  single.bsid = 0x0012abcd;
  recordRead(state,kV1LastOff,now,StationError::None);
  write(false);
  assert(item["last_command"] == "off" && item["bsid"] == "0012ABCD");
  assert(item["observed"] == "unknown" && item["observed_raw"] == -1 && item["reachable"] == true);
  item.clear();
  writeStatusStation(item.to<JsonObject>(),StatusStation(single,state,now));
  assert(item["last_command"] == "off" && item["bsid"] == "0012ABCD");
  assert(item["address_type"] == single.addressType && !item.containsKey("observed_ms"));
  StationConfig configs[kStations];
  for (unsigned i = 0; i < kStations; ++i) {
    configs[i].id = i+1; configs[i].hueId = i+6;
    std::memset(configs[i].name,'a'+i,40);
    std::snprintf(configs[i].mac,sizeof(configs[i].mac),"AA:BB:CC:DD:EE:%02X",i & 0xffu);
    configs[i].bsid = 0x0012abd0 + i;
  }
  DynamicJsonDocument config(kStationJsonCapacity);
  config["next_id"] = 30; writeStationList(config.createNestedArray("stations"),configs,true);
  assert(!config.overflowed());
  std::string saved; serializeJson(config,saved);
  DynamicJsonDocument restored(kStationJsonCapacity);
  assert(!deserializeJson(restored,saved));
  StationConfig parsed[kStations]; std::string error; uint32_t next = 30;
  assert(parseStationList(restored["stations"],parsed,nullptr,next,true,false,error));
  assert(std::strlen(parsed[15].name) == 40 && parsed[15].id == 16);
  assert(parsed[15].bsid == configs[15].bsid);
  MatterRegistry registry;
  registry.count = 32; registry.nextEndpoint = 100;
  for (unsigned i = 0; i < registry.count; ++i) {
    registry.entries[i].hueId = i+6; registry.entries[i].endpoint = i+3;
    std::snprintf(registry.entries[i].mac,sizeof(registry.entries[i].mac),"AA:BB:CC:DD:EE:%02X",i & 0xffu);
  }
  DynamicJsonDocument mapping(kMatterRegistryJsonCapacity);
  writeMatterRegistry(mapping.to<JsonObject>(),registry);
  assert(!mapping.overflowed());
  saved.clear(); serializeJson(mapping,saved);
  DynamicJsonDocument mapRestored(kMatterRegistryJsonCapacity);
  assert(!deserializeJson(mapRestored,saved));
  MatterRegistry restoredRegistry;
  assert(parseMatterRegistry(mapRestored.as<JsonVariantConst>(),restoredRegistry,error));
  assert(restoredRegistry.count == 32 && restoredRegistry.nextEndpoint == 100);
  std::cout << "Streamed status passed: 16 stations/results, bounded chunks/snapshot, escaped text, measurements, wrap/staleness and disconnects.\n";
}
