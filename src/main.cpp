#ifdef LH_NATIVE_IDF
#include "idf_bridge.h"
#include <mbedtls/platform_util.h>
#else
#include <Arduino.h>
#endif
#include "bridge_json.h"
#include "rs_runtime.h"
#ifdef LH_SDK_BLE
#include "rs_sdk_ble.h"
#else
#include <NimBLEDevice.h>
namespace bridgeBle {
static bool init(const char* name){return NimBLEDevice::init(name);}
static bool deinit(){return NimBLEDevice::deinit(false);}
}
#endif
#include "rs_store.h"
#ifdef LH_NATIVE_IDF
#include "idf_bridge.h"
#else
#include <WiFi.h>
#endif
#ifdef LH_NATIVE_IDF
#include "idf_bridge.h"
#else
#include <AsyncUDP.h>
#endif
enum HTTPMethod { HTTP_GET, HTTP_POST };
enum { RAW_START, RAW_WRITE, RAW_END, RAW_ABORTED };
enum { UPLOAD_FILE_START, UPLOAD_FILE_WRITE, UPLOAD_FILE_END, UPLOAD_FILE_ABORTED };
#include <esp_wifi.h>
#include <esp_ota_ops.h>
#include <nvs.h>
#include <mbedtls/sha256.h>
#include <mbedtls/version.h>
#include <memory>
#include "station_config.h"
#include "ota_receiver.h"
#include "bridge_core.h"
#include "web_ui_gzip.h"
#include "wifi_portal_gzip.h"
#include "status_api.h"
#include "startup_sequence.h"
#include "config_stream.h"
#include "matter_http.h"
#include "http_body.h"
#include <esp_mac.h>
#include <esp_heap_caps.h>
#include <atomic>
#include "password_hash.h"
#include "web_account.h"
#include "local_wifi_page.h"
#include "rs_wifi_portal.h"
#include "network_mode.h"
#include "gpio_buttons.h"
#include "remote_buttons.h"
#include <esp_sleep.h>
#include <driver/rtc_io.h>
bool localWifiMode = false, localApReady = false, wifiSetupBoot = false;
std::atomic<uint32_t> wifiApEvent{0}, wifiApJoins{0}, wifiApLeaves{0}, wifiApReason{0};
String portalModeToken;
bool webUsernameEnabled = false;
String webUsername;
String roomName;
bool maintenanceWaitIdle=false;
bool remoteOnly = false;
int identifySlot = -1;
bool stationInfoJob = false;
uint32_t identifyJob = 0;
const char* identifyResult = nullptr;

#if MBEDTLS_VERSION_MAJOR >= 3
#define LH_SHA_START mbedtls_sha256_starts
#define LH_SHA_UPDATE mbedtls_sha256_update
#define LH_SHA_FINISH mbedtls_sha256_finish
#else
#define LH_SHA_START mbedtls_sha256_starts_ret
#define LH_SHA_UPDATE mbedtls_sha256_update_ret
#define LH_SHA_FINISH mbedtls_sha256_finish_ret
#endif

#if defined(CONFIG_IDF_TARGET_ESP32C3) || defined(CONFIG_IDF_TARGET_ESP32C6)
#define LH_BOOT_PIN 9
#else
#define LH_BOOT_PIN 0
#endif
using namespace bridge;
MatterWebServer server(80);
#ifdef LH_SDK_BLE
static_assert(CONFIG_BT_NIMBLE_ENABLED && CONFIG_BT_NIMBLE_ROLE_CENTRAL && CONFIG_BT_NIMBLE_ROLE_OBSERVER,"SDK needs NimBLE central and observer");
#else
static_assert(CONFIG_BT_NIMBLE_MAX_CONNECTIONS == 1,"The sequential Matter worker needs one BLE connection");
static_assert(!CONFIG_BT_NIMBLE_ROLE_PERIPHERAL && !CONFIG_BT_NIMBLE_ROLE_BROADCASTER &&
              CONFIG_BT_NIMBLE_ROLE_CENTRAL && CONFIG_BT_NIMBLE_ROLE_OBSERVER,"Use only the Lighthouse client/scanner roles");
#endif
RustStore prefs;
SemaphoreHandle_t stateMutex;
StationConfig configs[kStations];
StationState states[kStations];
std::atomic<bool> bleWorkerAvailable{false};
std::atomic<const char*> bleStartupError{"BLE_STARTING"};
ButtonBinding gpioButtons[2];
ButtonDebouncer gpioDebounce[2];
void applyButtonPins() {
  for (unsigned i=0;i<2;++i) {
    gpioDebounce[i] = ButtonDebouncer{};
    if (gpioButtons[i].pin >= 0) pinMode(gpioButtons[i].pin, INPUT_PULLUP);
  }
}
bool parseButtons(JsonVariantConst value, ButtonBinding (&out)[2]) {
  if (!value.is<JsonArrayConst>() || value.size()!=2) return false;
  for (unsigned i=0;i<2;++i) {
    const auto item=value[i];
    if (!item["pin"].is<int>() || !item["action"].is<const char*>()) return false;
    const int pin=item["pin"].as<int>();
#ifdef LH_RUST_CONFIG
    if (!lh_button_parse(pin,item["action"].as<const char*>(),&out[i])) return false;
#else
    if (pin < -1 || pin > 48) return false;
    out[i].pin=pin;
    const char* action=item["action"];
    if (!strcmp(action,"disabled")) out[i].action=ButtonAction::Disabled;
    else if (!strcmp(action,"all_on")) out[i].action=ButtonAction::AllOn;
    else if (!strcmp(action,"all_off")) out[i].action=ButtonAction::AllOff;
    else return false;
#endif
  }
  return validButtonBindings(out);
}
uint32_t nextHueId = 1;
String customDeviceName;
bool otaPrepared = false, otaUploading = false, otaSucceeded = false, otaCandidateReady = false, otaRequestAuthorized = false;
void emitDeviceInfo();
String otaToken, otaOwner, otaError;
uint32_t otaPreparedAt = 0, restartAt = 0;
bool restartPending = false;
String accessKey, apName, hostname;
String webSalt, webHash, rememberedSessionHash, webBootId;
bool usingLocalWifi() {
  return localWifiMode;
}
IPAddress bridgeAddress() { return usingLocalWifi() ? WiFi.softAPIP() : WiFi.localIP(); }
#ifdef LH_NATIVE_IDF
struct WebSession { uint32_t seen; char token[49]; bool bootstrap, remembered; };
static_assert(sizeof(WebSession)==56 && offsetof(WebSession,bootstrap)==53, "Rust session layout");
extern "C" int8_t lh_session_store(WebSession*,uint32_t,const char*,size_t,bool,bool);
extern "C" void lh_session_clear(WebSession*,int);
extern "C" int8_t lh_session_lookup(WebSession*,uint32_t,const char*,size_t,bool,
                                    bool(*)(const char*,const char*),bool(*)(const char*));
extern "C" uint16_t lh_web_login(LoginLimit*,uint32_t,bool,bool,void*,bool(*)(void*,uint8_t),uint32_t(*)());
#else
struct WebSession { String token; uint32_t seen = 0; bool bootstrap = false, remembered = false; };
#endif
WebSession sessions[4];
LoginLimit loginLimit;
bool servicesStarted = false;
bool blePaused = false;
bool bleActive = false;
#if defined(CONFIG_IDF_TARGET_ESP32C3)
bool dashboardTransfer = false; // Guarded by Lock, like worker scheduling.
bool commissioningQuiet = false; // Guarded by Lock in both tasks.
std::atomic<uint32_t> bleStackFreeMin{UINT32_MAX}; // Published by the worker after its first job.
std::atomic<uint32_t> bleMemoryRefusals{0};
uint32_t failuresDuringHttp = 0; // Foreground only, includes concurrent work.
#endif
bool portalRequested = false;
bool alexaReady = false;
bool scanPending = false, scanning = false;
bool refreshRequested[kStations]{};
uint32_t scanFinishedMs = 0;
using FoundStation = StatusDiscovery;
FoundStation found[16]{};
#include "matter_scan.h"
#include "rs_link.h"
unsigned foundCount = 0;
bool foundTruncated = false;

struct Lock {
  Lock() { xSemaphoreTake(stateMutex, portMAX_DELAY); }
  ~Lock() { xSemaphoreGive(stateMutex); }
};

