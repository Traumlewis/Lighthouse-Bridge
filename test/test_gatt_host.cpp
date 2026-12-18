#include <cassert>
#include <atomic>
#define BLE_HS_ENOENT 5
#include <cstdint>
#include <cstring>
#include <string>
#include <cstdio>

#define BLE_HS_EDONE 14
#define BLE_HS_EINVAL 3
#define BLE_HS_EMSGSIZE 4
#define BLE_HS_ETIMEOUT 13
#define BLE_HS_ATT_ERR(e) (256+(e))
#define BLE_ATT_ERR_INSUFFICIENT_AUTHEN 5
#define BLE_ATT_ERR_INSUFFICIENT_AUTHOR 8
#define BLE_ATT_ERR_INSUFFICIENT_ENC 15
#define BLE_ATT_ERR_ATTR_NOT_LONG 11
#define BLE_GATT_CHR_PROP_READ 2
#define BLE_GATT_CHR_PROP_WRITE_NO_RSP 4
#define BLE_GATT_CHR_PROP_WRITE 8
#define BLE_UUID16_INIT(n) {{16},n}
#define BLE_UUID128_INIT(...) {{128},{__VA_ARGS__}}
#define OS_MBUF_PKTLEN(m) ((m)->size)
#define pdMS_TO_TICKS(t) (t)
using portMUX_TYPE=int;
#define portMUX_INITIALIZER_UNLOCKED 0
void portENTER_CRITICAL(int* p){assert(!*p);*p=1;}
void portEXIT_CRITICAL(int* p){assert(*p);*p=0;}
uint32_t ticks=0;
uint32_t millis(){return ticks;}
void vTaskDelay(uint32_t n){ticks+=n;}
struct ble_gatt_error {int status;};
struct ble_gatt_svc {uint16_t start_handle,end_handle;};
struct ble_gatt_chr {uint16_t val_handle;uint8_t properties;};
struct Packet {const char* bytes;uint16_t size;};
struct ble_gatt_attr {Packet* om;};
int os_mbuf_copydata(Packet* p,int,uint16_t n,void* out){memcpy(out,p->bytes,n);return 0;}
struct Uuid {uint8_t type;};
struct ble_uuid16_t {Uuid u;uint16_t value;};
struct ble_uuid128_t {Uuid u;uint8_t value[16];};
namespace radioLink {std::atomic<uint16_t> handle{10};}
unsigned secured=0,opens=0;
int linkState=0;
extern "C" bool lh_gap_security_start(){++secured;return true;}
extern "C" int lh_gap_security_state(){return 0;}
extern "C" int lh_gap_start(const uint8_t* addr,uint8_t kind,uint32_t ms){
  assert(addr[0]==0xff && addr[5]==0xaa && kind==1 && ms==3000);
  return opens++ ? 0 : 574;
}
extern "C" int lh_gap_state(){return linkState;}
extern "C" void lh_link_cleanup(void (*)());
unsigned cancellations=0,warnings=0;
extern "C" void lh_gap_cancel(){if(!cancellations || !--cancellations)linkState=13;}
extern "C" uint32_t lh_gap_mtu(){return 24;}
struct JsonObject {struct Field {template<class T> void operator=(T){}};Field operator[](const char*){return {};}};
ble_gatt_error ok{0},done{BLE_HS_EDONE},shortOnly{267},auth{261};
unsigned services=0,fields=0,writes=0;
uint16_t expected=0;
template<class F> int ble_gattc_disc_svc_by_uuid(uint16_t,const Uuid* id,F cb,void* arg){
  ++services;
  if(id->type==128) {
    const uint8_t bytes[]={0x24,0xd1,0xbc,0xea,0x5f,0x78,0x23,0x15,0xde,0xef,0x12,0x12,0x23,0x15,0,0};
    assert(!memcmp(reinterpret_cast<const ble_uuid128_t*>(id)->value,bytes,16));
  }
  ble_gatt_svc s{5,21};cb(10,&ok,&s,arg);return 0;
}
template<class F> int ble_gattc_disc_chrs_by_uuid(uint16_t,uint16_t start,uint16_t end,const Uuid* id,F cb,void* arg){
  ++fields;
  if(expected==0xcb01) assert(start==1 && end==65535);
  else assert(start==5 && end==21);
  if(id->type==128){
    auto* p=reinterpret_cast<const ble_uuid128_t*>(id)->value;
    assert((p[12]+256*p[13])==expected);
  }else assert(reinterpret_cast<const ble_uuid16_t*>(id)->value==expected);
  ble_gatt_chr c{7,14};cb(10,&ok,&c,arg);return 0;
}
using Callback=int(*)(uint16_t,const ble_gatt_error*,ble_gatt_attr*,void*);
int ble_gattc_read_long(uint16_t,uint16_t handle,int,Callback cb,void* arg){
  assert(handle==7);
  Packet p{"abc",3};ble_gatt_attr a{&p};
  if(cb(10,&ok,&a,arg))return 0;
  if(expected==0x2a25){cb(10,&shortOnly,nullptr,arg);return 0;}
  p={"def",3};if(!cb(10,&ok,&a,arg))cb(10,&done,nullptr,arg);
  return 0;
}
int ble_gattc_read(uint16_t,uint16_t,Callback cb,void* arg){
  Packet p{"123",3};ble_gatt_attr a{&p};cb(10,&ok,&a,arg);return 0;
}
int ble_gattc_write_flat(uint16_t,uint16_t h,const uint8_t*,size_t,Callback cb,void* arg){
  assert(h==7);cb(10,writes++ ? &ok : &auth,nullptr,arg);return 0;
}
int ble_gattc_write_no_rsp_flat(uint16_t,uint16_t h,const uint8_t*,size_t){assert(h==7);++writes;return 0;}
#include "rs_station_info.h"

