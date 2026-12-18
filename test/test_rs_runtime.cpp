#include "web_account.h"
#include "device_maintenance.h"
#include "config_stream.h"
#include "network_mode.h"
#include "gpio_buttons.h"
#include <cassert>
#include <string>
using namespace bridge;

extern "C" bool lh_settings(void*,bool (*)(void*,const uint8_t*,size_t),const StationConfig*,
                             uint32_t,const char*,const char*,const ButtonBinding*,bool);
extern "C" uint32_t lh_import_id(const StationConfig*,const char*,uint32_t,const char*);
extern "C" uint8_t lh_import_names(const char*,const char*);
extern "C" uint8_t lh_import_station(const StationConfig*,const char*,const char*,const char*,uint32_t*);
struct Text {
  std::string data;
  size_t write(const uint8_t* p,size_t n) { data.append(reinterpret_cast<const char*>(p),n);return n; }
};
void checkSessions(){
  for(uint32_t now:{0u,37u,UINT32_MAX-1u}){
    for(unsigned ages=0;ages<256;++ages){
      const uint32_t age[]={0,43199999,43200000,43200001};
      uint32_t seen[4];
      for(unsigned i=0;i<4;++i) seen[i]=now-age[(ages>>(2*i))&3];
      for(unsigned mask=0;mask<16;++mask){
        unsigned slot=0;
        int match=-1;
        for(unsigned i=0;i<4;++i){
          if(!(mask&(1u<<i))){slot=i;break;}
          if(now-seen[i]>now-seen[slot])slot=i;
        }
        for(unsigned i=0;i<4;++i){
          if((mask&(1u<<i)) && now-seen[i]<43200000u){match=i;break;}
        }
        assert(lh_session_slot(now,seen,mask)==slot);
        assert(lh_session_match(now,seen,mask)==match);
      }
    }
  }
}

void checkAccountOptions(){
  for(bool prior:{false,true})
    for(const char* enabled:{"","true","false","null","1","\"true\""})
      for(const char* name:{"","null","false","123","\"\"","\"a b\"","\"owner-1\""})
        for(const char* remember:{"","null","true","false","0","\"false\""}){
          std::string json="{\"other\":0";
          if(*enabled) json+=std::string(",\"username_enabled\":")+enabled;
          if(*name) json+=std::string(",\"username\":")+name;
          if(*remember) json+=std::string(",\"remember_session\":")+remember;
          StaticJsonDocument<512> doc;
          assert(!deserializeJson(doc,json+"}"));
          auto input=doc.as<JsonVariantConst>();
          bool expectedEnabled=false,actualEnabled=false,actualRemember=false;
          const char *expectedName="",*actualName="";
          unsigned err=!parseWebUsername(input,expectedEnabled,expectedName)?1:
            (input.containsKey("remember_session")&&!input["remember_session"].is<bool>()?2:0);
          assert(accountOptions(input,prior,actualEnabled,actualName,actualRemember)==err);
          if(!err){
            assert(actualEnabled==expectedEnabled&&!strcmp(actualName,expectedName));
            assert(actualRemember==(input["remember_session"]|prior));
          }
        }
}

int main(){
  checkSessions();
  checkAccountOptions();
  LoginLimit limit;
  const uint32_t base=UINT32_MAX-10;
  for(unsigned i=0;i<5;++i){
    assert(!lh_login_blocked(&limit,base));
    lh_login_result(&limit,false,base);
  }
  assert(lh_login_blocked(&limit,base+29999));
  assert(!lh_login_blocked(&limit,base+30000));
  assert(limit.failures==0);
  lh_login_result(&limit,false,1);
  lh_login_result(&limit,true,2);
  assert(limit.failures==0);
  assert(lh_session_fresh(base+43199999,base));
  assert(!lh_session_fresh(base+43200000,base));
  const std::string cookies="a=1; XLHSESSION=bad; LHSESSION=first  ; ;\tLHSESSION=last";
  size_t pos=0,from=0,to=0;
  for(auto token:{"first","last"}){
    assert(lh_next_session(cookies.data(),cookies.size(),&pos,&from,&to));
    assert(cookies.substr(from,to-from)==token);
  }
  assert(!lh_next_session(cookies.data(),cookies.size(),&pos,&from,&to));
  for(bool local:{true,false}) for(bool setup:{true,false})
    assert(lh_network_start(local,setup)==(setup?NetworkStart::Setup:local?NetworkStart::Local:NetworkStart::Home));

  StationConfig rows[kStations]{};
  rows[0].id=2; rows[0].hueId=10; rows[0].bsid=0xabcdef;
  strcpy(rows[0].mac,"AA:BB:CC:DD:EE:FF"); strcpy(rows[0].name,"V1");
  rows[2].id=4; rows[2].hueId=13; strcpy(rows[2].name,"Empty");
  assert(lh_import_id(rows,rows[0].mac,0xabcdef,"renamed")==2);
  assert(!lh_import_id(rows,rows[0].mac,0,"V1"));
  assert(lh_import_id(rows,"",0,"Empty")==4);
  assert(!lh_import_id(rows,"",0,"Other"));
  for(auto room:{"","VR Room","Room\n","Test","ÄÖÜ"})
    for(auto device:{"","a","bridge-2","-bad","Bad","no spaces","bad-"}){
      unsigned expected=*room&&!validRoomName(room)?1:*device&&!validDeviceName(device)?2:0;
      assert(lh_import_names(room,device)==expected);
    }
  for(auto raw:{"","aa:bb:cc:dd:ee:ff","AA:BB:CC:DD:EE:FF","11:22:33:44:55:66","bad"})
    for(auto serial:{"","00abcdef","00ABCDEF","00000000","00112233","1","1234567X"})
      for(auto name:{"Empty","V1","changed"}){
        char mac[18]{};
        uint32_t bsid=0,id=99;
        unsigned err=*raw&&!normalizeMac(raw,mac)?1:*serial&&!parseBsid(serial,bsid)?2:0;
        assert(lh_import_station(rows,raw,serial,name,&id)==err);
        assert(id==(err?0:lh_import_id(rows,mac,bsid,name)));
      }
  ButtonBinding buttons[2];
  buttons[0].pin=3; buttons[0].action=ButtonAction::AllOn;
  for(bool storage:{true,false}){
    StaticJsonDocument<512> header;
    if(storage)header["next_id"]=17;else header["version"]=1;
    const char* owner="Room \"A\"";
    header["room_name"]=owner; header["device_name"]="device";
    auto array=header.createNestedArray("buttons");
    for(auto button:buttons){
      auto item=array.createNestedObject(); item["pin"]=button.pin;
      item["action"]=button.pin<0?"disabled":"all_on";
    }
    Text expected, actual;
    JsonStreamWriter writer(expected);
    assert(streamStationRecord(writer,header,rows,storage));
    auto append=[](void* p,const uint8_t* data,size_t n){return static_cast<Text*>(p)->write(data,n)==n;};
    assert(lh_settings(&actual,append,rows,17,owner,"device",buttons,storage));
    assert(actual.data==expected.data);
    assert(!lh_settings(nullptr,[](void*,const uint8_t*,size_t){return false;},rows,17,owner,"device",buttons,storage));
  }
}