uint32_t matterDataFree() { return heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT); }
uint32_t matterDataLargest() { return heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT); }
#if defined(CONFIG_IDF_TARGET_ESP32C3)
enum class HttpDmaRoute : uint8_t { Dashboard, CompactStatus, FullStatus };
struct HttpDmaSample {
  const uint32_t before = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
  const uint32_t failures = lh_rs_allocation_failures();
  void report(HttpDmaRoute route, size_t bytes, bool complete) const {
    const uint32_t after = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
    const uint32_t minimum = std::min(before,std::min(after,server.minimumPacedDmaBlock()));
    const uint32_t failed = lh_rs_allocation_failures() - failures;
    failuresDuringHttp += failed;
    const uint32_t now = millis();
    static uint32_t last[3]{};
    static const char* const names[] = {"dashboard","status_compact","status_full"};
    const unsigned index = static_cast<unsigned>(route);
    if (complete && !failed && minimum >= 2048 && last[index] && now - last[index] < 10000) return;
    last[index] = now;
    char line[176];
    snprintf(line,sizeof(line),
             "HTTP DMA: route=%s bytes=%u complete=%u before=%u minimum=%u after=%u alloc_failures=%u\n",
             names[index],static_cast<unsigned>(bytes),static_cast<unsigned>(complete),
             unsigned(before),unsigned(minimum),unsigned(after),unsigned(failed));
    Serial.print(line);
  }
};
#endif
struct JsonHttpSink {
  bool paced;
  explicit JsonHttpSink(bool pace = false) : paced(pace) {}
  size_t write(const uint8_t* data, size_t size) {
    const size_t sent = server.writeBytes(data,size,paced);
    if (paced && sent == size) delay(12);
    return sent;
  }
};
void restartBridge() {
  // rs-matter commits every persistence mutation before acknowledging it.
  ESP.restart();
}
// Share the document serializer between HTTP and NVS.
__attribute__((noinline)) bool writeJsonDocument(const JsonDocument& doc, JsonStreamWriter& writer) {
  serializeJson(doc,writer);
  return writer.flush();
}
#include "rs_serial.h"
void sendSerialJson(uint8_t kind,const void* snapshot) {
#if defined(LH_NATIVE_IDF) && CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG
  // A disconnected USB host may have missed the end of the last log line.
  Serial.println();
#endif
  Print& output=Serial;
  JsonStreamWriter writer(output);
  if(lh_serial_json(kind,LH_FIRMWARE_VERSION,snapshot,&writer,rsStatusWrite<JsonStreamWriter>)) writer.flush();
  Serial.println();
}
void sendJson(int code, const JsonDocument& doc) {
  if (doc.overflowed()) {
    server.sendHeader("Cache-Control", "no-store");
    server.send(500, "application/json", "{\"error\":\"OUT_OF_MEMORY\"}");
    return;
  }
  server.sendHeader("Cache-Control", "no-store");
  server.setContentLength(measureJson(doc));
  server.send(code,"application/json; charset=utf-8","");
  JsonHttpSink sink; JsonStreamWriter writer(sink);
  if (!writeJsonDocument(doc,writer)) server.client().stop();
}
#include "rs_reply.h"
String sessionDigest(const char* token) {
  mbedtls_sha256_context context;
  uint8_t digest[32];
  mbedtls_sha256_init(&context);
  const bool hashed = LH_SHA_START(&context,0)==0 &&
    LH_SHA_UPDATE(&context,reinterpret_cast<const uint8_t*>(token),48)==0 &&
    LH_SHA_FINISH(&context,digest)==0;
  mbedtls_sha256_free(&context);
  if (!hashed) return "";
  char hex[65]{};
  for (unsigned i=0;i<sizeof digest;++i) snprintf(hex+2*i,3,"%02x",digest[i]);
  return hex;
}
String sessionHash(const String& token) {
  return token.length()==48 ? sessionDigest(token.c_str()) : String();
}
#ifdef LH_NATIVE_IDF
int storeWebSession(const String& token, bool bootstrap, bool remembered) {
  return lh_session_store(sessions,millis(),token.c_str(),token.length(),bootstrap,remembered);
}
int sessionIndex() {
  const auto& cookies = server.header("Cookie");
  return lh_session_lookup(sessions,millis(),cookies.c_str(),cookies.length(),
    webHash.length() && rememberedSessionHash.length(),
    [](const char* a,const char* b) {
      volatile uint8_t difference=0;
      for (unsigned i=0;i<48;++i) difference |= a[i]^b[i];
      return difference==0;
    },
    [](const char* token) { return equalSecret(rememberedSessionHash,sessionDigest(token)); });
}
void clearSessions(int index=-1) { lh_session_clear(sessions,index); }
#else
unsigned storeWebSession(const String& token,bool bootstrap,bool remembered) {
  uint32_t seen[4];
  uint8_t occupiedMask=0;
  for (unsigned i=0;i<4;++i) {
    seen[i]=sessions[i].seen;
    if (sessions[i].token.length()) occupiedMask |= 1u<<i;
  }
  const uint32_t now=millis();
  const unsigned selected=lh_session_slot(now,seen,occupiedMask);
  sessions[selected]={token,now,bootstrap,remembered};
  return selected;
}
int sessionIndex() {
  const String& cookies = server.header("Cookie");
  size_t position=0, start=0, end=0;
  while (lh_next_session(cookies.c_str(),cookies.length(),&position,&start,&end)) {
    const String token = cookies.substring(start,end);
    uint32_t seen[4];
    uint8_t matches=0;
    for (unsigned i=0;i<4;++i) {
      seen[i]=sessions[i].seen;
      if (sessions[i].token.length() && equalSecret(sessions[i].token,token)) matches |= 1u<<i;
    }
    const uint32_t now=millis();
    const int index=lh_session_match(now,seen,matches);
    if (index>=0) { sessions[index].seen=now; return index; }
    if (webHash.length() && rememberedSessionHash.length() && equalSecret(rememberedSessionHash,sessionHash(token)))
      return storeWebSession(token,false,true);
  }
  return -1;
}
void clearSessions(int index=-1) {
  if (index<0) { for (auto& s:sessions) s.token=""; }
  else sessions[index].token="";
}
#endif
void issueSession(bool bootstrap, const String& token, bool remembered=false) {
  storeWebSession(token,bootstrap,remembered);
  server.sendHeader("Set-Cookie", "LHSESSION=" + token +
    (remembered ? "; Path=/; HttpOnly; SameSite=Strict; Max-Age=2592000" :
                  "; Path=/; HttpOnly; SameSite=Strict; Max-Age=43200"));
}
bool authenticated(bool adminOnly = false, bool allowBootstrap = false) {
  const int index = sessionIndex();
  if (index >= 0) {
    if (sessions[index].bootstrap && !allowBootstrap) { fail(428, "PASSWORD_REQUIRED"); return false; }
    return true;
  }
  if (!adminOnly && accessKey.length() && equalSecret(server.header("X-API-Key"), accessKey)) return true;
  fail(401, "LOGIN_REQUIRED"); return false;
}
extern "C" bool lh_wifi_origin(const char*,size_t,const char*,size_t);
bool requestOriginMatches() {
  const auto& origin=server.header("Origin");
  const auto& host=server.hostHeader();
  return lh_wifi_origin(origin.c_str(),origin.length(),host.c_str(),host.length());
}
bool sameOriginJson() {
  if (!requestOriginMatches()) {
    fail(403, "ORIGIN_DENIED"); return false;
  }
  if (!server.header("Content-Type").startsWith("application/json")) {
    fail(415, "JSON_REQUIRED"); return false;
  }
  return true;
}
bool mutationAllowed() {
  return authenticated() && sameOriginJson();
}
bool readBody(JsonDocument& doc) {
  if (server.arg("plain").length() > 8192) { fail(413, "REQUEST_TOO_LARGE"); return false; }
#ifdef LH_NATIVE_IDF
  const auto error=deserializeJson(doc,server.takePlainBody());
#else
  const auto error=deserializeJson(doc,server.arg("plain"));
#endif
  if (error) { fail(400, "JSON_INVALID"); return false; }
  return true;
}
bool occupied(bool includeRead = true) { // Caller holds stateMutex.
  if (identifySlot >= 0) return true;
  if (scanning || scanPending) return true;
  if (includeRead && bleActive) return true;
#ifdef LH_NATIVE_IDF
  return lh_station_occupied(states,includeRead);
#else
  for (auto& state : states) if (state.busy || state.pending || (includeRead && state.reading)) return true;
  return false;
#endif
}
bool queueTarget(int slot, Target target, bool configuredOff = false) {
  if (!bleWorkerAvailable.load()) return false;
  Lock lock;
  if (blePaused || portalRequested || otaPrepared || restartPending) return false;
#ifdef LH_NATIVE_IDF
  return lh_queue_target(configs,states,slot,target,configuredOff,remoteOnly,millis());
#else
  bool accepted = false;
  for (unsigned i = 0; i < kStations; ++i) {
    if ((slot < 0 || slot == static_cast<int>(configs[i].id)) && configs[i].mac[0]) {
      const auto goal = configuredOff ? offTarget(configs[i]) : target;
      if (configs[i].bsid && goal == Target::Standby) continue;
      request(states[i], goal, millis(),
              slot < 0 && !remoteOnly);
      accepted = true;
    }
  }
  return accepted;
#endif
}


// BLE is confined to this worker: scan, connect, write and disconnect never
// block the HTTP and Matter loop. One connection at a time for up to 16 stations.
void waitForBleCleanup() {
  // Never overlap a scan or new link with a pending disconnect.
  lh_link_cleanup([](){
    Serial.println("BLE disconnect cleanup is still pending; worker waits before further radio work.");
  });
}

void refreshRetryAddress(StationConfig& config) {
  waitForBleCleanup();
  MatterScanCapture capture; capture.assigned = config.mac;
  const int code = runMatterScan(capture,false,2000);
  const auto& result = capture.recovery;
  if (code) Serial.printf("Station %u: retry scan failed, BLE code=%d\n",config.id,code);
  if (result.seen) {
    if (config.bsid && result.addressType <= 1) config.addressType = result.addressType;
    Serial.printf("Station %u: retry scan: advertisement seen, RSSI=%d dBm, address_type=%u, advertised_address_type=%u, adv_type=%u\n",
      config.id,result.rssi,config.addressType,result.addressType,result.type);
  } else if (result.matched) {
    Serial.printf("Station %u: retry scan: address seen, RSSI=%d dBm, adv_type=%u, advertised_address_type=%u (not connectable)\n",
      config.id,result.rssi,result.type,result.addressType);
  } else Serial.printf("Station %u: retry scan: assigned address not seen within 2 seconds; reports_seen=%u\n",
      config.id,result.reports);
}

void logBleFailure(unsigned slot, const char* error, int code, unsigned attempt, uint8_t addressType) {
  Serial.printf("Station %u: %s, BLE code=%d, worker_attempt=%u, address_type=%u, host_retry_limit=1%s\n", slot,
                error, code, attempt + 1, addressType,
                code == BLE_HS_HCI_ERR(BLE_ERR_CONN_ESTABLISHMENT)
                  ? " (HCI 0x3e: connection establishment failed)"
                  : code == BLE_HS_ETIMEOUT ? " (connection timeout)" : "");
}

