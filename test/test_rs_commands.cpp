#include "bridge_core.h"
#include <ArduinoJson.h>
#include <atomic>
#include <cassert>
#include <string>
using namespace bridge;
static bool allowed, locked, blePaused, otaPrepared, scanning, scanPending, queueOK;
static bool refreshRequested[kStations]{};
static StationConfig configs[kStations];
static std::atomic<bool> bleWorkerAvailable{false};
static std::atomic<const char*> bleStartupError{"BLE_STARTING"};
static unsigned reads, calls, logs;
static int code, slot;
static std::string body, error;
static Target goal;
static bool off;
struct Lock {
  Lock(){assert(!locked); locked=true;}
  ~Lock(){locked=false;}
};
struct {void println(const char*){assert(!locked); ++logs;}} Serial;
bool mutationAllowed(){return allowed;}
struct MockServer {
  const std::string& arg(const char*){ ++reads; return body; }
  size_t length = 0;
  bool shortWrite = false, stopped = false;
  std::string payload;
  void sendHeader(const char* key,const char* value){
    assert(!locked && std::string(key)=="Cache-Control" && std::string(value)=="no-store");
  }
  void setContentLength(size_t n){ length=n; }
  void send(int status,const char* type,const char* data){
    code=status; payload=data;
    assert(std::string(type)==(payload.empty()?"application/json; charset=utf-8":"application/json"));
  }
  size_t writeBytes(const uint8_t* bytes,size_t n,bool paced){
    assert(!paced && n==length && payload.empty());
    payload.assign(reinterpret_cast<const char*>(bytes),n);
    StaticJsonDocument<512> doc;
    assert(!deserializeJson(doc,payload) && doc.size()==1);
    if(code==202) assert(doc["accepted"]==true);
    else error=doc["error"].as<const char*>();
    return shortWrite?n-1:n;
  }
  MockServer& client(){return *this;}
  void stop(){stopped=true;}
} server;
#include "rs_reply.h"
bool queueTarget(int s,Target t,bool configuredOff){
  ++calls; slot=s; goal=t; off=configuredOff;return queueOK;
}
#include "rs_commands.h"

int main(){
  for(const char* reason:{"", "STATION_INVALID", "BLE_BUSY", "a\"b\\c\n\t\r\b\f", "Gerät"}){
    StaticJsonDocument<256> ref;
    ref["error"]=reason;
    std::string expected;
    serializeJson(ref,expected);
    fail(409,reason);
    assert(code==409 && server.payload==expected);
  }
  fail(400,std::string(116,'x').c_str());
  assert(code==400 && server.payload.size()==128);
  fail(400,std::string(117,'x').c_str());
  assert(code==500 && server.payload==R"({"error":"OUT_OF_MEMORY"})");
  server.shortWrite=true;
  radioAccepted();
  assert(server.stopped && server.payload==R"({"accepted":true})");
  server.shortWrite=false;
  for(auto route:{refreshRoute,powerRoute,scanRoute}){
    code=0; allowed=false; bleWorkerAvailable=true;
    route(); assert(!code && !calls && !reads && !scanPending);
    allowed=true;bleWorkerAvailable=false;
    route(); assert(code==503 && error=="BLE_STARTING" && !calls && !reads && !scanPending);
  }
  bleWorkerAvailable=true;
  body="{";powerRoute();assert(code==400 && error=="JSON_INVALID" && !calls);
  PowerPlan plan{};
  body=" \n{ \"station\" : 16, \"state\" : \"sleep\" }\t";
  assert(lh_power_json(body.data(),body.size(),16,&plan)==PowerResult::Accepted && plan.slot==16);
  body=R"({"state":"off","station":"all"})";
  assert(lh_power_json(body.data(),body.size(),16,&plan)==PowerResult::Accepted && plan.slot==-1);
  for(auto invalid:{R"({"state":"off","station":1,"station":"all"})",
                    R"({"station":1,"state":"on","state":"off"})",
                    R"({"station":"all","state":"on"}x)",
                    R"({"state":"on","station":"all\u0000x"})"}){
    body=invalid; powerRoute(); assert(code==400 && error=="JSON_INVALID" && !calls);
  }
  body=std::string(8193,' '); powerRoute(); assert(code==413 && !calls);
  for(char control : {'\t','\n','\r'}){
    body=std::string(R"({"state":"on","station":"all)")+control+R"("})";
    powerRoute(); assert(code==400 && !calls);
  }
  body=std::string(R"({"state":"on","station":)")+std::string(8160,'9')+"}";
  powerRoute(); assert(code==400 && error=="STATION_INVALID" && !calls);
  body=R"({"station":2,"state":"\u006fn","extra":true})";
  queueOK=true; powerRoute(); assert(code==202 && calls==1 && slot==2 && goal==Target::On);
  calls=0;
  // Compare decoded actions with the pre-migration rules. No BLE activity.
  for(auto state:{"null","true","1","[]","\"ON\"","\"on\"","\"sleep\"","\"standby\"","\"off\""}){
    for(auto station:{"null","true","false","[]","{}","-1","0","1","5","16","17","1.5",
                      "2147483648","\"1\"","\"ALL\"","\"all\""}){
      body=std::string("{\"state\":")+state+",\"station\":"+station+"}";
      StaticJsonDocument<256> ref;
      assert(!deserializeJson(ref,body));
      const char* text=ref["state"].as<const char*>();
      const bool configuredOff=text && !std::strcmp(text,"off");
      Target expected=Target::Sleep;
      bool valid=configuredOff || parseTarget(text,expected,true);
      int id=ref["station"].is<int>()?ref["station"].as<int>():0;
      bool all=ref["station"]=="all";
      code=0; calls=0;error.clear();queueOK=true;
      powerRoute();
      if(!valid) assert(!calls && code==400 && error=="STATE_INVALID");
      else if(!all && (id<1 || id>16)) assert(!calls && code==400 && error=="STATION_INVALID");
      else {
        assert(code==202 && calls==1 && slot==(all?-1:id) && off==configuredOff && goal==expected);
        queueOK=false;powerRoute();assert(calls==2 && code==409 && error=="NO_STATION");
      }
    }
  }
  for(unsigned bits=0;bits<16;bits++){
    blePaused=bits&1; otaPrepared=bits&2; scanning=bits&4; scanPending=bits&8;
    bool wasPending=scanPending; logs=0;code=0;scanRoute();
    if(blePaused || otaPrepared) assert(code==409 && error=="BLE_BUSY" && scanPending==wasPending && !logs);
    else {
      assert(code==202 && scanPending==(wasPending || !scanning));
      assert(logs==unsigned(!wasPending && !scanning));
      scanRoute();assert(logs==unsigned(!wasPending && !scanning));
    }
  }
  blePaused=otaPrepared=false;
  for(unsigned mask=0; mask<65536; ++mask){
    for(unsigned i=0;i<kStations;i++){
      configs[i].mac[0]=(mask>>i)&1?'a':0;
      refreshRequested[i]=i%3==0;
    }
    code=0;refreshRoute();assert(code==202);
    for(unsigned i=0;i<kStations;i++) assert(refreshRequested[i]==(i%3==0 || bool((mask>>i)&1)));
  }
}
