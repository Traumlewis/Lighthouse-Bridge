#pragma once
#include <stddef.h>
#include <stdint.h>

// Borrowed synchronously by firmware/rust/src/serial.rs.
struct SerialLine { uint8_t data[21],used; };
struct SerialDevice { const char *key,*ssid,*url; bool connected,password,local; };
struct SerialWifi {
  uint32_t mode;
  int32_t error,auth,cipher;
  uint32_t channel,clients,joins,leaves,reason,free,largest;
  bool setup,key,name,pmf;
};
struct SerialStation {
  uint32_t id;
  int32_t raw;
  uint32_t ms;
  const char* command;
  char name[41];
  bool reachable;
};
struct SerialMatter {
  const char *bridge,*phase,*windowError,*error,*code;
  uint32_t quiet,uptime,count;
  bool local,connected,ready,paired,open,pending;
  SerialStation rows[16];
};
static_assert(sizeof(SerialLine)==22 && sizeof(SerialWifi)==48,"USB ABI");
static_assert(sizeof(void*)!=4 || (sizeof(SerialStation)==60 && offsetof(SerialMatter,rows)==40),"USB station ABI");
extern "C" uint8_t lh_serial_byte(SerialLine*,uint8_t);
extern "C" bool lh_serial_json(uint8_t,const char*,const void*,void*,bool (*)(void*,const uint8_t*,size_t));
