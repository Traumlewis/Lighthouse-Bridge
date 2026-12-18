#pragma once
#include "bridge_json.h"
#include <cstring>
#include <cstdint>

namespace bridge {
#ifdef LH_RUST_CONFIG
struct LoginLimit { uint32_t failures=0, since=0; };
extern "C" bool lh_username(const char*);
extern "C" bool lh_login_blocked(LoginLimit*,uint32_t);
extern "C" void lh_login_result(LoginLimit*,bool,uint32_t);
extern "C" bool lh_session_fresh(uint32_t,uint32_t);
extern "C" uint8_t lh_session_slot(uint32_t,const uint32_t*,uint8_t);
extern "C" int8_t lh_session_match(uint32_t,const uint32_t*,uint8_t);
extern "C" uint8_t lh_account_options(uint8_t,bool,const char*,uint8_t,bool,bool*);
inline uint8_t accountFlag(JsonVariantConst input, const char* key) {
  if (!input.containsKey(key)) return 0;
  if (!input[key].is<bool>()) return 3;
  return input[key].as<bool>() ? 2 : 1;
}
inline uint8_t accountOptions(JsonVariantConst input, bool previous, bool& enabled,
                              const char*& name, bool& remembered) {
  const auto flag = accountFlag(input, "username_enabled");
  const char* value = input["username"].as<const char*>();
  const auto error = lh_account_options(flag, input.containsKey("username"), value,
                                        accountFlag(input,"remember_session"), previous, &remembered);
  if (!error) {
    enabled = flag == 2;
    name = enabled ? value : "";
  }
  return error;
}
extern "C" bool lh_next_session(const char*,size_t,size_t*,size_t*,size_t*);
#endif
// Optional login name: a bounded ASCII identifier, never HTML or a credential URL.
inline bool validWebUsername(const char* value) {
#ifdef LH_RUST_CONFIG
  return lh_username(value);
#else
  if (!value || !*value || std::strlen(value) > 32) return false;
  for (const unsigned char* p = reinterpret_cast<const unsigned char*>(value); *p; ++p)
    if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
          (*p >= '0' && *p <= '9') || *p == '-' || *p == '_' || *p == '.')) return false;
  return true;
#endif
}
inline const char* storedWebUsername(JsonVariantConst input) {
  return input["username"] | "";
}
inline bool parseWebUsername(JsonVariantConst input, bool& enabled, const char*& name) {
  if (!input["username_enabled"].is<bool>()) return false;
  enabled = input["username_enabled"].as<bool>();
  name = "";
  if (input.containsKey("username") && !input["username"].is<const char*>()) return false;
  if (enabled) {
    name = input["username"].as<const char*>();
    if (!validWebUsername(name)) return false;
  }
  return true;
}
} // namespace bridge
