#pragma once
#ifdef LH_RUST_CONFIG
#include "rs_config.h"
#endif
#include "bridge_json.h"
#include <cstdint>
#include <cstring>

namespace bridge {
enum class DeviceAction { Restart, FactoryPreview, FactoryReset };
inline bool validResetKey(const char* value) {
  if (!value || std::strlen(value) != 24) return false;
#ifdef LH_RUST_CONFIG
  return lh_reset_key(value);
#else
  for (; *value; ++value) {
    if ((*value < '0' || *value > '9') && (*value < 'a' || *value > 'f')) return false;
  }
  return true;
#endif

}
inline bool resetPreviewFresh(uint32_t now, uint32_t shown) {
#ifdef LH_RUST_CONFIG
  return lh_preview_fresh(now,shown);
#else
  return now - shown < 300000;
#endif

}
inline const char* parseDeviceAction(JsonVariantConst input, DeviceAction& action) {
  if (!input.is<JsonObjectConst>() || !input["action"].is<const char*>()) return "MAINTENANCE_INVALID";
#ifdef LH_RUST_CONFIG
  const auto tag=input["action"].as<JsonString>();
  const auto key=input["reset_key"].as<JsonString>();
  const uint8_t result=lh_device_action(tag.c_str(),tag.size(),input.size(),
      input["confirm"].is<bool>() && input["confirm"].as<bool>(),
      key.size()==24 && validResetKey(key.c_str()));
  if(result==4)return "RESET_CONFIRM_REQUIRED";
  if(result==5)return "RESET_PREVIEW_REQUIRED";
  if(result>2)return "MAINTENANCE_INVALID";
  action=static_cast<DeviceAction>(result);return nullptr;
#else
  const char* value=input["action"];
  if(input["action"].as<JsonString>().size()!=std::strlen(value))return "MAINTENANCE_INVALID";
  if (!std::strcmp(value,"restart") && input.size()==1) { action=DeviceAction::Restart;return nullptr; }
  if (!std::strcmp(value,"factory_preview") && input.size()==1) { action=DeviceAction::FactoryPreview;return nullptr; }
  if (std::strcmp(value,"factory_reset")) return "MAINTENANCE_INVALID";
  if (!input["confirm"].is<bool>() || !input["confirm"].as<bool>()) return "RESET_CONFIRM_REQUIRED";
  if (input.size()!=3 || !input["reset_key"].is<const char*>() ||
      input["reset_key"].as<JsonString>().size()!=24 || !validResetKey(input["reset_key"])) {
    return "RESET_PREVIEW_REQUIRED";
  }
  action=DeviceAction::FactoryReset;return nullptr;
#endif

}
// A display label is data, not HTML or a DNS hostname. Bound UTF-8 bytes and
// reject control characters, overlong sequences, surrogates and invalid input.
inline bool validRoomName(const char* value) {
#ifdef LH_RUST_CONFIG
  return lh_valid_room_name(value);
#else
  if (!value) return false;
  const size_t size=std::strlen(value);
  if(!size||size>64)return false;
  bool visible=false;
  for(size_t i=0;i<size;){
    const uint8_t c=static_cast<uint8_t>(value[i++]);
    if(c<32||c==127)return false;
    if(c<128){if(c!=' ')visible=true;continue;}
    unsigned count;uint32_t code;
    if(c>=0xc2&&c<=0xdf){count=1;code=c&31;}
    else if(c>=0xe0&&c<=0xef){count=2;code=c&15;}
    else if(c>=0xf0&&c<=0xf4){count=3;code=c&7;}
    else return false;
    if(i+count>size)return false;
    for(unsigned j=0;j<count;++j){const uint8_t next=static_cast<uint8_t>(value[i++]);if((next&0xc0)!=0x80)return false;code=(code<<6)|(next&63);}
    if((count==1&&code<128)||(count==2&&code<0x800)||(count==3&&code<0x10000)||
       (code>=0xd800&&code<=0xdfff)||code>0x10ffff||(code>=0x80&&code<=0x9f))return false;
    visible=true;
  }
  return visible;
#endif
}
// The reset request is durable before scheduling a reboot. No erase happens in
// a running HTTP/BLE/Matter process, where other tasks could repopulate storage.
template<class Storage> bool prepareDeviceAction(DeviceAction action,Storage& storage) {
  return action!=DeviceAction::FactoryReset || storage.markFactoryReset();
}
template<class Storage> bool applyFactoryResetAtBoot(Storage& storage) {
#ifdef LH_RUST_CONFIG
  return lh_reset_boot(&storage,[](void* ctx,uint8_t op)->uint8_t {
    auto& store=*static_cast<Storage*>(ctx);
    bool requested=false;
    switch(op) {
      case 0: return store.resetRequested(requested) ? (requested ? 2 : 1) : 0;
      case 1: return store.deinitialize();
      case 2: return store.erase();
      case 3: return store.initialize();
      default: return 0;
    }
  });
#else
  bool requested=false;
  if(!storage.resetRequested(requested))return false;
  if(!requested)return true;
  return storage.deinitialize() && storage.erase() && storage.initialize();
#endif

}
inline bool maintenanceRestartReady(uint32_t now,uint32_t accepted,bool requireIdle,bool bleActive) {
#ifdef LH_RUST_CONFIG
  return lh_restart_ready(now,accepted,requireIdle,bleActive);
#else
  return now-accepted>=1500 && (!requireIdle || !bleActive);
#endif

}
} // namespace bridge
