#include "rs_serial.h"
#include "rs_config.h"
#include <ArduinoJson.h>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>

static bool append(void* ctx,const uint8_t* data,size_t n) {
  static_cast<std::string*>(ctx)->append(reinterpret_cast<const char*>(data),n);
  return true;
}
static std::string render(uint8_t kind,const void* ptr) {
  std::string s;
  assert(lh_serial_json(kind,"v",ptr,&s,append));
  assert(!lh_serial_json(kind,"v",ptr,nullptr,[](void*,const uint8_t*,size_t){return false;}));
  return s;
}
int main() {
  SerialLine input{};
  auto command=[&](const std::string& line) {
    for(unsigned char c:line) assert(!lh_serial_byte(&input,c));
    return lh_serial_byte(&input,'\n');
  };
  assert(command("LH_INFO\r")==1 && command("LH_WIFI_INFO")==2);
  assert(command("LH_MATTER_INFO")==3 && command("LH_RESET_WEB_PASSWORD")==4);
  assert(command(std::string("LH_RESET_WEB_PASSWORD\0x",23))==0);
  assert(command(std::string(512,'x')+"LH_RESET_WEB_PASSWORD")==0 && command("LH_INFO")==1);
  SerialDevice d{"sample","test",nullptr,false,true,true};
  assert(render(1,&d)==R"(LH_INFO {"protocol":1,"version":"v","api_key":"sample","setup_ssid":"test","wifi_connected":false,"password_set":true,"network_mode":"local","url":null})");
  d.url="http://255.255.255.255/";
  assert(render(1,&d).find(d.url)!=std::string::npos);
  SerialWifi w{2,-1,-1,-1,0,1,2,3,4,5000,3500,true,false,true,false};
  assert(render(2,&w)==R"(LH_WIFI_INFO {"protocol":1,"version":"v","mode":2,"setup_boot":true,"ap_config_error":-1,"key_matches":false,"name_matches":true,"auth":-1,"cipher":-1,"channel":0,"pmf_required":false,"clients":1,"joins":2,"leaves":3,"last_reason":4,"free_data_heap":5000,"largest_data_block":3500})");
  SerialMatter m{};
  m.bridge="bridge";m.phase="ready";m.windowError="";m.error="";m.code="sample";
  m.uptime=UINT32_MAX;m.connected=true;
  for(unsigned mask=0;mask<32;mask++) {
    m.ready=mask&1;m.open=mask&2;m.paired=mask&4;m.pending=mask&8;m.windowError=(mask&16)?"error":"";
    auto s=render(3,&m);
    assert((s.find("sample")!=std::string::npos)==(mask==3));
    assert(s.find("\"stations\":[]")!=std::string::npos);
  }
  m.count=16;m.quiet=123;
  for(unsigned i=0;i<m.count;++i){
    auto& r=m.rows[i];r.id=i+1;r.raw=-1;r.ms=i+42;r.reachable=true;r.command="none";
    strcpy(r.name,"Name \"A\" ä");
  }
  auto s=render(3,&m);
  assert(s.find("LH_MATTER_INFO ")==0);
  DynamicJsonDocument doc(12000);
  assert(!deserializeJson(doc,s.c_str()+strlen("LH_MATTER_INFO ")));
  assert(doc["station_id"]==1 && doc["station_name"]==m.rows[0].name && doc["observed_ms"]==42);
  assert(doc["uptime_ms"].as<uint32_t>()==UINT32_MAX && doc["commissioning_quiet_ms"]==123);
  assert(doc["stations"].size()==16 && doc["stations"][15]["id"]==16);
  uint8_t mac[]={1,2,3,0xc5,0x76,0xec};RsNames names{};
  assert(!lh_device_names("bad host",mac,&names));
  assert(!strcmp(names.ap,"Lighthouse-Bridge-Setup-C576EC")&&!strcmp(names.host,"lighthouse-bridge-c576ec"));
  assert(lh_device_names("test",mac,&names)&&!strcmp(names.ap,"test")&&!strcmp(names.host,"test"));
  assert(lh_bundle_names("","")&&!lh_bundle_names(nullptr,"")&&!lh_bundle_names("room","bad host"));
  assert(lh_auth_record(32,64,64)==2 && lh_auth_record(32,64,63)==1 && !lh_auth_record(0,64,64));
  puts("USB protocol, 16 rows, pairing privacy, boot names and web auth passed");
}