#include "rs_station_info.h"
#include "rs_worker.h"
bool accessPower(const StationConfig& config, const Target* target, int& observed, StationError& error, int& bleError
                 , bool identify = false, bool info = false
                 ) {
  waitForBleCleanup();
  bleError = 0;
  constexpr uint32_t minimumFree = 4096;
#ifdef LH_SDK_BLE
  constexpr uint32_t minimumLargest = 512;
#else
  constexpr uint32_t minimumLargest = sizeof(NimBLEClient) + 128;
#endif
  const uint32_t free = matterDataFree();
  const uint32_t largest = matterDataLargest();
  if (free < minimumFree || largest < minimumLargest) {
#if defined(CONFIG_IDF_TARGET_ESP32C3)
    // Arduino Print::printf can allocate for a line this long.
    bleMemoryRefusals.fetch_add(1, std::memory_order_relaxed);
    char sample[176];
    const uint32_t dma = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
    snprintf(sample, sizeof(sample),
             "BLE_NO_MEMORY guard: station=%u free_internal=%u largest_internal=%u largest_dma=%u required_free=%u required_largest=%u\n",
             unsigned(config.id),unsigned(free),unsigned(largest),unsigned(dma),unsigned(minimumFree),unsigned(minimumLargest));
    Serial.print(sample);
#endif
    error = StationError::NoMemory; bleError = BLE_HS_ENOMEM; return false;
  }
  uint8_t value[BLE_ATT_ATTR_MAX_LEN];
  GattJob job{};
  job.bytes = value;
  job.capacity = sizeof(value);
  StationReader reader{&job,config.mac,value,0,0,config.addressType,0,false};
  const int result = target || identify
      ? lh_gatt_write(&reader, config.bsid, target ? static_cast<uint8_t>(*target) : 0,
                      identify, lh_reader_connect, lh_reader_select, lh_reader_send, waitAttribute, lh_reader_read)
      : lh_gatt_read(&reader, config.bsid != 0, info ? &stationInfo : nullptr, lh_reader_connect, lh_reader_read);
  if (result >= 0) {
    if (!info && !identify) observed = result;
  } else {
    switch (result) {
      case -1: error = StationError::ConnectFailed; break;
      case -2: error = StationError::PowerCharacteristicMissing; break;
      case -3: error = StationError::ReadFailed; break;
      case -5: error = StationError::IdentifyUnsupported; break;
      default: error = StationError::WriteFailed; break;
    }
    bleError = reader.error ? reader.error : radioLink::state.load();
  }
  radioLink::closeLink();
  return result >= 0 || (target && result == -3);
}

#ifdef LH_NATIVE_IDF
static_assert(sizeof(FoundStation) == 72 && sizeof(found) == 16 * 72 &&
              sizeof(stationInfo.name) == 32 && sizeof(StationConfig::mac) == 18, "scan ABI");
extern "C" bool lh_scan_complete(FoundStation*, const FoundStation*, unsigned*, bool*, uint32_t*,
                                  int, unsigned, bool, uint32_t);
extern "C" uint8_t lh_identify_complete(const FoundStation*, unsigned, const char*, char*, bool, bool, bool);
#endif
void discoverStations() {
  waitForBleCleanup();
  Serial.println("BLE discovery: started (read-only, 5000 ms scan).");
  FoundStation next[16]{};
  MatterScanCapture capture; capture.entries = next;
  const int code = runMatterScan(capture,true,5000);
  const unsigned count = capture.count;
  const bool truncated = capture.truncated;
#ifdef LH_NATIVE_IDF
  bool published;
  {
    Lock lock;
    published = lh_scan_complete(found, next, &foundCount, &foundTruncated, &scanFinishedMs,
                                 code, count, truncated, millis());
    scanning = false;
  }
  if (!published) {
    Serial.printf("BLE discovery: failed, BLE code=%d\n", code);
    return;
  }
#else
  if (code) {
    { Lock lock; scanning = false; }
    Serial.printf("BLE discovery: failed, BLE code=%d\n",code);
    return; // Retain earlier discovery results/timestamp on an incomplete scan.
  }
  {
    Lock lock;
    memcpy(found, next, sizeof(found));
    foundCount = count;
    foundTruncated = truncated;
    scanning = false;
    scanFinishedMs = millis();
  }
#endif
  Serial.printf("BLE discovery: completed, found=%u, truncated=%s\n",count,truncated ? "true" : "false");
}

void bleWorker(void*) {
  while (!bleWorkerAvailable.load()) vTaskDelay(pdMS_TO_TICKS(20));
  uint8_t cursor = 0;
  uint8_t readCursor = 0;
  StationReadRetry readRetries[kStations]{};
  for (;;) {
    waitForBleCleanup();
    int selected = -1;
    StationConfig config;
    WorkerJob job{};
    bool doScan = false;
    bool readOnly = false;
    bool identify = false, info = false;
    {
      Lock lock;
#if defined(CONFIG_IDF_TARGET_ESP32C3)
      const auto admission = lh_worker_admit(blePaused, dashboardTransfer, commissioningQuiet);
#else
      const auto admission = lh_worker_admit(blePaused, false, false);
#endif
      if (admission) {
        const bool quiet = admission == 2;
        const uint32_t now = millis();
        const auto plan = planWorker({configs, states, readRetries, refreshRequested, now},
                                     cursor, quiet, remoteOnly, identifySlot, scanPending, readCursor);
        selected = plan.slot;
        readOnly = plan.kind == WorkerKind::Read;
        if (plan.kind == WorkerKind::Identify) {
          identify = true;
          info = stationInfoJob;
        }
        if (plan.kind == WorkerKind::Scan) {
          scanPending = false;
          scanning = doScan = true;
        }
        if (selected >= 0) {
          config = configs[selected];
          lh_worker_take(&states[selected], &readRetries[selected], &refreshRequested[selected],
                         now, plan.kind, &job);
        }
      }
      bleActive = selected >= 0 || doScan;
    }
    if (doScan) discoverStations();
    if (selected >= 0) {
      const auto generation = job.generation;
      const auto target = job.target;
      const bool retryRead = job.retry;
      StationError error = StationError::None;
      int observed = -1;
      bool sent = false;
      int bleError = 0;
      if (identify) {
        const bool completed = accessPower(config, nullptr, observed, error, bleError, !info, info);
        waitForBleCleanup();
        Lock lock;
#ifdef LH_NATIVE_IDF
        static const char* const results[] = {"", "STATION_INFO_FAILED", "IDENTIFY_UNSUPPORTED", "IDENTIFY_FAILED"};
        identifyResult = results[lh_identify_complete(found, foundCount, config.mac, stationInfo.name,
                                                      completed, info, error == StationError::IdentifyUnsupported)];
#else
        if (completed && info && !stationInfo.name[0]) {
          for (unsigned i = 0; i < foundCount; ++i) {
            if (!strcmp(found[i].mac, config.mac)) {
              snprintf(stationInfo.name, sizeof stationInfo.name, "%s", found[i].name);
              break;
            }
          }
        }
        identifyResult = completed ? "" : info ? "STATION_INFO_FAILED" : error == StationError::IdentifyUnsupported
                         ? "IDENTIFY_UNSUPPORTED" : "IDENTIFY_FAILED";
#endif
        identifySlot = -1;
      } else
      if (readOnly) {
        auto& retry = readRetries[selected];
        bool mayRead = true;
        if (job.recover) {
          refreshRetryAddress(config);
          Lock lock;
          const auto& state = states[selected];
          const uint32_t now = millis();
          bool blocked = blePaused;
#if defined(CONFIG_IDF_TARGET_ESP32C3)
          blocked |= dashboardTransfer;
          const bool quiet = commissioningQuiet;
#else
          constexpr bool quiet = false;
#endif
          mayRead = lh_worker_resume(&state, &job, now, blocked, remoteOnly || quiet);
          uint8_t probeCursor = readCursor; // Recheck only, never consume a turn.
          mayRead &= planWorker({configs, states, readRetries, refreshRequested, now},
                                cursor, quiet, remoteOnly, identifySlot, scanPending, probeCursor, selected).resume;
        }
        bool ok = false;
        if (mayRead) {
          ok = accessPower(config, nullptr, observed, error, bleError);
          if (ok) {
            Serial.printf("Station %d: read OK, worker_attempt=%u, observed=%d\n",
                          config.id, retryRead ? 2U : 1U, observed);
          }
        }
        ReadOutcome outcome;
        {
          Lock lock;
#if defined(CONFIG_IDF_TARGET_ESP32C3)
          const bool defer = !remoteOnly;
#else
          constexpr bool defer = false;
#endif
          outcome = lh_worker_read_done(&states[selected], &retry, &job, millis(), mayRead, ok,
                                        observed, error, bleError,
                                        bleError == BLE_HS_HCI_ERR(BLE_ERR_CONN_ESTABLISHMENT),
                                        defer, mayRead && !retryRead && !ok ? esp_random() : 0);
        }
        if (outcome == ReadOutcome::Deferred) Serial.printf("Station %u: background BLE read deferred for RAM\n",config.id);
        else if (mayRead && !ok) logBleFailure(config.id, stationErrorName(error), bleError, retryRead ? 1U : 0U, config.addressType);
        if (outcome == ReadOutcome::Confirmed) Serial.printf("Station %d: command target confirmed, observed=%d\n", config.id, observed);
      } else {
        for (;;) {
          bool current;
          { Lock lock; current = states[selected].generation == generation; }
          if (current && job.recover) {
            refreshRetryAddress(config);
            Lock lock;
            current = states[selected].generation == generation;
          }
          if (current) {
            error = StationError::None;
            observed = -1;
            sent = accessPower(config, &target, observed, error, bleError);
            if (!sent) logBleFailure(config.id, stationErrorName(error), bleError, job.attempt, config.addressType);
          }
          const bool done = !current || lh_worker_write_done(config.bsid != 0, remoteOnly, target, sent, observed);
          const uint32_t random = !done && job.attempt + 1U < kCommandAttempts ? esp_random() : 0;
          bool confirmed = false;
          uint32_t delay;
          {
            Lock lock;
            delay = lh_worker_after_write(&states[selected], &job, millis(), random,
                                          bleError == BLE_HS_HCI_ERR(BLE_ERR_CONN_ESTABLISHMENT),
                                          sent, observed, error, bleError, done, &confirmed);
          }
          if (delay == UINT32_MAX) break; // Group retry is back in the queue.
          if (!delay) {
            Serial.printf("Station %d: %s, %s, observed=%d, confirmed=%s\n", config.id,
                          targetName(target), sent ? "sent" : stationErrorName(error), observed, confirmed ? "true" : "false");
            break;
          }
          vTaskDelay(pdMS_TO_TICKS(delay));
        }
      }
    }
#if defined(CONFIG_IDF_TARGET_ESP32C3)
    if (selected >= 0 || doScan) {
      bleStackFreeMin.store(uxTaskGetStackHighWaterMark(nullptr), std::memory_order_relaxed);
    }
#endif
    uint32_t waitMs;
    {
      Lock lock;
      bleActive = radioLink::active();
      waitMs = lh_worker_exit(remoteOnly, blePaused, bleActive, selected, &cursor);
    }
    if (!waitMs) {
      bleWorkerAvailable = false;
      vTaskDelete(nullptr);
    }
    vTaskDelay(pdMS_TO_TICKS(waitMs));
  }
}

