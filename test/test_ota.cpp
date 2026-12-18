#include "ota_slot.h"
#include <cassert>
#include <iostream>
using namespace bridge;
int main(){
 uint8_t bytes[64]={},digest[32];uint32_t length=0;
 memcpy(bytes,kOtaMagic,sizeof(kOtaMagic));bytes[25]=2;
 assert(parseOtaHeader(bytes,0x1e0000,length,digest)&&length==512);
 bytes[63]=1;assert(!parseOtaHeader(bytes,0x1e0000,length,digest));bytes[63]=0;
 bytes[20]=1;assert(!parseOtaHeader(bytes,0x1e0000,length,digest));bytes[20]=0;
 assert(!parseOtaHeader(bytes,400,length,digest));bytes[25]=0;assert(!parseOtaHeader(bytes,0x1e0000,length,digest));
 uint8_t image[288]={};image[0]=0xe9;image[32]=0x32;image[33]=0x54;image[34]=0xcd;image[35]=0xab;
 assert(classicEsp32Image(image));image[12]=5;assert(!classicEsp32Image(image));image[12]=0;image[32]=0;assert(!classicEsp32Image(image));
 uint8_t slot[3072]={};
 image[32]=0x32;image[23]=1;
 memcpy(slot,image,sizeof(image));
 const char* tag="0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
 LegacyDashboard known[]={{"0.1.68",tag}};
 auto match=[&](const char* board,const char* expected){
   SlotVersion version;
   auto read=[&](uint32_t pos,uint8_t* buf,unsigned size){
     assert(pos+size<=sizeof(slot));memcpy(buf,slot+pos,size);return true;
   };
   return readSlotVersion(read,sizeof(slot),board,known,version)&&!strcmp(version.text,expected);
 };
 strcpy(reinterpret_cast<char*>(slot+2046),"LH-SLOT:esp32:0.1.69");
 assert(!match("LH-SLOT:esp32:","0.1.69"));
 memcpy(slot+1022,kOtaProduct,sizeof(kOtaProduct));
 assert(match("LH-SLOT:esp32:","0.1.69"));
 assert(!match("LH-SLOT:esp32-key:","0.1.69"));
 for(unsigned offset=988;offset<=1025;++offset){
   memset(slot+960,0,128);
   memcpy(slot+offset,kOtaProduct,sizeof(kOtaProduct));
   assert(match("LH-SLOT:esp32:","0.1.69"));
 }
 SlotVersion partial;
 auto failLast=[&](uint32_t pos,uint8_t* buf,unsigned size){
   if(pos>=2048)return false;
   memcpy(buf,slot+pos,size);return true;
 };
 assert(!readSlotVersion(failLast,sizeof(slot),"LH-SLOT:esp32:",known,partial));
 slot[23]=0;assert(!match("LH-SLOT:esp32:","0.1.69"));slot[23]=1;
 memset(slot+2046,0,80);
 assert(!match("LH-SLOT:esp32:","0.1.68"));
 slot[2046]='"';memcpy(slot+2047,tag,64);slot[2111]='"';
 assert(match("LH-SLOT:esp32:","0.1.68"));
 // An explicit board marker takes precedence over a legacy dashboard.
 strcpy(reinterpret_cast<char*>(slot+400),"LH-SLOT:esp32:65535.65535.65535");
 assert(match("LH-SLOT:esp32:","65535.65535.65535"));
 strcpy(reinterpret_cast<char*>(slot+1500),"LH-SLOT:esp32:0.1.70");
 assert(!match("LH-SLOT:esp32:","65535.65535.65535"));
 memset(slot+400,0,48);memset(slot+1500,0,48);
 slot[2100]='z';assert(!match("LH-SLOT:esp32:","0.1.68"));
 assert(!slotVersionValid("1.2")&&!slotVersionValid("1.2.3a")&&!slotVersionValid("1.2.333333"));
 std::cout<<"OTA header, slot bounds and classic ESP32 application identity passed.\n";
}
