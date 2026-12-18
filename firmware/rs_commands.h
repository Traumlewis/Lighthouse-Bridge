#pragma once
// Installed only after the session, JSON, queue and worker helpers are defined.
struct PowerPlan { int32_t slot; uint8_t target; bool configuredOff; };
enum class PowerResult : uint8_t { Accepted, InvalidState, InvalidStation, Legacy, InvalidJson };
enum class ScanPlan : uint8_t { Busy, Existing, Queue };
extern "C" PowerResult lh_power_json(const char*, size_t, int32_t, PowerPlan*);
extern "C" PowerResult lh_power_plan(const char*, const char*, int32_t, int32_t, PowerPlan*);
extern "C" ScanPlan lh_scan_plan(bool, bool, bool, bool);
extern "C" void lh_refresh(const bool*, bool*);
static_assert(kStations == 16 && sizeof(bool) == 1, "Rust refresh layout");
static_assert(uint8_t(Target::Sleep)==0 && uint8_t(Target::On)==1 &&
              uint8_t(Target::Standby)==2, "Rust target codes");

bool radioRequestAllowed() {
#ifndef LH_NATIVE_IDF
  if (!mutationAllowed()) return false;
#endif
  if (bleWorkerAvailable.load()) return true;
  fail(503,bleStartupError.load());
  return false;
}
void refreshRoute() {
  if (!radioRequestAllowed()) return;
  {
    Lock lock;
    bool configured[kStations];
    for (unsigned i=0;i<kStations;++i) configured[i] = configs[i].mac[0] != 0;
    lh_refresh(configured,refreshRequested);
  }
  radioAccepted();
}
template<class Text>
static __attribute__((noinline)) PowerResult legacyPower(const Text& body, PowerPlan& plan) {
  StaticJsonDocument<256> doc;
  if (strstr(body.c_str(),"\\u0000") || deserializeJson(doc,body)) return PowerResult::InvalidJson;
  JsonVariantConst state = doc["state"], station = doc["station"];
  return lh_power_plan(state.is<const char*>() ? state.as<const char*>() : nullptr,
                       station.is<const char*>() ? station.as<const char*>() : nullptr,
                       station.is<int>() ? station.as<int>() : 0, kStations, &plan);
}

void powerRoute() {
  if (!radioRequestAllowed()) return;
  PowerPlan plan{};
  {
    const auto& body = server.arg("plain");
    if (body.length() > 8192) { fail(413,"REQUEST_TOO_LARGE"); return; }
    if (memchr(body.c_str(),0,body.length())) { fail(400,"JSON_INVALID"); return; }
    auto result = lh_power_json(body.c_str(),body.length(),kStations,&plan);
    if (result == PowerResult::Legacy) result = legacyPower(body,plan);
    if (result == PowerResult::InvalidJson) { fail(400,"JSON_INVALID"); return; }
    if (result == PowerResult::InvalidState) { fail(400,"STATE_INVALID"); return; }
    if (result != PowerResult::Accepted) { fail(400,"STATION_INVALID"); return; }
  }
  if (!queueTarget(plan.slot,static_cast<Target>(plan.target),plan.configuredOff)) {
    fail(409,"NO_STATION"); return;
  }
  radioAccepted();
}
void scanRoute() {
  if (!radioRequestAllowed()) return;
  ScanPlan plan;
  {
    Lock lock;
    plan = lh_scan_plan(blePaused,otaPrepared,scanning,scanPending);
    if (plan == ScanPlan::Queue) scanPending = true;
  }
  if (plan == ScanPlan::Busy) { fail(409,"BLE_BUSY"); return; }
  if (plan == ScanPlan::Queue) Serial.println("BLE discovery: queued (read-only).");
  radioAccepted();
}