#include "matter_config_io.h"
#include "rs_matter_adapter.h"
#include "matter_status.h"
#include "rs_commands.h"
#include "device_maintenance.h"
#include "rs_backup.h"
#include "matter_config_route.h"

void statusRoute() {
#if defined(CONFIG_IDF_TARGET_ESP32C3)
  server.beginStatus();
#endif
  matterStatusRoute();
#if defined(CONFIG_IDF_TARGET_ESP32C3)
  server.endStatus();
#endif
}


struct OtaFlashWriter {
  const esp_partition_t* target = nullptr;
  esp_ota_handle_t handle = 0;
  bool begin(uint32_t size) {
    const auto* slot = esp_ota_get_next_update_partition(nullptr);
    if (!slot || slot == esp_ota_get_running_partition() || size > slot->size ||
        esp_ota_begin(slot, OTA_WITH_SEQUENTIAL_WRITES, &handle) != ESP_OK) return false;
    target = slot;
    return true;
  }
  bool write(uint8_t* bytes, size_t count) { return esp_ota_write(handle, bytes, count) == ESP_OK; }
  void abort() { if (target) { esp_ota_abort(handle); target = nullptr; } }
  bool commit() {
    const auto* slot = target;
    target = nullptr;  // esp_ota_end consumes the handle even when verification fails.
    return slot && esp_ota_end(handle) == ESP_OK && esp_ota_set_boot_partition(slot) == ESP_OK;
  }
};

struct FirmwareOtaIO {
  mbedtls_sha256_context sha;
  OtaFlashWriter flash;
  bool hashing = false;
  bool begin(uint32_t size) {
    if (!flash.begin(size)) return false;
    mbedtls_sha256_init(&sha); hashing = true;
    if (LH_SHA_START(&sha, 0)) { abort(); return false; }
    return true;
  }
  bool write(uint8_t* bytes, size_t count) {
    return !LH_SHA_UPDATE(&sha, bytes, count) && flash.write(bytes, count);
  }
  bool finishHash(uint8_t* digest) {
    const bool ok = !LH_SHA_FINISH(&sha, digest);
    mbedtls_sha256_free(&sha); hashing = false;
    return ok;
  }
  void abort() {
    flash.abort();
    if (hashing) { mbedtls_sha256_free(&sha); hashing = false; }
  }
} otaIo;
OtaReceiver<FirmwareOtaIO> otaStream(otaIo);

void cancelOta(const char* error) {
  otaStream.abort();
  otaError = error;
  otaPrepared = otaUploading = otaCandidateReady = false;
  otaToken = otaOwner = "";
  blePaused = false;
}
OtaState otaState() {
  return {otaPrepared, otaUploading, otaSucceeded, otaCandidateReady};
}
bool sameOtaOwner() {
  const int index = sessionIndex();
  return index >= 0 && !sessions[index].bootstrap && otaPrepared &&
         equalSecret(sessions[index].token, otaOwner) &&
         equalSecret(server.header("X-OTA-Token"), otaToken) &&
         requestOriginMatches();
}
#include "rs_slot.h"
void acceptOtaBytes(uint8_t* bytes, size_t count) {
  if (!otaError.isEmpty()) return;
  const auto* partition = esp_ota_get_next_update_partition(nullptr);
  if (!partition) { cancelOta("OTA_UNAVAILABLE"); return; }
  const char* error = otaStream.feed(bytes, count, partition->size);
  if (error) cancelOta(error);
}
UploadAction uploadAction(UploadEvent event, bool owner = false) {
  if (event == UploadEvent::Start) {
    Lock lock;
    return lh_upload_event(otaState(), event, otaRequestAuthorized, otaStream.started, blePaused, bleActive, owner);
  }
  // Body callbacks use the admitted request without touching shared radio state.
  return lh_upload_event(otaState(), event, otaRequestAuthorized, otaStream.started, false, false, owner);
}
void beginOtaUpload() {
  otaRequestAuthorized = sameOtaOwner();
  const auto action = uploadAction(UploadEvent::Start);
  if (action == UploadAction::Ignore) return;
  if (action != UploadAction::Begin) { cancelOta("OTA_INVALID"); return; }
  otaSucceeded = otaCandidateReady = false;
  otaUploading = true; otaError = ""; otaStream.reset();
}
void finishOtaUpload() {
  if (uploadAction(UploadEvent::End) != UploadAction::Finish) return;
  const char* error = otaStream.finish();
  if (error) { cancelOta(error); return; }
  // Select the boot slot only after accepting the complete HTTP request.
  otaUploading = false; otaCandidateReady = true;
}
void abortOtaUpload() {
  if (uploadAction(UploadEvent::Abort) == UploadAction::Cancel) cancelOta("OTA_ABORTED");
  otaRequestAuthorized = false;
}
#if defined(CONFIG_IDF_TARGET_ESP32C3)
void rejectRawOta(int status, const char* error) {
  server.clearResponseHeaders();
  fail(status, error);
  server.client().stop();
}
void rawOtaUpload() {
  auto& raw = server.raw();
  switch (raw.status) {
    case RAW_START: {
      beginOtaUpload();
      if (!otaRequestAuthorized) { rejectRawOta(403, "LOGIN_REQUIRED"); break; }
      const auto* slot = esp_ota_get_next_update_partition(nullptr);
      const size_t size = server.requestBodySize();
      if (!lh_upload_raw_valid(server.header("Content-Type") == "application/octet-stream",
                               size, slot ? slot->size : 0, kOtaHeaderSize)) {
        cancelOta("OTA_INVALID"); rejectRawOta(400, "OTA_INVALID");
      }
      break;
    }
    case RAW_WRITE:
      if (uploadAction(UploadEvent::Data) == UploadAction::Feed) acceptOtaBytes(raw.buf, raw.currentSize);
      break;
    case RAW_END: finishOtaUpload(); break;
    case RAW_ABORTED: abortOtaUpload(); break;
  }
}
#endif
void otaUpload() {
  lh_rs_pump();
  if (server.receivingRawBody()) {
#if defined(CONFIG_IDF_TARGET_ESP32C3)
    rawOtaUpload();
#else
    server.client().stop();
#endif
    return;
  }
  auto& upload = server.upload();
  switch (upload.status) {
    case UPLOAD_FILE_START: beginOtaUpload(); break;
    case UPLOAD_FILE_WRITE:
      if (uploadAction(UploadEvent::Data) == UploadAction::Feed) acceptOtaBytes(upload.buf, upload.currentSize);
      break;
    case UPLOAD_FILE_END: finishOtaUpload(); break;
    case UPLOAD_FILE_ABORTED: abortOtaUpload(); break;
  }
}

