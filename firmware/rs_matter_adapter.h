#pragma once
#include "rs_runtime.h"
#include "matter_config.h"
#include "rs_matter_commands.h"
void processSerial();
constexpr char kMatterBridgeName[] = "Lighthouse-Bridge";
std::atomic<bool> matterInitializing{false}, matterReady{false}, matterPaired{false};
std::atomic<bool> matterServicesReady{false}, matterWindowOpen{false}, matterWindowPending{false};
std::atomic<const char*> matterError{"WAITING_WIFI"}, matterStartupPhase{"waiting_wifi"}, matterWindowError{""};
std::unique_ptr<MatterRegistry> matterRegistry;
bool matterRegistryValid = false, rsStarted = false;
String manualCode;
bool windowDispatched=false;
#if defined(CONFIG_IDF_TARGET_ESP32C3)
constexpr uint32_t kCommissioningQuietMs = 60000;
uint32_t commissioningQuietStarted = 0, commissioningLastSample = 0;
bool commissioningWindowSampled = false;

void logC3MemoryHeadroom(const char* phase) {
  const uint32_t worker = bleStackFreeMin.load(std::memory_order_relaxed);
  Serial.printf("C3 memory: phase=%s foreground_stack_free_min=%u ble_stack_sampled=%s ble_stack_free_min=%u dma_largest=%u\n",
    phase, static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)),
    worker == UINT32_MAX ? "false" : "true", worker == UINT32_MAX ? 0U : static_cast<unsigned>(worker),
    static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA)));
}

void commissioningHeapSample(const char* phase) {
  Serial.printf("Matter pairing heap: phase=%s free=%u largest=%u dma_largest=%u min=%u stack_watermark=%u failures=%u\n",
    phase, matterDataFree(), matterDataLargest(),
    static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA | MALLOC_CAP_8BIT)),
    static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
    static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)),
    static_cast<unsigned>(lh_rs_allocation_failures()));
}

void endCommissioningQuiet() {
  { Lock lock; commissioningQuiet = false; }
  commissioningHeapSample("after");
}
#endif
struct MatterBridgeInitializer { static bool started() { return rsStarted; } };
bool matterBeginResources() { return true; }
void matterEndResources() {}
bool loadRegistry(RustStore& own) {
  const String saved = own.getString("endpoints","");
  if (own.isKey("endpoints") && !saved.length()) { matterError = "MATTER_STORAGE_FAILED"; return false; }
  std::string error;
  if (saved.length()) {
    DynamicJsonDocument doc(kMatterRegistryJsonCapacity);
    MatterRegistry checkpoint;
    if (deserializeJson(doc,saved) || !parseMatterRegistry(doc.as<JsonVariantConst>(),checkpoint,error)) {
      matterError = "MATTER_REGISTRY_INVALID"; return false;
    }
    if (!planMatterRegistry(configs,configs,checkpoint,(*matterRegistry),error)) {
      matterError = "MATTER_IDS_EXHAUSTED"; return false;
    }
  } else if (!seedMatterRegistry(configs,(*matterRegistry),error)) { matterError = "MATTER_IDS_EXHAUSTED"; return false; }
  DynamicJsonDocument doc(kMatterRegistryJsonCapacity);
  writeMatterRegistry(doc.to<JsonObject>(),(*matterRegistry));
  if (doc.overflowed()) { matterError = "OUT_OF_MEMORY"; return false; }
  String json;
  if (!makeJsonRecord(json,doc)) { matterError = "OUT_OF_MEMORY"; return false; }
  if (saved != json && own.putString("endpoints",json) != json.length()) { matterError = "MATTER_STORAGE_FAILED"; return false; }
  matterRegistryValid = true;
  return true;
}


extern "C" bool lh_queue_power(uint16_t endpoint,unsigned command) {
  if (!matterRegistry) return false;
  MatterCommandAcceptance result;
  {
    Lock lock;
    result = acceptRsMatterCommand(configs,states,*matterRegistry,endpoint,command,millis(),
      matterReady && bleWorkerAvailable,blePaused || portalRequested || otaPrepared || restartPending);
  }
  Serial.printf("Matter command: station=%u, accepted=%s, target=%s\n",result.station,
    result.station ? "true":"false",result.on ? "ON":"SLEEP");
  return result.station != 0;
}

