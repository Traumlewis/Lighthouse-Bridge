#pragma once
#include <cstring>
namespace bridge {
enum class NetworkMode { Home, Local };
#ifdef LH_RUST_CONFIG
enum class NetworkStart : unsigned char { Home, Local, Setup };
extern "C" NetworkStart lh_network_start(bool,bool);
extern "C" bool lh_local_mode(const char*);
#endif
inline NetworkMode storedNetworkMode(const char* value) {
#ifdef LH_RUST_CONFIG
  return lh_local_mode(value) ? NetworkMode::Local : NetworkMode::Home;
#else
  return value && !std::strcmp(value,"local") ? NetworkMode::Local : NetworkMode::Home;
#endif
}
inline const char* networkModeName(NetworkMode mode) { return mode == NetworkMode::Local ? "local" : "home"; }
// One atomic NVS string; never rewrite Wi-Fi credentials, authentication or fabrics.
// The caller changes/restarts the running network only after this succeeds.
template<class Store> bool saveNetworkMode(Store& store,NetworkMode mode) {
  const char* value = networkModeName(mode);
  return store.putString("wifi_mode",value) == std::strlen(value);
}
// A temporary setup reboot never changes the saved home/local choice.
template<class Store> bool requestWifiSetup(Store& store) {
  return store.putBool("wifi_setup",true) == 1;
}
template<class Store> bool consumeWifiSetup(Store& store,bool& requested) {
  requested = false;
  if (!store.getBool("wifi_setup",false)) return true;
  if (store.putBool("wifi_setup",false) != 1) return false;
  requested = true;
  return true;
}
}