#include "rs_maintenance.h"
void configureRemoteRoutes();
void configureMaintenanceRoutes() {
  server.on("/api/device", HTTP_POST, [] {
#ifndef LH_NATIVE_IDF
    if (!authenticated(true) || !sameOriginJson()) return;
#endif
    if (otaPrepared || blePaused || restartPending || portalRequested) { fail(409, "BLE_BUSY"); return; }
    if (localWifiMode) { Lock lock; if (occupied(false) || restartPending) { fail(409,"BLE_BUSY"); return; } }
    StaticJsonDocument<256> doc;
    if (!readBody(doc)) return;
    if (!doc["name"].is<const char*>() || !validDeviceName(doc["name"])) { fail(400, "DEVICE_NAME_INVALID"); return; }
    const char* name = doc["name"];
    if(doc["name"].as<JsonString>().size()!=strlen(name)){fail(400,"DEVICE_NAME_INVALID");return;}
    const bool saved = bundledSettings
      ? saveBridgeSettings(configs,nextHueId,roomName.c_str(),name,gpioButtons)
      : prefs.putString("dev_name",name)==strlen(name);
    if (!saved) { fail(500, "SAVE_FAILED"); return; }
    customDeviceName = hostname = apName = name;
    WiFi.setHostname(hostname.c_str());
    matterSetHostname(hostname);
    doc.clear(); doc["saved"] = true; doc["hostname"] = hostname; doc["setup_ssid"] = apName;
    doc["url"] = "http://" + hostname + ".local/";
    if (localWifiMode) { { Lock lock; blePaused = true; } doc["restarting"] = true; restartPending = true; restartAt = millis(); }
    sendJson(200, doc);
    if (localWifiMode) restartAt = millis();
    emitDeviceInfo();
  });
  server.on("/api/ota/slot", HTTP_GET, slotStatus);
  server.on("/api/ota/slot", HTTP_POST, switchSlot);
  server.on("/api/ota/prepare", HTTP_POST, [] {
#ifndef LH_NATIVE_IDF
    if (!authenticated(true) || !sameOriginJson()) return;
#endif
    if (!esp_ota_get_next_update_partition(nullptr)) { fail(409, "OTA_UNAVAILABLE"); return; }
    { Lock lock; if (otaPrepared || blePaused || occupied(false)) { fail(409, "BLE_BUSY"); return; }
      blePaused = true; otaPrepared = true; }
    const int owner=sessionIndex();
    if (owner<0) { cancelOta("LOGIN_REQUIRED"); fail(401,"LOGIN_REQUIRED"); return; }
    otaToken = randomHex(24); otaOwner = sessions[owner].token;
    if (otaToken.length()!=48 || otaOwner.length()!=48) { cancelOta("OUT_OF_MEMORY"); fail(503,"OUT_OF_MEMORY"); return; }
    otaPreparedAt = millis(); otaError = ""; otaSucceeded = false; otaRequestAuthorized = false;
    StaticJsonDocument<256> doc; doc["token"] = otaToken; doc["ready"] = !bleActive;
#if defined(CONFIG_IDF_TARGET_ESP32C3)
    doc["raw_upload"] = true;
#endif
    const auto* partition = esp_ota_get_next_update_partition(nullptr);
    doc["max_bytes"] = partition ? partition->size : 0;
    sendJson(202, doc);
  });
  server.on("/api/ota", HTTP_GET, [] {
#ifndef LH_NATIVE_IDF
    if (!authenticated(true)) return;
#endif
    StaticJsonDocument<192> doc; doc["prepared"] = otaPrepared;
    doc["ready"] = lh_ota_ready(otaState(), bleActive); doc["uploading"] = otaUploading;
    const auto* partition = esp_ota_get_next_update_partition(nullptr);
    doc["max_bytes"] = partition ? partition->size : 0;
    sendJson(200, doc);
  });
  server.on("/api/ota/cancel", HTTP_POST, [] {
#ifndef LH_NATIVE_IDF
    if (!authenticated(true) || !sameOriginJson()) return;
#endif
    if (!lh_ota_can_cancel(otaState())) { fail(409, "BLE_BUSY"); return; }
    cancelOta(""); StaticJsonDocument<32> doc; doc["cancelled"] = true; sendJson(200, doc);
  });
  server.on("/api/ota", HTTP_POST, [] {
    if (!authenticated(true)) { if (otaRequestAuthorized) cancelOta("LOGIN_REQUIRED"); otaRequestAuthorized = false; return; }
    if (!otaRequestAuthorized) { fail(403, "LOGIN_REQUIRED"); return; }
    const auto action = uploadAction(UploadEvent::Commit, sameOtaOwner());
    otaRequestAuthorized = false;
    if (action == UploadAction::Denied) { cancelOta("LOGIN_REQUIRED"); fail(403, "LOGIN_REQUIRED"); return; }
    if (action == UploadAction::Commit) {
      if (!otaIo.flash.commit()) { cancelOta("OTA_WRITE_FAILED"); fail(400, "OTA_WRITE_FAILED"); return; }
#if defined(CONFIG_IDF_TARGET_ESP32C3)
      logC3MemoryHeadroom("ota");
#endif
      otaStream.committed(); otaCandidateReady = false; otaSucceeded = true; otaToken = otaOwner = "";
      StaticJsonDocument<96> doc; doc["installed"] = true; doc["restarting"] = true;
      sendJson(200, doc); restartAt = millis(); restartPending = true;
    } else fail(400, otaError.length() ? otaError.c_str() : "OTA_INVALID");
  }, otaUpload);
}

#if defined(CONFIG_IDF_TARGET_ESP32C3)
struct DashboardTransfer {
  DashboardTransfer() { Lock lock; dashboardTransfer = true; }
  ~DashboardTransfer() { Lock lock; dashboardTransfer = false; }
  bool waitForBle() const {
    const uint32_t started = millis();
    for (;;) {
      { Lock lock; if (!bleActive) return true; }
      if (millis() - started >= 6000 || !server.client().connected()) return false;
      lh_rs_pump();
      delay(10);
    }
  }
};
#endif

bool saveWebAccount(const String& salt,const String& hash,bool enabled,
                    const String& username,const String& remembered) {
  StaticJsonDocument<512> doc;
  doc["salt"]=salt;doc["hash"]=hash;
  doc["username_enabled"]=enabled;doc["username"]=username;
  if (remembered.length()) doc["remembered_session_hash"]=remembered;
  String record;
  return makeJsonRecord(record,doc) && prefs.putString("web_auth",record)==record.length();
}
bool replaceWebSession(const String& salt,const String& hash,bool enabled,
                       const String& name,bool remember) {
  const String token=randomHex(24);
  const String digest=remember ? sessionHash(token) : String();
  if (token.length()!=48 || (remember && !digest.length()) || !saveWebAccount(salt,hash,enabled,name,digest))
    return false;
  webSalt=salt;webHash=hash;webUsernameEnabled=enabled;webUsername=name;
  rememberedSessionHash=digest;
  clearSessions();
  issueSession(false,token,remember);
  return true;
}