bool matterRefreshInfo() {
  char code[12]{}; bool paired=false,open=false;
  if(!lh_rs_info(code,sizeof(code),&paired,&open)) return false;
  manualCode=code; matterPaired=paired; matterWindowOpen=open;
  return !manualCode.length() || manualCode.length()==11;
}
bool matterLocalBegin() {
  matterStartupPhase = "local_registry";
  matterRegistry.reset(new(std::nothrow) MatterRegistry);
  if (!matterRegistry) { matterError = "OUT_OF_MEMORY"; return false; }
  RustStore own;
  if (!own.begin("lhmatter",false)) { matterError = "MATTER_STORAGE_FAILED"; return false; }
  const bool valid = loadRegistry(own); own.end();
  if (!valid) return false;
  matterReady = false; matterError = "LOCAL_MODE"; matterStartupPhase = "local_mode";
  Serial.println("Local BLE control ready; Matter is paused; no startup power commands sent.");
  return true;
}
bool matterBridgeBegin() {
  matterStartupPhase="rs_storage";
  matterRegistry.reset(new(std::nothrow) MatterRegistry);
  if(!matterRegistry) {matterError="OUT_OF_MEMORY";return false;}
  RustStore own;
  if(!own.begin("lhmatter",false)) {matterError="MATTER_STORAGE_FAILED";return false;}
  uint32_t passcode=own.getUInt("passcode",0);
  const uint16_t discriminator=own.getUShort("discriminator",esp_random()&0xfff);
  if(!passcode) {
    do {passcode=1+esp_random()%99999998;} while(passcode%11111111==0 || passcode==12345678 || passcode==87654321);
    if(own.putUInt("passcode",passcode)!=sizeof(passcode)){matterError="MATTER_STORAGE_FAILED";return false;}
  }
  if((!own.isKey("discriminator") && own.putUShort("discriminator",discriminator)!=sizeof(discriminator)) || !loadRegistry(own)){matterError="MATTER_STORAGE_FAILED";return false;}
  own.end();
  std::unique_ptr<RsConfig> config(new(std::nothrow) RsConfig{});
  if(!config){matterError="OUT_OF_MEMORY";return false;}
  config->passcode=passcode;config->discriminator=discriminator;
  String bridgeMac=WiFi.macAddress();bridgeMac.replace(":","");
  String identity="lhm-"+bridgeMac;
  strncpy(config->serial,identity.c_str(),sizeof(config->serial)-1);
  for(unsigned i=0;i<kStations;++i){
    if(!matterStation(configs[i])) continue;
    const int binding=matterBindingIndex(*matterRegistry,configs[i].hueId,configs[i].mac);
    if(binding<0){matterError="MATTER_REGISTRY_INVALID";return false;}
    auto& station=config->stations[config->count++];
    station.endpoint=matterRegistry->entries[binding].endpoint;
    memcpy(station.name,configs[i].name,matterLabelBytes(configs[i].name));
    const String unique="lhm-"+bridgeMac+(station.endpoint==1 ? "-"+String(configs[i].hueId) : "-e"+String(station.endpoint));
    strncpy(station.unique,unique.c_str(),sizeof(station.unique)-1);
  }
  matterStartupPhase="rs_model";
  Serial.printf("rs-matter allocations: stack_bytes=%u task_bytes=%u loop_stack_bytes=%u free_8bit=%u largest_8bit=%u\n",
    static_cast<unsigned>(lh_rs_stack_bytes()),static_cast<unsigned>(lh_rs_task_bytes()),
#ifdef LH_NATIVE_IDF
    unsigned(CONFIG_ESP_MAIN_TASK_STACK_SIZE),matterDataFree(),matterDataLargest());
#else
    static_cast<unsigned>(getArduinoLoopTaskStackSize()),matterDataFree(),matterDataLargest());