int main(){
  ticks=UINT32_MAX-400;
  cancellations=300;linkState=-1;
  lh_link_cleanup([](){++warnings;});
  assert(warnings==1 && linkState==13 && cancellations==0);
  ticks=0;linkState=0;
  uint8_t buffer[512]{};
  GattJob job{};
  job.bytes=buffer;job.capacity=sizeof(buffer);
  StationReader r{&job,"AA:BB:CC:DD:EE:FF",buffer,0,0,1,0,false};
  const uint8_t* result=nullptr;
  assert(lh_reader_connect(&r,3000,1) && ticks==210 && opens==2);
  linkState=-1;ticks=0xffffff00;
  assert(!lh_reader_connect(&r,3000,1) && linkState==13 && r.error==13);
  linkState=0;
  expected=0x1525;
  assert(lh_reader_select(&r,expected)==7);
  assert(lh_reader_send(&r,buffer,1,false));
  assert(lh_reader_read(&r,expected,&result)==6 && !memcmp(result,"abcdef",6));
  assert(services==1 && fields==1);
  expected=0x8421;writes=0;
  assert(lh_reader_select(&r,expected)==7 && lh_reader_send(&r,buffer,1,true));
  assert(secured==1 && writes==2 && !lh_reader_send(&r,buffer,21,true));
  expected=0xcb01;
  assert(lh_reader_select(&r,expected)==7 && lh_reader_send(&r,buffer,20,true));
  r.selected=false;
  expected=0x2a25;
  assert(lh_reader_read(&r,expected,&result)==3 && !memcmp(result,"123",3));
  expected=0x2a26;job.capacity=4;
  assert(!lh_reader_read(&r,expected,&result) && r.error==BLE_HS_EMSGSIZE && services==2);
  ticks=0xfffffff0;
  auto stale=gattHost::begin(job);
  assert(gattHost::finish(job,0)==BLE_HS_ETIMEOUT);
  auto current=gattHost::begin(job);
  gattHost::written(10,&ok,nullptr,stale);
  assert(job.status==-1);
  gattHost::written(10,&ok,nullptr,current);
  assert(gattHost::finish(job,0)==0);
  gattHost::begin(job);
  assert(gattHost::finish(job,77)==77);
  writeStationInfo({});waitAttribute(nullptr,1);
  puts("GATT: discovery, capabilities, reads, fallback, writes, security, bounds and late callbacks passed");
}