#ifdef LH_NATIVE_IDF
static bool authorizeRoute(uint8_t policy) {
  int index=-1;
  auto code=lh_api_credentials(policy,&index,[](void* context,uint8_t field) {
    auto& session=*static_cast<int*>(context);
    switch (field) {
      case 0: session=sessionIndex(); return session>=0;
      case 1: return session>=0 && sessions[session].bootstrap;
      case 2: return accessKey.length() && equalSecret(server.header("X-API-Key"),accessKey);
      case 3: return requestOriginMatches();
      case 4: return server.header("Content-Type").startsWith("application/json");
      default: return false;
    }
  });
  if (!code) return true;
  fail(code,code==428?"PASSWORD_REQUIRED":code==403?"ORIGIN_DENIED":
            code==415?"JSON_REQUIRED":"LOGIN_REQUIRED");
  return false;
}
#endif
void configureRoutes() {
#ifdef LH_NATIVE_IDF
  server.dashboardRoutes(authorizeRoute);
#endif
  configureMaintenanceRoutes();
  configureRsMaintenanceRoutes();
  configureBackupRoutes();
  configureRemoteRoutes();
  server.on("/", HTTP_GET, [] {
    // This asset contains only the static UI. Session and device data use the API.
    if (server.header("If-None-Match") == WEB_UI_ETAG) {
      server.sendHeader("Cache-Control", "private, no-cache");
      server.sendHeader("ETag", WEB_UI_ETAG);
      // A 304 has no body. If present, Content-Length describes the cached 200.
      server.setContentLength(sizeof(WEB_UI_GZIP));
      server.send(304, "text/html; charset=utf-8", "");
      return;
    }
#if defined(CONFIG_IDF_TARGET_ESP32C3)
    // Let an in-flight BLE job finish before streaming the full dashboard.
    const DashboardTransfer transfer;
    if (!transfer.waitForBle()) {
      server.sendHeader("Retry-After","2");
      fail(503,"BLE_BUSY"); return;
    }
    const HttpDmaSample dma;
#endif
    server.sendHeader("Cache-Control", "private, no-cache");
    server.sendHeader("ETag", WEB_UI_ETAG);
    server.sendHeader("X-Content-Type-Options", "nosniff");
    server.sendHeader("X-Frame-Options", "DENY");
    server.sendHeader("Content-Encoding", "gzip");
    const uint32_t started = millis();
    Serial.printf("Web UI begin: bytes=%u, free_8bit=%u, largest_8bit=%u\n",
                  unsigned(sizeof(WEB_UI_GZIP)), matterDataFree(), matterDataLargest());
    server.beginDashboard(usingLocalWifi());
    server.setContentLength(sizeof(WEB_UI_GZIP));
    server.send(200, "text/html; charset=utf-8", "");
#if defined(CONFIG_IDF_TARGET_ESP32C3)
    const size_t sent = server.writeBytes(WEB_UI_GZIP, sizeof(WEB_UI_GZIP), true);
    dma.report(HttpDmaRoute::Dashboard,sizeof(WEB_UI_GZIP),sent == sizeof(WEB_UI_GZIP));
#else
    const size_t sent = server.writeBytes(WEB_UI_GZIP, sizeof(WEB_UI_GZIP));
#endif
    Serial.printf("Web UI end: sent=%u/%u, complete=%s, handler_ms=%u, free_8bit=%u, largest_8bit=%u\n",
                  unsigned(sent), unsigned(sizeof(WEB_UI_GZIP)), sent == sizeof(WEB_UI_GZIP) ? "true" : "false",
                  unsigned(millis() - started), matterDataFree(), matterDataLargest());
  });
  // Public capability only: no account name, key, hash or salt is returned.
  server.on("/api/login", HTTP_GET, [] {
    StaticJsonDocument<JSON_OBJECT_SIZE(3)> doc;
    doc["username_enabled"] = webHash.length() && webUsernameEnabled;
    doc["password_set"] = webHash.length() != 0;
    doc["version"] = LH_FIRMWARE_VERSION;
    sendJson(200,doc);
  });
  server.on("/api/network", HTTP_POST, [] {
#ifndef LH_NATIVE_IDF
    if (!authenticated(true) || !sameOriginJson()) return;
#endif
    StaticJsonDocument<128> doc;
    if (!readBody(doc)) return;
    uint16_t plan;
    {
      Lock lock;
#ifdef LH_NATIVE_IDF
      plan=lh_network_change(true,doc["mode"]=="home",localWifiMode,occupied(false),
                             otaPrepared,blePaused,restartPending,portalRequested);
#else
      plan=!doc["mode"].is<const char*>() || strcmp(doc["mode"],"home") ? 400 :
           !localWifiMode ? 200 : occupied(false) || otaPrepared || blePaused || restartPending ? 409 : 202;
#endif
      if (plan==202) {
        if (!saveNetworkMode(prefs,NetworkMode::Home)) plan=500;
        else {blePaused=true;restartPending=true;restartAt=millis();}
      }
    }
    if (plan==400) {fail(400,"NETWORK_MODE_INVALID");return;}
    if (plan==200) {doc.clear();doc["saved"]=true;doc["restarting"]=false;sendJson(200,doc);return;}
    if (plan!=202) {fail(plan,plan==409?"BLE_BUSY":"SAVE_FAILED");return;}
    doc.clear(); doc["saved"] = true; doc["restarting"] = true; sendJson(200,doc);
    restartAt = millis();
  });
  server.on("/api/username", HTTP_POST, [] {
#ifndef LH_NATIVE_IDF
    if (!authenticated(true) || !sameOriginJson()) return;
#endif
    StaticJsonDocument<512> doc;
    if (!readBody(doc)) return;
    bool enabled=false, remember=false;
    const char* name="";
    const int session=sessionIndex();
    const auto error=accountOptions(doc.as<JsonVariantConst>(),session>=0 && sessions[session].remembered,
                                    enabled,name,remember);
    if (error) { fail(400,error==1 ? "USERNAME_INVALID" : "JSON_INVALID"); return; }
    if (!replaceWebSession(webSalt,webHash,enabled,String(name),remember)) { fail(500,"SAVE_FAILED"); return; }
    doc.clear(); doc["saved"] = true; sendJson(200,doc);
  });
  server.on("/api/key", HTTP_POST, [] {
#ifndef LH_NATIVE_IDF
    if (!authenticated(true) || !sameOriginJson()) return;
#endif
    StaticJsonDocument<128> doc;
    if (!readBody(doc)) return;
    if (!doc["confirm"].is<bool>() || !doc["confirm"].as<bool>()) { fail(400,"KEY_CONFIRM_REQUIRED"); return; }
    if (localWifiMode) {
      Lock lock;
      if (occupied(false) || otaPrepared || blePaused || restartPending) { fail(409,"BLE_BUSY"); return; }
    }
    const String next = randomHex(12);
    if (next.length() != 24 || prefs.putString("access_key",next) != next.length()) { fail(500,"SAVE_FAILED"); return; }
    accessKey = next;
    doc.clear(); doc["api_key"] = accessKey;
    if (localWifiMode) {
      { Lock lock; blePaused = true; }
      doc["restarting"] = true; restartPending = true; restartAt = millis();
    }
    sendJson(200,doc);
    if (localWifiMode) restartAt = millis();
  });
  server.on("/api/login", HTTP_POST, [] {
#ifndef LH_NATIVE_IDF
    if (!sameOriginJson()) return;
#endif
    StaticJsonDocument<512> doc;
    if (!readBody(doc)) return;
#ifdef LH_NATIVE_IDF
    const bool bootstrap = !webHash.length();
    auto status = lh_web_login(&loginLimit,millis(),bootstrap,webUsernameEnabled,&doc,
      [](void* context,uint8_t op) {
        auto& body=*static_cast<StaticJsonDocument<512>*>(context);
        if (op==0) return body["username"].is<const char*>() && equalSecret(body["username"].as<String>(),webUsername);
        if (!body["password"].is<const char*>()) return false;
        const auto password=body["password"].as<String>();
        return password.length()<=128 && (op==1 ? equalSecret(password,accessKey) :
                                           equalSecret(passwordHash(password,webSalt),webHash));
      }, []()->uint32_t { return millis(); });
    if (status!=200) { fail(status,status==429?"LOGIN_THROTTLED":"LOGIN_FAILED"); return; }
#else
    if (lh_login_blocked(&loginLimit,millis())) { fail(429, "LOGIN_THROTTLED"); return; }
    const String password = doc["password"].as<String>();
    const bool bootstrap = !webHash.length();
    const bool usernameValid = bootstrap || !webUsernameEnabled ||
      (doc["username"].is<const char*>() && equalSecret(doc["username"].as<String>(),webUsername));
    const bool valid = usernameValid && doc["password"].is<const char*>() && password.length() <= 128 &&
      (bootstrap ? equalSecret(password, accessKey) : equalSecret(passwordHash(password, webSalt), webHash));
    lh_login_result(&loginLimit,valid,millis());
    if (!valid) {
      fail(401, "LOGIN_FAILED"); return;
    }
#endif
    const String token=randomHex(24);
    if (token.length()!=48) { fail(503,"OUT_OF_MEMORY"); return; }
    issueSession(bootstrap,token);
    doc.clear(); doc["password_required"] = bootstrap; sendJson(200, doc);
  });
  server.on("/api/buttons", HTTP_GET, [] {
#ifndef LH_NATIVE_IDF
    if (!authenticated(true)) return;
#endif
    StaticJsonDocument<1024> doc;
    auto wakePins = doc.createNestedArray("wake_pins");
    for (int pin = 0; pin <= 48; ++pin) if (remoteWakePin(pin)) wakePins.add(pin);
    auto pins=doc.createNestedArray("pins");
    for (int pin=0;pin<=48;++pin) if (buttonPinAllowed(pin)) pins.add(pin);
    auto buttons=doc.createNestedArray("buttons");
    writeButtonBindings(buttons,gpioButtons);
    sendJson(200,doc);
  });
  server.on("/api/buttons", HTTP_POST, [] {
#ifndef LH_NATIVE_IDF
    if (!authenticated(true) || !sameOriginJson()) return;
#endif
    StaticJsonDocument<512> doc;
    if (!readBody(doc)) return;
    ButtonBinding proposed[2];
    if (!parseButtons(doc["buttons"],proposed)) { fail(400,"BUTTON_CONFIG_INVALID");return; }
    if (otaPrepared || restartPending || portalRequested) { fail(409,"BLE_BUSY");return; }
    // Persist only canonical fields so accepted extra JSON cannot outgrow the
    // bounded boot parser or alter the saved format.
    bool saved;
    if (bundledSettings) saved=saveBridgeSettings(configs,nextHueId,roomName.c_str(),customDeviceName.c_str(),proposed);
    else {
      doc.clear();writeButtonBindings(doc.to<JsonArray>(),proposed);
      String record;
      saved=makeJsonRecord(record,doc) && prefs.putString("gpio_buttons",record)==record.length();
    }
    if (!saved) { fail(500,"SAVE_FAILED");return; }
    for (auto& old:gpioButtons) if(old.pin>=0) pinMode(old.pin,INPUT);
    for(unsigned i=0;i<2;++i) gpioButtons[i]=proposed[i];
    applyButtonPins();doc.clear();doc["saved"]=true;sendJson(200,doc);
  });
  server.on("/api/account", HTTP_GET, [] {
#ifndef LH_NATIVE_IDF
    if (!authenticated(true, true)) return;
#endif
    StaticJsonDocument<512> doc;
    doc["alexa_protocol"] = "matter"; doc["matter_ready"] = matterReady.load() && bleWorkerAvailable.load();
    doc["password_required"] = !webHash.length();
    doc["setup_ssid"] = apName; doc["hostname"] = hostname;
    doc["device_name"] = customDeviceName;
    doc["username_enabled"] = webUsernameEnabled;
    doc["username"] = webUsername;
    const int session=sessionIndex();
    doc["remember_session"] = session>=0 && sessions[session].remembered;
    doc["boot_id"] = webBootId;
    doc["network_mode"] = usingLocalWifi() ? "local" : "home";
    if (webHash.length()) {
      doc["api_key"] = accessKey;
      doc["room_name"] = roomName;
    }
    sendJson(200, doc);
  });
  server.on("/api/password", HTTP_POST, [] {
#ifndef LH_NATIVE_IDF
    if (!authenticated(true, true) || !sameOriginJson()) return;
#endif
    StaticJsonDocument<768> doc;
    if (!readBody(doc)) return;
    if (!doc["password"].is<const char*>()) { fail(400, "PASSWORD_LENGTH"); return; }
    const String password = doc["password"];
    if (password.length() < 8 || password.length() > 128) { fail(400, "PASSWORD_LENGTH"); return; }
    if (equalSecret(password, accessKey)) { fail(400, "PASSWORD_MUST_DIFFER"); return; }
    const String salt = randomHex(16), hash = passwordHash(password, salt);
    if (hash.length() != 64) { fail(500, "PASSWORD_HASH_FAILED"); return; }
    const int session=sessionIndex();
    const bool remember=session>=0 && sessions[session].remembered;
    if (!replaceWebSession(salt,hash,webUsernameEnabled,webUsername,remember)) { fail(500,"SAVE_FAILED"); return; }
    doc.clear(); doc["saved"] = true; sendJson(200, doc);
  });
  server.on("/api/logout", HTTP_POST, [] {
#ifndef LH_NATIVE_IDF
    if (!authenticated(true, true) || !sameOriginJson()) return;
#endif
    const int index=sessionIndex();
    if (index>=0 && sessions[index].remembered) {
      if (!saveWebAccount(webSalt,webHash,webUsernameEnabled,webUsername,"")) { fail(500,"SAVE_FAILED"); return; }
      rememberedSessionHash="";
    }
    if (index>=0) clearSessions(index);
    server.sendHeader("Set-Cookie", "LHSESSION=; Path=/; HttpOnly; SameSite=Strict; Max-Age=0");
    StaticJsonDocument<64> doc; doc["logged_out"] = true; sendJson(200, doc);
  });
  server.on("/api/refresh", HTTP_POST, refreshRoute);
  server.on("/api/status", HTTP_GET, statusRoute);
  server.on("/api/power", HTTP_POST, powerRoute);
  server.on("/api/scan", HTTP_POST, scanRoute);
  server.on("/api/config", HTTP_POST, [] {
    matterSaveConfiguration();
  });
  server.on("/api/wifi", HTTP_POST, [] {
#ifndef LH_NATIVE_IDF
    if (!mutationAllowed()) return;
#endif
    uint16_t plan;
    {
      Lock lock;
#ifdef LH_NATIVE_IDF
      plan=lh_network_change(false,true,localWifiMode,occupied(false),otaPrepared,blePaused,
                             restartPending,portalRequested);
#else
      plan=occupied(false) || otaPrepared || restartPending || portalRequested ? 409 : 202;
#endif
      if (plan==202) {
        if (!requestWifiSetup(prefs)) plan=500;
        else {blePaused=true;portalRequested=true;}
      }
    }
    if (plan!=202) {fail(plan,plan==409?"BLE_BUSY":"SAVE_FAILED");return;}
    StaticJsonDocument<96> doc; doc["setup_ssid"] = apName; doc["accepted"] = true;
    sendJson(202, doc);
  });
  server.on("/api/matter", HTTP_GET, [] {
#ifndef LH_NATIVE_IDF
    if (!authenticated(true)) return;
#endif
    StaticJsonDocument<1024> doc; matterPrivateInfo(doc, true); sendJson(200, doc);
  });
  server.on("/api/matter/commissioning", HTTP_POST, [] {
#ifndef LH_NATIVE_IDF
    if (!authenticated(true) || !sameOriginJson()) return;
#endif
    StaticJsonDocument<64> request;
    if (!readBody(request)) return;
    if (!request.is<JsonObject>() || request.size()) { fail(400, "JSON_INVALID"); return; }
    if (!matterOpenCommissioning()) { fail(409, "MATTER_NOT_READY"); return; }
    radioAccepted();
  });
  server.onNotFound([] {
#ifndef LH_NATIVE_IDF
    const String& uri = server.uri();
    if(uri=="/api/room"||uri=="/api/maintenance"||uri=="/api/configuration-backup"){
      if(authenticated(true))fail(404,"NOT_FOUND");
      return;
    }
    if (uri == "/api/status" || uri == "/api/power" || uri == "/api/config" ||
        uri == "/api/scan" || uri == "/api/wifi" || uri == "/api/refresh" ||
        uri == "/api/buttons" || uri == "/api/network" || uri == "/api/key" || uri == "/api/username" || uri == "/api/login" || uri == "/api/logout" || uri == "/api/password" || uri == "/api/account" ||
        uri == "/api/device" || uri == "/api/ota" || uri == "/api/ota/slot" || uri == "/api/ota/prepare" || uri == "/api/ota/cancel" ||
        uri == "/api/matter" || uri == "/api/matter/commissioning") {
      if (authenticated()) fail(404, "NOT_FOUND");
      return;
    }
#endif
    fail(404, "NOT_FOUND");
  });
}