#endif
  rsStarted=lh_rs_begin(config.get());config.reset();
  if(!rsStarted){matterError="MATTER_START_FAILED";return false;}
  const uint32_t began=millis();
  int state=0;
  while((state=lh_rs_pump())==0 && millis()-began<15000){server.handleClient();processSerial();delay(2);}
  if(state!=1 || !matterRefreshInfo()){
    lh_rs_stop(); // Release UDP sockets before starting HTTP-only mDNS.
    rsStarted=false;matterError="MATTER_START_FAILED";return false;
  }
  matterReady=true;matterError="";matterStartupPhase="ready";
  Serial.println("rs-matter endpoints ready; no startup power commands sent.");
  return true;
}
bool matterPrepareConfiguration(const StationConfig* next, std::string& error) {
  if (!matterRegistryValid || matterInitializing || restartPending) { error = "MATTER_NOT_READY"; return false; }
  MatterRegistry planned;
  if (!planMatterRegistry(configs,next,(*matterRegistry),planned,error)) return false;
  String json;
  if (!makeConfigString(json,[&](auto& writer) { return streamRegistry(writer,planned); })) {
    error = "OUT_OF_MEMORY"; return false;
  }
  if (!writeConfigNvsString("lhmatter", "endpoints", json)) { error = "MATTER_STORAGE_FAILED"; return false; }
  (*matterRegistry) = planned;
  return true;
}
void matterConfigurationChanged() {
  Lock lock;
  matterReady = false; matterError = "RESTARTING";
  blePaused = true; restartAt = millis(); restartPending = true;
}
void matterPrivateInfo(JsonDocument& doc, bool includeCode) {
  doc["protocol"] = 1; doc["version"] = LH_FIRMWARE_VERSION;
  doc["engine"] = "rs-matter"; doc["network_mode"] = usingLocalWifi() ? "local" : "home";
  doc["bridge_name"] = kMatterBridgeName;
  doc["wifi_connected"] = WiFi.status() == WL_CONNECTED;
  doc["ready"] = matterReady.load() && bleWorkerAvailable.load(); doc["paired"] = matterPaired.load();
  doc["commissioning_open"] = matterWindowOpen.load();
  doc["commissioning_pending"] = matterWindowPending.load();
#if defined(CONFIG_IDF_TARGET_ESP32C3)
  const uint32_t elapsed = millis() - commissioningQuietStarted;
  if (commissioningQuiet && elapsed < kCommissioningQuietMs)
    doc["commissioning_quiet_ms"] = kCommissioningQuietMs - elapsed;
#endif
  doc["startup_phase"] = matterStartupPhase.load();
  doc["commissioning_error"] = matterWindowError.load(); doc["error"] = bleWorkerAvailable.load() ? matterError.load() : bleStartupError.load();
  if (includeCode && !*matterWindowError.load() && !matterWindowPending && matterWindowOpen && matterReady && bleWorkerAvailable && manualCode.length()) doc["pairing_code"] = manualCode;
  else doc["pairing_code"] = nullptr;
}
__attribute__((noinline)) void emitMatterInfo() {
  static_assert(kStations==16 && sizeof(configs[0].name)==sizeof(SerialStation::name),"USB station limits");
  SerialMatter data{};
  data.bridge=kMatterBridgeName;
  data.local=usingLocalWifi();
  data.connected=WiFi.status()==WL_CONNECTED;
  const bool worker=bleWorkerAvailable.load();
  data.ready=matterReady.load() && worker;
  data.paired=matterPaired.load();
  data.open=matterWindowOpen.load();
  data.pending=matterWindowPending.load();
  data.phase=matterStartupPhase.load();
  data.windowError=matterWindowError.load();
  data.error=worker ? matterError.load() : bleStartupError.load();
  data.code=manualCode.length() ? manualCode.c_str() : nullptr;
#if defined(CONFIG_IDF_TARGET_ESP32C3)
  const uint32_t elapsed=millis()-commissioningQuietStarted;
  if(commissioningQuiet && elapsed<kCommissioningQuietMs)data.quiet=kCommissioningQuietMs-elapsed;
#endif
  if(stateMutex) {
    Lock lock;
    data.uptime=millis();
    for(unsigned i=0;i<kStations;++i) {
      if(!matterStation(configs[i]))continue;
      auto& row=data.rows[data.count++];
      row.id=configs[i].id;
      memcpy(row.name,configs[i].name,sizeof(row.name));
      row.reachable=matterReachable(configs[i],states[i],data.uptime);
      row.raw=configs[i].bsid ? -1 : states[i].observed;
      row.ms=states[i].observedMs;
      row.command=commandStatus(states[i],data.uptime);
    }
  } else data.uptime=millis();
  sendSerialJson(3,&data);
}

