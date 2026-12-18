#pragma once
#ifdef LH_NATIVE_IDF
#include "idf_bridge.h"
#else
#include <Arduino.h>
#endif
extern "C" {
bool lh_store_open(const char*,uint32_t*);
void lh_store_close(uint32_t);
bool lh_store_has(uint32_t,const char*);
bool lh_store_remove(uint32_t,const char*);
size_t lh_store_string(uint32_t,const char*,char*,size_t);
bool lh_store_put(uint32_t,const char*,const char*);
uint8_t lh_store_u8(uint32_t,const char*,uint8_t);
uint16_t lh_store_u16(uint32_t,const char*,uint16_t);
uint32_t lh_store_u32(uint32_t,const char*,uint32_t);
bool lh_store_put8(uint32_t,const char*,uint8_t);
bool lh_store_put16(uint32_t,const char*,uint16_t);
bool lh_store_put32(uint32_t,const char*,uint32_t);
}
class RustStore {
  uint32_t handle = 0;
  bool opened = false;
  struct Buffer : String {
    void finish(size_t n) { setLen(n); }
  };
public:
  RustStore() = default;
  RustStore(const RustStore&) = delete;
  RustStore& operator=(const RustStore&) = delete;
  ~RustStore() { end(); }
  bool begin(const char* name,bool readOnly) {
    if (opened || readOnly) return false;
    opened = lh_store_open(name,&handle);
    return opened;
  }
  void end() { if (opened) lh_store_close(handle); opened = false; }
  bool isKey(const char* k) { return opened && lh_store_has(handle,k); }
  bool remove(const char* k) { return opened && lh_store_remove(handle,k); }
  String getString(const char* k,const char* fallback) {
    size_t n = opened ? lh_store_string(handle,k,nullptr,0) : 0;
    Buffer value;
    if (!n || !value.reserve(n-1) || lh_store_string(handle,k,value.begin(),n)!=n)
      return String(fallback);
    value.finish(n-1);
    return std::move(static_cast<String&>(value));
  }
  size_t putString(const char* k,const char* v) {
    return opened && v && lh_store_put(handle,k,v) ? strlen(v) : 0;
  }
  size_t putString(const char* k,const String& v) { return putString(k,v.c_str()); }
  bool getBool(const char* k,bool v) { return opened ? lh_store_u8(handle,k,v)!=0 : v; }
  uint16_t getUShort(const char* k,uint16_t v) { return opened ? lh_store_u16(handle,k,v) : v; }
  uint32_t getUInt(const char* k,uint32_t v) { return opened ? lh_store_u32(handle,k,v) : v; }
  size_t putBool(const char* k,bool v) { return opened && lh_store_put8(handle,k,v) ? 1 : 0; }
  size_t putUShort(const char* k,uint16_t v) { return opened && lh_store_put16(handle,k,v) ? 2 : 0; }
  size_t putUInt(const char* k,uint32_t v) { return opened && lh_store_put32(handle,k,v) ? 4 : 0; }
};