bool persistWifiCredentials() {
  wifi_config_t config{};
#ifdef LH_NATIVE_IDF
  bool ok=lh_network_persist(WiFi.status()==WL_CONNECTED,&config,[](void* p,uint8_t op){
    auto* cfg=static_cast<wifi_config_t*>(p);
    if (!op) return esp_wifi_get_config(WIFI_IF_STA,cfg)==ESP_OK;
    auto err=op==1?esp_wifi_set_storage(WIFI_STORAGE_FLASH):esp_wifi_set_config(WIFI_IF_STA,cfg);
    if (err!=ESP_OK) Serial.println("WIFI_SAVE_FAILED");
    return err==ESP_OK;
  });
  mbedtls_platform_zeroize(&config,sizeof(config));
  return ok;
#else
  if (WiFi.status() != WL_CONNECTED || esp_wifi_get_config(WIFI_IF_STA, &config) != ESP_OK) return false;
  const esp_err_t storage = esp_wifi_set_storage(WIFI_STORAGE_FLASH);
  const esp_err_t saved = storage == ESP_OK ? esp_wifi_set_config(WIFI_IF_STA, &config) : storage;
  if (saved != ESP_OK) Serial.println("WIFI_SAVE_FAILED");
  memset(&config, 0, sizeof(config));
  return saved == ESP_OK;
#endif
}

void emitDeviceInfo() {
  const bool connected=WiFi.status()==WL_CONNECTED;
  const bool available=localWifiMode ? localApReady : connected;
  char url[24]{};
  if(available) {
    const auto addr=bridgeAddress();
    snprintf(url,sizeof(url),"http://%u.%u.%u.%u/",addr[0],addr[1],addr[2],addr[3]);
  }
  const SerialDevice data{accessKey.c_str(),apName.c_str(),available ? url : nullptr,
                          connected,webHash.length()!=0,localWifiMode};
  sendSerialJson(1,&data);
}

void emitWifiInfo() {
  wifi_config_t config{};
  const esp_err_t code = esp_wifi_get_config(WIFI_IF_AP,&config);
  const bool keyMatches = code == ESP_OK && accessKey.length() == 24 &&
    memcmp(config.ap.password,accessKey.c_str(),24) == 0 && config.ap.password[24] == 0;
  const bool nameMatches = code == ESP_OK && config.ap.ssid_len == apName.length() &&
    memcmp(config.ap.ssid,apName.c_str(),apName.length()) == 0;
  const SerialWifi data{static_cast<uint32_t>(WiFi.getMode()),code,
    code==ESP_OK ? int(config.ap.authmode) : -1,
    code==ESP_OK ? int(config.ap.pairwise_cipher) : -1,
    code==ESP_OK ? uint32_t(config.ap.channel) : 0u,uint32_t(WiFi.softAPgetStationNum()),
    wifiApJoins.load(),wifiApLeaves.load(),wifiApReason.load(),
    uint32_t(matterDataFree()),uint32_t(matterDataLargest()),wifiSetupBoot,keyMatches,nameMatches,
    code==ESP_OK && config.ap.pmf_cfg.required};
  memset(&config,0,sizeof(config));
  sendSerialJson(2,&data);
}
void processSerial() {
  static SerialLine line{};
  while(Serial.available()) {
    const int c=Serial.read();
    if(c<0)break;
    switch(lh_serial_byte(&line,uint8_t(c))) {
      case 1: emitDeviceInfo();break;
      case 2: emitWifiInfo();break;
      case 3: emitMatterInfo();break;
      case 4:
        prefs.remove("web_auth"); webSalt = ""; webHash = ""; rememberedSessionHash = "";
        webUsernameEnabled = false; webUsername = "";
        clearSessions();
        Serial.println("LH_PASSWORD_RESET");break;
    }
  }
}

bool loadStations() {
  stateMutex = xSemaphoreCreateMutex();
  if (!stateMutex) { Serial.println("Could not allocate state mutex"); while (true) delay(1000); }
  String saved = prefs.getString("stations", "");
  bool validSavedConfig = !saved.length() && !prefs.isKey("stations");
  if (saved.length()) {
    DynamicJsonDocument doc(kStationJsonCapacity + (bundledSettings ? 384 : 0));
    std::unique_ptr<StationConfig[]> restored(new (std::nothrow) StationConfig[kStations]);
    if (!restored || !doc.capacity()) return false;
    std::string error;
    if (!deserializeJson(doc, saved.begin(), saved.length())) {
      const bool legacy = doc.is<JsonArray>();
      uint32_t counter = legacy ? 6 : doc["next_id"].as<uint32_t>();
      if (parseStationList(legacy ? doc.as<JsonVariantConst>() : doc["stations"].as<JsonVariantConst>(),
                           restored.get(), nullptr, counter, true, legacy, error)) {
        for (unsigned i = 0; i < kStations; ++i) configs[i] = restored[i];
        nextHueId = counter;
        validSavedConfig = true;
      } else Serial.println("Saved station configuration is invalid; please assign the stations again.");
    }
  }
  return validSavedConfig;
}

#include "rs_remote.h"

