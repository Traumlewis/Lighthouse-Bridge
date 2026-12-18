#include "ota_receiver.h"
#include <vector>
#include <cassert>
#include <iostream>
using namespace bridge;
// Deterministic incremental test digest; firmware IO uses mbedTLS SHA-256.
// Real SHA-256 packaging/corruption is independently covered by Python tests.
struct FakeIO {
 std::vector<uint8_t> data;bool begun=false,aborted=false,failWrite=false;
 bool begin(uint32_t){begun=true;return true;}
 bool write(uint8_t* bytes,size_t count){if(failWrite)return false;data.insert(data.end(),bytes,bytes+count);return true;}
 bool finishHash(uint8_t* digest){std::memset(digest,0,32);for(size_t i=0;i<data.size();++i)digest[i%32]^=data[i];return true;}
 void abort(){aborted=true;}
};
void updateDigest(std::vector<uint8_t>& data){
 std::memset(data.data()+28,0,32);
 for(size_t i=64;i<data.size();++i)data[28+i%32]^=data[i];
}
std::vector<uint8_t> file(size_t productOffset=299){
 std::vector<uint8_t> data(1064,0);std::memcpy(data.data(),kOtaMagic,sizeof(kOtaMagic));data[24]=0xe8;data[25]=3;
 auto* image=data.data()+64;image[0]=0xe9;image[32]=0x32;image[33]=0x54;image[34]=0xcd;image[35]=0xab;
 std::memcpy(image+productOffset,kOtaProduct,sizeof(kOtaProduct));
 updateDigest(data);
 return data;
}
#ifdef LH_RUST_CONFIG
void checkOtaState(){
 // Cover every combination, even transient states during cancel and commit.
 for(unsigned mask=0;mask<2048;++mask){
  auto bit=[mask](unsigned i){return (mask & (1u<<i))!=0;};
  OtaState s{bit(0),bit(1),bit(2),bit(3)};
  bool started=bit(4),paused=bit(5),active=bit(6),restarting=bit(7);
  bool portal=bit(8),open=bit(9),pending=bit(10);
  bool busy=s.uploading||s.candidate||s.succeeded;
  assert(lh_ota_can_cancel(s)==!busy);
  assert(lh_ota_ready(s,active)==(s.prepared&&!active&&!busy));
  // sameOtaOwner already requires a prepared reservation in the adapter.
  bool allowed=s.prepared && !(busy||started||!paused||active||restarting||portal||open||pending);
  assert(lh_ota_can_switch(s,started,paused,active,restarting,portal,open||pending)==allowed);
  for(uint32_t start:{0u,UINT32_MAX-30000u}){
   for(uint32_t elapsed:{0u,59999u,60000u,60001u}){
    bool expired=s.prepared&&!s.uploading&&!s.succeeded&&elapsed>=60000u;
    assert(lh_ota_expired(s,start+elapsed,start)==expired);
   }
  }
 }
 std::cout<<"OTA readiness, cancellation, timeout and switching: 2048 states passed.\n";
}
#endif
int main(){
#ifdef LH_RUST_CONFIG
 checkOtaState();
#endif
 // A correct digest alone must not authorize an image without the marker.
 for(bool complete:{false,true}){
  FakeIO io;OtaReceiver<FakeIO> r(io);auto bytes=file();
  std::memset(bytes.data()+64+299,0,sizeof(kOtaProduct));
  const size_t n=sizeof(kOtaProduct)-1;
  auto* tail=bytes.data()+bytes.size()-n;
  std::memset(tail-4,'L',4);
  std::memcpy(tail,kOtaProduct,complete?n:n-1);
  updateDigest(bytes);
  for(auto& byte:bytes)assert(!r.feed(&byte,1,0x1e0000));
  assert((r.finish()==nullptr)==complete);
  assert(r.ready==complete && io.aborted!=complete);
 }
 // A completed marker must not bypass the length check on a later chunk.
 {
  FakeIO io;OtaReceiver<FakeIO> r(io);auto bytes=file();
  assert(!r.feed(bytes.data(),bytes.size(),0x1e0000));
  assert(r.feed(bytes.data(),1,0x1e0000)&&io.aborted&&io.data.size()==1000);
  r.reset();auto without=file();
  std::memset(without.data()+64+299,0,sizeof(kOtaProduct));updateDigest(without);
  assert(!r.feed(without.data(),without.size(),0x1e0000)&&r.finish()&&!r.ready);
 }
 // Split the product marker across the first two C3 upload buffers.
 for(size_t split=1;split<sizeof(kOtaProduct)-1;++split){
  FakeIO io;OtaReceiver<FakeIO> r(io);auto bytes=file(512-kOtaHeaderSize-split);
  assert(!r.feed(bytes.data(),512,0x1e0000)&&r.started&&!r.ready);
  assert(!r.feed(bytes.data()+512,512,0x1e0000)&&!r.ready);
  assert(!r.feed(bytes.data()+1024,bytes.size()-1024,0x1e0000));
  assert(!r.finish()&&r.ready);
 }
 for(size_t chunk:{1U,2U,19U,63U,64U,65U,256U,287U,288U,351U,352U,353U,511U,512U,513U,768U,1436U,2048U}){
  FakeIO io;OtaReceiver<FakeIO> r(io);auto bytes=file();
  for(size_t i=0;i<bytes.size();i+=chunk)assert(!r.feed(bytes.data()+i,std::min(chunk,bytes.size()-i),0x1e0000));
  assert(!r.finish()&&r.ready&&r.started);assert(io.data==std::vector<uint8_t>(bytes.begin()+64,bytes.end()));
  // Validation never selects a boot slot. Explicit abort still works after file-end.
  r.abort();assert(io.aborted&&!r.started&&!r.ready);
 }
 for(unsigned kind=0;kind<6;++kind){
  FakeIO io;OtaReceiver<FakeIO> r(io);auto bytes=file();
  if(kind==0)bytes.back()^=1; // digest
  if(kind==1)bytes.resize(bytes.size()-1); // short payload
  if(kind==2)bytes.push_back(1); // trailing bytes
  if(kind==3)bytes[64+12]=5; // wrong chip before writer start
  if(kind==4)std::memset(bytes.data()+64+299,0,sizeof(kOtaProduct));
  if(kind==5)io.failWrite=true;
  const char* error=r.feed(bytes.data(),bytes.size(),0x1e0000);if(!error)error=r.finish();assert(error&&!r.started&&!r.ready);
  if(kind==3)assert(!io.begun);
 }
 FakeIO io;OtaReceiver<FakeIO> r(io);auto bytes=file();assert(!r.feed(bytes.data(),200,0x1e0000)&&!io.begun);r.abort();r.reset();
 assert(!r.feed(bytes.data(),bytes.size(),0x1e0000)&&!r.finish());r.committed();assert(!r.started&&!r.ready&&!io.aborted);
 std::cout<<"Production OTA receiver passed arbitrary chunking, prefix-before-write, length/digest/product checks, write failures and abort after file end.\n";
}
