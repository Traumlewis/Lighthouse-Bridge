#include "station_config.h"
#include <cassert>
#include <iostream>

using namespace bridge;

int main() {
  StationConfig current[kStations], next[kStations];
  current[0].id = 1;
  current[0].hueId = 12;
  current[0].bsid = 0x12345678;
  current[0].alexaCompat = true;
  std::strcpy(current[0].mac, "AA:BB:CC:DD:EE:01");

  for (auto mac : {"", "aa:bb:cc:dd:ee:01", "AA:BB:CC:DD:EE:02", "bad"})
  for (auto name : {"First", "Second"})
  for (auto bsid : {"", R"(,"bsid":"")", R"(,"bsid":"12345678")", R"(,"bsid":"23456789")", R"(,"bsid":null)"})
  for (auto address : {"", R"(,"address_type":0)", R"(,"address_type":1)", R"(,"address_type":256)"})
  for (auto compat : {"", R"(,"alexa_compat":false)", R"(,"alexa_compat":"yes")"})
  for (auto off : {"", R"(,"off_state":"standby")", R"(,"off_state":"on")", R"(,"off_state":null)"}) {
    DynamicJsonDocument doc(2048);
    std::string json = std::string(R"([{"name":"First","mac":"AA:BB:CC:DD:EE:02","bsid":"23456789"},{"id":1,"name":")")
      + name + R"(","mac":")" + mac + "\"" + bsid + address + compat + off + "}]";
    assert(!deserializeJson(doc,json.c_str()));
    uint32_t counter = 13;
    std::string error;
    if (parseStationList(doc.as<JsonVariantConst>(),next,current,counter,false,false,error)) {
      doc.clear();
      writeStationList(doc.to<JsonArray>(),next,true);
      assert(!doc.overflowed());
#ifdef LH_NATIVE_IDF
      assert(doc.write(nullptr,[](void*,const uint8_t* bytes,size_t length){
        return bool(std::cout.write(reinterpret_cast<const char*>(bytes),length));
      }));
#else
      serializeJson(doc,std::cout);
#endif
    } else std::cout << error;
    std::cout << ' ' << counter << '\n';
  }
}