void startServices() {
  WiFi.setAutoReconnect(!usingLocalWifi());
  persistWifiCredentials();
  // Arduino ESP32 2.0.17 / IDF 4.4 requires modem sleep for Wi-Fi/BLE
  // coexistence. WIFI_PS_NONE aborts in coex_enable() when NimBLE starts.
  // Use the driver API: WiFi.setSleep() also returns false when unchanged.
  const esp_err_t powerSaveResult = esp_wifi_set_ps(WIFI_PS_MIN_MODEM);
  if (powerSaveResult != ESP_OK) {
    Serial.printf("Wi-Fi modem sleep failed: %s; BLE will not start.\n",
                  esp_err_to_name(powerSaveResult));
  }
  if (powerSaveResult == ESP_OK) Serial.println("Wi-Fi ready; modem sleep policy enabled for Wi-Fi/BLE coexistence.");
  const bool validSavedConfig = loadStations();
  struct Services {
    bool validConfig, coexReady;
    bool reserveWorker() {
      if (!coexReady) { bleStartupError = "WIFI_SLEEP_FAILED"; return false; }
#if defined(CONFIG_IDF_TARGET_ESP32C3)
      constexpr unsigned stackBytes = 7 * 1024;
#else
      constexpr unsigned stackBytes = 8 * 1024;
#endif
      const bool ok = xTaskCreatePinnedToCore(bleWorker,"lighthouse-ble",stackBytes,nullptr,1,nullptr,0) == pdPASS;
      Serial.printf("BLE worker reservation: ok=%s, stack_bytes=%u, free=%u, largest=%u\n",
        ok ? "true" : "false",stackBytes,ESP.getFreeHeap(),ESP.getMaxAllocHeap());
      return ok;
    }
    void startWeb() { configureRoutes(); server.begin(); matterServicesReady = true; }
    bool startMatter() {
      if (!validConfig) { matterError = "SAVED_CONFIG_INVALID"; return false; }
      if (localWifiMode) return matterLocalBegin();
      if (!matterBeginResources()) return false;
      if (!matterBridgeBegin()) { matterEndResources(); return false; }
      const uint32_t started = millis();
      while (matterInitializing.load()) {
        // Avoid allocating page/TCP output buffers in the short model-build
        // peak. A slow/stalled CHIP task still exposes HTTP recovery.
        if (startupHttpDue(millis(),started)) server.handleClient();
        processSerial(); delay(2);
      }
      return matterReady.load();
    }
    bool startBle() {
      Serial.println("Initializing BLE ...");
      return bridgeBle::init("Lighthouse Bridge");
    }
    void failed(const char* code) {
      if (strcmp(bleStartupError.load(),"BLE_STARTING") == 0)
        bleStartupError = strcmp(code,"MATTER_START_FAILED") == 0 ? matterError.load() : code;
      Serial.printf("BLE startup failed: error=%s, free=%u, largest=%u; HTTP recovery remains available.\n",
        bleStartupError.load(),ESP.getFreeHeap(),ESP.getMaxAllocHeap());
    }
    void releaseWorker() { bleStartupError = ""; bleWorkerAvailable = true; Serial.println("BLE worker released (read-only startup)."); }
  } services{validSavedConfig,powerSaveResult == ESP_OK};
  startMatterServices(services);
  alexaReady = matterReady.load() && bleWorkerAvailable.load();
  matterSetHostname(hostname);
  Serial.printf("Web interface: http://%s/ or http://%s.local/\n", bridgeAddress().toString().c_str(), hostname.c_str());
  servicesStarted = true;
  Serial.println(bleWorkerAvailable.load() ? "Lighthouse Bridge ready." : "HTTP recovery ready; Bluetooth unavailable.");
  Serial.printf("Memory ready: free_8bit=%u, largest_8bit=%u, minimum_8bit=%u, status_entry_bytes=%u\n",
    matterDataFree(),matterDataLargest(),heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
    static_cast<unsigned>(sizeof(StatusStation)));
  emitDeviceInfo();
}

#include "rs_setup.h"

void setup() {
  Serial.begin(115200);
  FactoryResetStorage resetStorage;
  if(!applyFactoryResetAtBoot(resetStorage)){
    Serial.println("FACTORY_RESET_STORAGE_FAILED");while(true)delay(1000);
  }
  if (!lh_rs_init_diagnostics()) Serial.println("RS_DIAGNOSTICS_INIT_FAILED");
  pinMode(LH_BOOT_PIN, INPUT_PULLUP);
  prefs.begin("lhbridge", false);
  bundledSettings=loadBundledSettings();
  if (!bundledSettings) {
    roomName=prefs.getString("room_name","");
    if(roomName.length()&&!validRoomName(roomName.c_str()))roomName="";
    customDeviceName=prefs.getString("dev_name","");
    String savedButtons=prefs.getString("gpio_buttons","");
    if (savedButtons.length()) {
      StaticJsonDocument<384> doc;ButtonBinding restored[2];
      if (!deserializeJson(doc,savedButtons.begin(),savedButtons.length()) && parseButtons(doc.as<JsonVariantConst>(),restored))
        for(unsigned i=0;i<2;++i) gpioButtons[i]=restored[i];
      else Serial.println("GPIO_BUTTON_CONFIG_INVALID: buttons disabled.");
    }
  }
  applyButtonPins();
  if (prefs.getBool("remote_mode", false)) runRemoteMode();
  delay(500);
  WiFi.setSleep(WIFI_PS_MIN_MODEM);
  WiFi.persistent(true);
  localWifiMode = storedNetworkMode(prefs.getString("wifi_mode","home").c_str()) == NetworkMode::Local;
  if (!consumeWifiSetup(prefs,wifiSetupBoot)) Serial.println("WIFI_SETUP_FLAG_SAVE_FAILED");
  WiFi.onEvent([](arduino_event_id_t event,arduino_event_info_t info) {
    // Event context stores numbers only. All logging stays on the main loop.
    unsigned kind = 0;
    if (event == ARDUINO_EVENT_WIFI_AP_START) kind = 1;
    if (event == ARDUINO_EVENT_WIFI_AP_STOP) kind = 2;
    if (event == ARDUINO_EVENT_WIFI_AP_STACONNECTED) { kind = 3; wifiApJoins.fetch_add(1); }
    if (event == ARDUINO_EVENT_WIFI_AP_STADISCONNECTED) {
      kind = 4; wifiApLeaves.fetch_add(1); wifiApReason = info.wifi_ap_stadisconnected.reason;
    }
    if (kind) wifiApEvent.store(kind);
  });
  const auto networkStart = lh_network_start(localWifiMode,wifiSetupBoot);
  WiFi.mode(networkStart == NetworkStart::Home ? WIFI_STA : WIFI_AP);
  if (networkStart == NetworkStart::Home) WiFi.enableIPv6();
  accessKey = prefs.getString("access_key", "");
  if (accessKey.length() != 24) {
    accessKey = randomHex(12);
    if (prefs.putString("access_key", accessKey) != accessKey.length()) {
      Serial.println("NVS_KEY_SAVE_FAILED"); while (true) delay(1000);
    }
  }
  webBootId=randomHex(8);
  String authentication = prefs.getString("web_auth", "");
  if (authentication.length()) {
    StaticJsonDocument<512> doc;
    if (!deserializeJson(doc, authentication.begin(),authentication.length())) {
      webSalt = doc["salt"].as<String>(); webHash = doc["hash"].as<String>();
      webUsernameEnabled = doc["username_enabled"].as<bool>();
      webUsername = storedWebUsername(doc.as<JsonVariantConst>());
      rememberedSessionHash=doc["remembered_session_hash"].as<String>();
      const auto auth=lh_auth_record(webSalt.length(),webHash.length(),rememberedSessionHash.length());
      if(auth<2)rememberedSessionHash="";
      if(!auth){webSalt="";webHash="";}
    }
  }
  // NetworkInterface::macAddress can return zeros before its netif exists.
  // Derive the same STA suffix independently of asynchronous Wi-Fi startup.
  uint8_t stationMac[6]{};
  if (esp_read_mac(stationMac, ESP_MAC_WIFI_STA) != ESP_OK) {
    Serial.println("DEVICE_MAC_READ_FAILED");
    restartBridge();
    return;
  }
  RsNames names{};
  if(!lh_device_names(customDeviceName.c_str(),stationMac,&names)) customDeviceName="";
  apName=names.ap;
  hostname=names.host;
  WiFi.setHostname(hostname.c_str());
  Serial.printf("\nLH-Bridge %s\n", LH_FIRMWARE_VERSION);
  Serial.print("Setup Wi-Fi / API key: ");Serial.println(accessKey);
  Serial.println("Web login: first use the key, then your own password; username is optional.");
  emitDeviceInfo();
  setupWifi::begin(networkStart);
}

extern "C" bool lh_setup_hold(uint32_t*,bool,uint32_t);
void loop() {
#ifdef LH_NATIVE_IDF
  WiFi.poll();
#endif
  processSerial();
  const unsigned apEvent = wifiApEvent.exchange(0);
  if (apEvent) {
    Serial.printf("Wi-Fi AP event: kind=%u, joins=%u, leaves=%u, last_reason=%u\n",
      apEvent,wifiApJoins.load(),wifiApLeaves.load(),wifiApReason.load());
  }
  if (restartPending && maintenanceRestartReady(millis(),restartAt,maintenanceWaitIdle,bleActive)) restartBridge();
  if (otaPrepared && lh_ota_expired(otaState(), millis(), otaPreparedAt)) cancelOta("OTA_ABORTED");
  if (!servicesStarted) {
    setupWifi::poll();
    delay(2); return;
  }
  server.handleClient();
  matterBridgeLoop();
  alexaReady = matterReady.load() && bleWorkerAvailable.load();
  for (unsigned i=0;i<2;++i) {
    const auto& binding=gpioButtons[i];
    if (binding.pin>=0 && gpioDebounce[i].poll(digitalRead(binding.pin)!=LOW,millis())) {
      const bool accepted=queueTarget(-1,binding.action==ButtonAction::AllOn?Target::On:Target::Sleep,
                                     binding.action==ButtonAction::AllOff);
      Serial.printf("GPIO button: index=%u, accepted=%s\n",i+1,accepted?"true":"false");
    }
  }
  static uint32_t pressedAt = 0;
  if (lh_setup_hold(&pressedAt,digitalRead(LH_BOOT_PIN)==LOW,millis())) {
    Lock lock;
    if (!otaPrepared && !occupied() && !portalRequested && !restartPending) {
      if (requestWifiSetup(prefs)) { blePaused = true; portalRequested = true; }
      else Serial.println("WIFI_SETUP_FLAG_SAVE_FAILED");
    }
  }
  if (portalRequested && !bleActive) {
    portalRequested = false;
    // Reboot frees the initialized radio/protocol heaps before opening setup.
    restartAt = millis(); restartPending = true;
  }
  delay(2);
}
