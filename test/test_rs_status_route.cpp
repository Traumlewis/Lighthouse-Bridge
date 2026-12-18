// Exercise the real GET handler with a deterministic network and clock.
#include "config_stream.h"
#include <atomic>
#include <cassert>
#include <cstdio>
#include <string>
using namespace bridge;
using String = std::string;
#define LH_FIRMWARE_VERSION "test"
const char kOtaProduct[]="product";
String apName="test-ap", hostname="test-host";
StationConfig configs[kStations];
StationState states[kStations];
StatusDiscovery found[kStations];
bool refreshRequested[kStations]{};
unsigned foundCount=1, scanFinishedMs=987;
bool scanning=false, scanPending=true, foundTruncated=true;
bool blePaused=false, portalRequested=false, otaPrepared=false;
std::atomic<bool> matterReady{true}, matterPaired{true}, bleWorkerAvailable{true};
std::atomic<const char*> matterError{""}, bleStartupError{""};
bool accessAllowed, local;
bool authenticated(){return accessAllowed;}
struct Lock { Lock(){} };
uint32_t millis(){return UINT32_MAX;}
bool usingLocalWifi(){return local;}
struct Address { String toString() const {return local?"192.168.4.1":"192.168.1.7";} };
Address bridgeAddress(){return {};}
enum { WL_CONNECTED=1 };
struct { int status(){return !local;} } WiFi;
struct {
  unsigned getFreeHeap(){return 12345;}
  unsigned getMaxAllocHeap(){return 6543;}
  unsigned getMinFreeHeap(){return 1000;}
} ESP;
unsigned matterDataFree(){return 4321;}
unsigned matterDataLargest(){return 1234;}
const void* esp_ota_get_next_update_partition(void*){return &ESP;}
void fail(int,const char*){assert(false);}
struct { void printf(const char*,...){} } Serial;
struct Server {
  String discovery,details,memory,body;
  size_t expected=0;
  bool noStore=false, sent=false, stopped=false, broken=false;
  String arg(const String& key){
    assert(accessAllowed);
    return key=="details"?details:key=="memory"?memory:discovery;
  }
  void sendHeader(String name,String value){noStore=name=="Cache-Control" && value=="no-store";}
  void setContentLength(size_t n){expected=n;}
  void send(int code,String type,String data){
    assert(code==200 && type=="application/json; charset=utf-8" && data.empty());
    sent=true;
  }
  Server& client(){return *this;}
  void stop(){stopped=true;}
} server;
struct JsonHttpSink {
  explicit JsonHttpSink(bool=false){}
  size_t write(const uint8_t* src,size_t size){
    assert(server.sent);
    if(server.broken)return 0;
    server.body.append(reinterpret_cast<const char*>(src),size);
    return size;
  }
};
#ifdef CONFIG_IDF_TARGET_ESP32C3
unsigned lh_rs_allocation_failures(){return 1;}
unsigned lh_rs_failures_2312(){return 2;}
unsigned lh_rs_failures_dma(){return 3;}
unsigned failuresDuringHttp=4;
std::atomic<unsigned> bleMemoryRefusals{5},bleStackFreeMin{UINT32_MAX};
enum { MALLOC_CAP_INTERNAL=1,MALLOC_CAP_DMA=2 };
unsigned heap_caps_get_largest_free_block(int){return 6;}
unsigned heap_caps_get_free_size(int){return 7;}
unsigned uxTaskGetStackHighWaterMark(void*){return 8;}
enum class HttpDmaRoute { FullStatus,CompactStatus };
struct HttpDmaSample { void report(HttpDmaRoute,size_t,bool complete)const {assert(complete!=server.broken);} };
#endif
#include "matter_status.h"

int main(){
  matterStatusRoute();
  assert(!server.sent);
  accessAllowed=true;
  configs[0].id=1;
  std::strcpy(configs[0].name,"Station 1");
  std::strcpy(found[0].name,"LHB-one");
  for(int mode=0;mode<3;++mode){
    local=mode==1;
    bleWorkerAvailable=mode!=2;
    bleStartupError=mode==2?"BLE_STARTING":"";
#ifdef CONFIG_IDF_TARGET_ESP32C3
    bleStackFreeMin=mode==0?UINT32_MAX:9;
#endif
    for(auto discovery:{"","0","00"}) for(auto details:{"","0","1"}) for(auto memory:{"","1","01"}){
      server=Server{};
      server.discovery=discovery;server.details=details;server.memory=memory;
      matterStatusRoute();
      assert(server.noStore && server.sent && !server.stopped && server.body.size()==server.expected);
      StaticJsonDocument<8192> response;
      assert(!deserializeJson(response,server.body));
      assert(response["stations"].size()==1);
      assert(response["stations"][0].containsKey("observed_ms")==(server.details!="0"));
      assert(response["discovered"].size()==(server.discovery=="0"?0u:1u));
      assert(response["matter_ready"]==(mode!=2));
      assert(response["alexa_started"]==(mode!=2));
      assert(response["network_mode"]==(local?"local":"home"));
#ifdef CONFIG_IDF_TARGET_ESP32C3
      assert(response.containsKey("alloc_failures")==(server.memory=="1"));
      assert(response.containsKey("ble_stack_min")==(server.memory=="1" && mode!=0));
#else
      assert(!response.containsKey("alloc_failures"));
#endif
      std::puts(server.body.c_str());
    }
  }
  server=Server{};server.broken=true;
  matterStatusRoute();
  assert(server.stopped);
}
