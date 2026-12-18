#include "WebServer.h"
#define CONFIG_IDF_TARGET_ESP32C3 1
#include "matter_http.h"
#undef CONFIG_IDF_TARGET_ESP32C3
#include "config_stream.h"
#include <cassert>
#include <cstring>
#include <vector>
#include <cstdio>
using namespace bridge;
uint32_t clockMs = 0;
int peer = -1;
bool drain = true;
unsigned pausesBeforeDrain = 20;
unsigned pausesBeforeHeapRecovery = 0;
size_t largestDmaBlock = 4096;
char received[40000]; size_t receivedSize = 0;
uint32_t millis() { return clockMs; }
size_t heap_caps_get_largest_free_block(uint32_t caps) {
  assert(caps == (MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA));
  return largestDmaBlock;
}
unsigned polls = 0;
extern "C" int lh_rs_pump() { ++polls; return 0; }
void delay(unsigned ms) {
  clockMs += ms;
  if (pausesBeforeHeapRecovery && --pausesBeforeHeapRecovery == 0) largestDmaBlock = 4096;
  if (pausesBeforeDrain) { --pausesBeforeDrain; return; }
  if (!drain || peer < 0) return;
  int count;
  while ((count = recv(peer,received+receivedSize,sizeof(received)-receivedSize,MSG_DONTWAIT)) > 0)
    receivedSize += size_t(count);
}
struct Server : MatterWebServer {
  RequestArgument args[1];
  Server() : MatterWebServer(80) { _currentArgs = args; _currentArgCount = 1; }
  void socket(int descriptor) { _currentClient.descriptor = descriptor; }
  int socket() { return _currentClient.fd(); }
  size_t header(const char* text) { return _currentClientWrite(text,std::strlen(text)); }
};
struct Sink {
  std::string data; bool fail = false;
  size_t write(const uint8_t* bytes,size_t size) {
    if (fail) return 0;
    data.append(reinterpret_cast<const char*>(bytes),size); return size;
  }
};
void statusPollingChecks() {
  int sockets[2];
  assert(!socketpair(AF_UNIX,SOCK_STREAM,0,sockets));
  Server server;
  server.socket(sockets[0]);
  clockMs = UINT32_MAX-15;
  server.beginStatus();
  assert(polls == 1 && server.header("h") == 1 && polls == 1);
  const uint8_t value = 1;
  for (unsigned i = 0; i < 16; ++i) {
    assert(server.writeBytes(&value,1,true) == 1);
    assert(polls == 1+i/2);
    clockMs += 12;
  }
  largestDmaBlock = 1024;
  pausesBeforeHeapRecovery = 3;
  assert(server.writeBytes(&value,1,true) == 1);
  assert(polls == 12); // One due poll plus all three DMA retry pauses.
  server.endStatus();
  server.beginStatus();
  server.endStatus(); // Early return before writing a response.
  assert(server.header("h") == 1 && polls == 14);
  close(sockets[0]); close(sockets[1]);
  pausesBeforeDrain = 20;
}
void transportChecks() {
  struct SlowTransport {
    uint32_t time = 0;
    uint32_t now() { return time; }
    void pause() { time += 100; }
    int tryWrite(const uint8_t*,size_t) { return 1; }
  } slow;
  uint8_t slowPayload[200]{};
  assert(writeSocketBody(slow,slowPayload,sizeof(slowPayload),0) == 80 && slow.time == 8000);
  bridge::WriteFailure failure{};
  struct Pause {
    uint32_t time=0;
    int result=1;
    uint32_t now() { return time; }
    void pause() { time+=100; }
    int tryWrite(const uint8_t*,size_t) { return time<3000 ? -1 : result; }
  } paused;
  assert(writeSocketBody(paused,slowPayload,1,0,256,false,&failure)==0);
  assert(failure==bridge::WriteFailure::Idle && paused.time==2500);
  paused.time=0;
  assert(writeSocketBody(paused,slowPayload,1,0,256,true,&failure)==1);
  assert(failure==bridge::WriteFailure::None && paused.time==3000);
  paused.result=0;
  assert(writeSocketBody(paused,slowPayload,1,0,256,true,&failure)==0);
  assert(failure==bridge::WriteFailure::Closed && paused.time==3000);
  paused.result=-2;
  assert(writeSocketBody(paused,slowPayload,1,0,256,true,&failure)==0);
  assert(failure==bridge::WriteFailure::Socket && paused.time==3000);
  paused.result=-1;
  assert(writeSocketBody(paused,slowPayload,1,0,256,true,&failure)==0);
  assert(failure==bridge::WriteFailure::Idle && paused.time==8000);
  slow.time=0;
  assert(writeSocketBody(slow,slowPayload,sizeof(slowPayload),0,256,true,&failure)==100);
  assert(failure==bridge::WriteFailure::Total && slow.time==10000);
  Server server;
  server.args[0].key = "plain"; server.args[0].value.assign(4096,'x');
  const char* owned = server.args[0].value.data();
  const String body = server.takePlainBody();
  assert(body.size() == 4096 && body.data() == owned && server.args[0].value.empty());
  int sockets[2]; assert(!socketpair(AF_UNIX,SOCK_STREAM,0,sockets));
  server.socket(sockets[0]); peer = sockets[1];
  int small = 512; setsockopt(sockets[0],SOL_SOCKET,SO_SNDBUF,&small,sizeof(small));
  clockMs = UINT32_MAX-100; // The deadline also survives millis wrap.
  server.handleClient();
  std::vector<uint8_t> payload(16908);
  for (size_t i = 0; i < payload.size(); ++i) payload[i] = uint8_t(i);
  assert(server.header("HTTP/1.1 200 OK\r\n\r\n") == 19);
  assert(server.writeBytes(payload.data(),payload.size()) == payload.size());
  delay(1);
  assert(receivedSize == payload.size()+19);
  assert(pausesBeforeDrain == 0);
  assert(!std::memcmp(received+19,payload.data(),payload.size()));
  close(peer); peer = -1; server.socket(-1); close(sockets[0]);

  assert(!socketpair(AF_UNIX,SOCK_STREAM,0,sockets));
  server.socket(sockets[0]); peer = sockets[1];
  server.handleClient();
  receivedSize = 0;
  largestDmaBlock = 1460;
  pausesBeforeHeapRecovery = 4;
  const uint32_t paceStart = clockMs;
  assert(server.writeBytes(payload.data(),payload.size(),true) == payload.size());
  delay(1);
  const size_t chunks = (payload.size() + 767) / 768;
  assert(pausesBeforeHeapRecovery == 0 && clockMs-paceStart == (4 + chunks - 1)*12 + 1);
  assert(receivedSize == payload.size());
  assert(!std::memcmp(received,payload.data(),payload.size()));
  close(peer); peer = -1; server.socket(-1); close(sockets[0]);

  assert(!socketpair(AF_UNIX,SOCK_STREAM,0,sockets));
  server.socket(sockets[0]); peer = sockets[1];
  server.handleClient();
  receivedSize = 0;
  largestDmaBlock = 1460;
  const uint32_t heapWaitStart = clockMs;
  assert(server.writeBytes(payload.data(),payload.size(),true) == 0);
  assert(clockMs-heapWaitStart >= 2500 && clockMs-heapWaitStart < 2512);
  assert(!receivedSize && server.socket() < 0);
  close(peer); peer = -1;

  assert(!socketpair(AF_UNIX,SOCK_STREAM,0,sockets));
  server.socket(sockets[0]); peer = sockets[1]; drain = false;
  setsockopt(sockets[0],SOL_SOCKET,SO_SNDBUF,&small,sizeof(small));
  server.handleClient(); const uint32_t start = clockMs;
  assert(server.writeBytes(payload.data(),payload.size()) < payload.size());
  assert(clockMs-start >= 2500 && clockMs-start <= 8000 && server.socket() < 0);
  close(peer); peer = -1;
}
void configChecks() {
  StationConfig configs[kStations];
  for (unsigned i = 0; i < kStations; ++i) {
    configs[i].id = i+1; configs[i].hueId = i+6; configs[i].alexaCompat = i%2;
    std::memset(configs[i].name,'a'+i,40);
    std::snprintf(configs[i].mac,18,"AA:BB:CC:DD:EE:%02X",i);
  }
  configs[0].offState = Target::Standby;
  configs[1].bsid = 0x0012abcd;
  configs[1].addressType = 1;
  DynamicJsonDocument request(kStationJsonCapacity);
  writeStationList(request.createNestedArray("stations"),configs);
  for (unsigned i = 0; i < 4; ++i)
    request["stations"][i]["name"] = "Renamed station " + std::to_string(i + 1);
  std::string input; serializeJson(request,input);
  std::vector<char> body(input.begin(),input.end()); body.push_back(0);
  StaticJsonDocument<kConfigRequestCapacity> parsed;
  assert(!deserializeJson(parsed,body.data()));
  StationConfig next[kStations]; uint32_t nextId = 30; std::string error;
  assert(parseStationList(parsed["stations"],next,configs,nextId,false,false,error));
  body.clear(); parsed.clear(); // No parser/request string may be borrowed now.
  Sink persisted; JsonStreamWriter writer(persisted);
  assert(streamConfiguration(writer,next,nextId));
  DynamicJsonDocument restored(kStationJsonCapacity);
  assert(!deserializeJson(restored,persisted.data));
  assert(restored["stations"].size() == 16 && restored["stations"][15]["hue_id"] == 21);
  assert(restored["stations"][15]["name"].as<std::string>().size() == 40);
  assert(restored["stations"][0]["off_state"] == "standby");
  assert(!restored["stations"][0].containsKey("alexa_compat"));
  assert(!restored["stations"][1].containsKey("off_state"));
  assert(restored["stations"][1]["alexa_compat"] == true);
  assert(restored["stations"][1]["bsid"] == "0012ABCD");
  StationConfig reloaded[kStations];
  uint32_t reloadedNextId = restored["next_id"].as<uint32_t>();
  assert(parseStationList(restored["stations"],reloaded,nullptr,reloadedNextId,true,false,error));
  assert(reloadedNextId == nextId);
  for (unsigned i = 0; i < kStations; ++i) {
    assert(reloaded[i].id == next[i].id && reloaded[i].hueId == next[i].hueId);
    assert(!std::strcmp(reloaded[i].name,next[i].name) && !std::strcmp(reloaded[i].mac,next[i].mac));
    assert(reloaded[i].offState == next[i].offState && reloaded[i].alexaCompat == next[i].alexaCompat);
    assert(reloaded[i].bsid == next[i].bsid && reloaded[i].addressType == next[i].addressType);
  }
  for (unsigned i = 0; i < 4; ++i)
    assert(restored["stations"][i]["name"].as<std::string>() == "Renamed station " + std::to_string(i + 1));
  const size_t compactBytes = measureJson(restored);
  for (unsigned i = 0; i < kStations; ++i) {
    restored["stations"][i]["alexa_compat"] = next[i].alexaCompat;
    restored["stations"][i]["off_state"] = targetName(next[i].offState);
  }
  assert(!restored.overflowed() && measureJson(restored) - compactBytes == 468);
  CountSink counter; JsonStreamWriter countWriter(counter);
  assert(streamConfiguration(countWriter,next,nextId) && counter.size == persisted.data.size());
  Sink reply; JsonStreamWriter replyWriter(reply);
  assert(streamConfiguration(replyWriter,next,nextId,true));
  restored.clear(); assert(!deserializeJson(restored,reply.data));
  assert(restored["saved"] == true && restored["restarting"] == true);
  assert(!restored["stations"][0].containsKey("hue_id"));
  assert(restored["stations"][0]["alexa_compat"] == false);
  assert(restored["stations"][1]["off_state"] == "sleep");
  MatterRegistry registry; registry.count = 32; registry.nextEndpoint = 100;
  for (unsigned i = 0; i < 32; ++i) {
    registry.entries[i].hueId = i+6; registry.entries[i].endpoint = i+3;
    std::snprintf(registry.entries[i].mac,18,"AA:BB:CC:DD:EE:%02X",i);
  }
  Sink checkpoint; JsonStreamWriter checkpointWriter(checkpoint);
  assert(streamRegistry(checkpointWriter,registry));
  DynamicJsonDocument regDoc(kMatterRegistryJsonCapacity);
  assert(!deserializeJson(regDoc,checkpoint.data));
  MatterRegistry recovered;
  assert(parseMatterRegistry(regDoc.as<JsonVariantConst>(),recovered,error) && recovered.count == 32);
  Sink failed; failed.fail = true; JsonStreamWriter failedWriter(failed);
  assert(!streamConfiguration(failedWriter,next,nextId));
}
int main() {
  statusPollingChecks(); transportChecks(); configChecks();
  puts("Matter HTTP/config memory tests passed: socket pressure/deadlines/wrap, moved request, zero-copy 16 stations, 32 bindings and reboot reply.");
}