bool matterOpenCommissioning() {
  if (!matterReady || !bleWorkerAvailable || restartPending) return false;
  if (matterWindowPending.exchange(true)) return true;
#if defined(CONFIG_IDF_TARGET_ESP32C3)
  { Lock lock; commissioningQuiet = true; }
  commissioningQuietStarted = commissioningLastSample = millis();
  commissioningWindowSampled = false;
  commissioningHeapSample("before");
#endif
  windowDispatched=false; manualCode = ""; matterWindowError = ""; return true;
}
void matterSetHostname(const String& value) {
  // rs-matter owns its DNS-SD responder. Never stop it through Arduino mDNS.
  (void)value; // The responder reloads the saved hostname on its next check.
}
extern "C" uint32_t lh_rs_observed(uint16_t endpoint) {
  Lock lock;
  for(unsigned i=0;i<kStations;++i){
    if(!matterStation(configs[i])) continue;
    const int binding=matterBindingIndex(*matterRegistry,configs[i].hueId,configs[i].mac);
    if(binding>=0 && matterRegistry->entries[binding].endpoint==endpoint)
      return (matterOn(configs[i],states[i])?1:0) | (matterReachable(configs[i],states[i],millis())?2:0);
  }
  return 0;
}
void matterBridgeLoop() {
  if(!rsStarted) {
    lh_rs_mdns_recovery(usingLocalWifi());
    return;
  }
  if(lh_rs_pump()<0){
    rsStarted=false;
#if defined(CONFIG_IDF_TARGET_ESP32C3)
    if (commissioningQuiet) endCommissioningQuiet();
#endif
    matterReady=false;matterError="MATTER_RUNTIME_FAILED";return;
  }
  static uint32_t last=0;
  if(!matterReady || millis()-last<250) return;
  last=millis();
  static uint32_t logged=0;
  if(millis()-logged>=15000){
    logged=millis();
    Serial.printf("rs-matter diag: ready=%s paired=%s window=%s free_8bit=%u largest_8bit=%u min_8bit=%u stack_watermark=%u arena_used=%u arena_bytes=%u allocation_failures=%u\n",
      matterReady.load()?"true":"false",matterPaired.load()?"true":"false",matterWindowOpen.load()?"open":"closed",
      matterDataFree(),matterDataLargest(),heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT),static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)),
      static_cast<unsigned>(lh_rs_arena_used()),static_cast<unsigned>(lh_rs_arena_bytes()),
      static_cast<unsigned>(lh_rs_allocation_failures()));
#if defined(CONFIG_IDF_TARGET_ESP32C3)
    logC3MemoryHeadroom("runtime");
#endif
    lh_rs_emit_network_diagnostics();
  }
  if(matterWindowPending){
    if(!windowDispatched){
#if defined(CONFIG_IDF_TARGET_ESP32C3)
      bool draining;
      { Lock lock; draining = bleActive && millis() - commissioningQuietStarted < 6000; }
      if (draining) return;
#endif
      windowDispatched=lh_rs_open();
      if(!windowDispatched){matterWindowError="MATTER_WINDOW_FAILED";matterWindowPending=false;}
    }else if(!lh_rs_pending()) matterWindowPending=false;
  }
  if(!matterRefreshInfo()) matterError="MATTER_STATUS_FAILED";
#if defined(CONFIG_IDF_TARGET_ESP32C3)
  if (commissioningQuiet) {
    const uint32_t now = millis();
    if (now - commissioningQuietStarted >= kCommissioningQuietMs ||
        (!matterWindowPending && !matterWindowOpen)) {
      endCommissioningQuiet();
    } else if ((!commissioningWindowSampled && matterWindowOpen && !matterWindowPending) ||
               now - commissioningLastSample >= 5000) {
      const bool opened = matterWindowOpen && !matterWindowPending;
      commissioningHeapSample(opened && !commissioningWindowSampled ? "window_open" : "during");
      commissioningWindowSampled |= opened;
      commissioningLastSample = now;
    }
  }
#endif
}

extern "C" void lh_rs_hostname(char* out,size_t size){if(size){strncpy(out,hostname.c_str(),size-1);out[size-1]=0;}}

extern "C" uint32_t lh_rs_generation(uint16_t endpoint){
  Lock lock;
  for(unsigned i=0;i<kStations;++i){
    if(!matterStation(configs[i])) continue;
    const int binding=matterBindingIndex(*matterRegistry,configs[i].hueId,configs[i].mac);
    if(binding>=0 && matterRegistry->entries[binding].endpoint==endpoint) return states[i].generation;
  }
  return 0;
}
