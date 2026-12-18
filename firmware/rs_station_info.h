#pragma once

// One transient result, shared by the worker and its private HTTP job.
struct StationInfo {
  char name[32], firmware[80], manufacturer[48], hardware[32], serialText[32];
  uint32_t model, serial;
  uint8_t channel;
  bool hasModel, hasSerial, v1;
};

StationInfo stationInfo{};

static_assert(sizeof(StationInfo) == 236 && offsetof(StationInfo, model) == 224 &&
              offsetof(StationInfo, v1) == 235, "Rust GATT layout");

#include "rs_gatt_host.h"

struct StationReader {
  GattJob* job;
  const char* mac;
  const uint8_t* bytes;
  int32_t error;
  uint16_t serviceId;
  uint8_t addressType, caps;
  bool selected;
};
extern "C" bool lh_reader_connect(void*, uint32_t, uint8_t);
extern "C" uint8_t lh_reader_select(void*, uint16_t);
extern "C" bool lh_reader_send(void*, const uint8_t*, size_t, bool);
extern "C" int32_t lh_reader_read(void*, uint16_t, const uint8_t**);
extern "C" int32_t lh_gatt_read(void*, bool, StationInfo*, bool (*)(void*, uint32_t, uint8_t),
                                int32_t (*)(void*, uint16_t, const uint8_t**));

extern "C" int32_t lh_gatt_write(void*, uint32_t, uint8_t, bool,
    bool (*)(void*, uint32_t, uint8_t), uint8_t (*)(void*, uint16_t),
    bool (*)(void*, const uint8_t*, size_t, bool), void (*)(void*, uint32_t),
    int32_t (*)(void*, uint16_t, const uint8_t**));

static int discoverAttribute(GattJob& j, uint16_t id, bool isService) {
  using namespace gattHost;
  const uint16_t conn = radioLink::handle.load();
  const bool custom = id == 0x1523 || id == 0x1524 || id == 0x1525 || id == 0x8421;
  ble_uuid128_t lighthouse = BLE_UUID128_INIT(0x24,0xd1,0xbc,0xea,0x5f,0x78,0x23,0x15,
                                             0xde,0xef,0x12,0x12,0x23,0x15,0,0);
  lighthouse.value[12] = uint8_t(id);
  lighthouse.value[13] = uint8_t(id >> 8);
  ble_uuid16_t standard = BLE_UUID16_INIT(id);
  const auto* uuid = custom ? &lighthouse.u : &standard.u;
  if (isService) return finish(j, ble_gattc_disc_svc_by_uuid(conn,uuid,service,begin(j)));
  return finish(j, ble_gattc_disc_chrs_by_uuid(conn,j.start,j.end,uuid,characteristic,begin(j)));
}
extern "C" int lh_att_service(GattJob* j, uint16_t id) {
  if (!id) { j->start=1; j->end=0xffff; return 0; }
  j->start=j->end=0;
  const int rc=discoverAttribute(*j,id,true);
  return rc || j->start ? rc : BLE_HS_ENOENT;
}
extern "C" int lh_att_field(GattJob* j, uint16_t id, uint8_t* caps) {
  j->handle=0;
  const int rc=discoverAttribute(*j,id,false);
  if (rc || !j->handle) return rc ? rc : BLE_HS_ENOENT;
  const auto props=j->properties;
  *caps=(props & BLE_GATT_CHR_PROP_READ ? 1 : 0) | (props & BLE_GATT_CHR_PROP_WRITE ? 2 : 0) |
        (props & BLE_GATT_CHR_PROP_WRITE_NO_RSP ? 4 : 0);
  return 0;
}
extern "C" int lh_att_send(GattJob* j, const uint8_t* bytes, size_t length, bool response) {
  using namespace gattHost;
  const auto conn=radioLink::handle.load();
  if (!response) return ble_gattc_write_no_rsp_flat(conn,j->handle,bytes,length);
  return finish(*j,ble_gattc_write_flat(conn,j->handle,bytes,length,written,begin(*j)));
}
extern "C" int lh_att_read(GattJob* j, bool single, uint16_t* len) {
  using namespace gattHost;
  const auto conn=radioLink::handle.load();
  j->single=single;
  j->length=0;
  const int rc=finish(*j,single ? ble_gattc_read(conn,j->handle,value,begin(*j)) :
                                 ble_gattc_read_long(conn,j->handle,0,value,begin(*j)));
  if (!rc) *len=j->length;
  return rc;
}
extern "C" uint32_t lh_gap_now() { return millis(); }
extern "C" void lh_gap_delay(uint32_t ms) { vTaskDelay(pdMS_TO_TICKS(ms) ? pdMS_TO_TICKS(ms) : 1); }
static void waitAttribute(void*, uint32_t ms) { lh_gap_delay(ms); }

static void writeStationInfo(JsonObject out) {
  out["type"] = stationInfo.v1 ? "Lighthouse V1" : "Lighthouse V2";
  if (stationInfo.name[0]) out["name"] = stationInfo.name;
  if (stationInfo.firmware[0]) out["firmware"] = stationInfo.firmware;
  if (stationInfo.channel) out["channel"] = stationInfo.channel;
  if (stationInfo.manufacturer[0]) out["manufacturer"] = stationInfo.manufacturer;
  if (stationInfo.hasModel) out["model"] = stationInfo.model;
  if (stationInfo.serialText[0]) out["serial"] = stationInfo.serialText;
  else if (stationInfo.hasSerial) out["serial"] = stationInfo.serial;
  if (stationInfo.hardware[0]) out["hardware"] = stationInfo.hardware;
}
