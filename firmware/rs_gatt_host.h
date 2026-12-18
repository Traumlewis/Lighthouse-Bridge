#pragma once

// One synchronous transaction at a time. A delayed NimBLE callback receives
// only a sequence number, never a pointer to a returned worker frame.
struct GattJob {
  uint16_t start = 0, end = 0, handle = 0, length = 0;
  uint8_t properties = 0;
  uint8_t* bytes = nullptr;
  uint16_t capacity = 0;
  bool single = false;
  int status = -1;
};

namespace gattHost {
static portMUX_TYPE guard = portMUX_INITIALIZER_UNLOCKED;
static GattJob* active = nullptr;
static uintptr_t sequence = 0;

static void* begin(GattJob& job) {
  job.status = -1;
  portENTER_CRITICAL(&guard);
  active = &job;
  if (!++sequence) ++sequence;
  portEXIT_CRITICAL(&guard);
  return reinterpret_cast<void*>(sequence);
}

template<class Accept>
static int deliver(void* token, int status, Accept accept) {
  portENTER_CRITICAL(&guard);
  if (!active || reinterpret_cast<uintptr_t>(token) != sequence) {
    portEXIT_CRITICAL(&guard);
    return BLE_HS_EDONE;
  }
  if (!status) status = accept(*active);
  if (status) {
    active->status = status == BLE_HS_EDONE ? 0 : status;
    active = nullptr;
  }
  portEXIT_CRITICAL(&guard);
  return status;
}

static int finish(GattJob& job, int rc) {
  const uint32_t started = millis();
  for (;;) {
    const bool expired = millis() - started >= 30000;
    portENTER_CRITICAL(&guard);
    if (rc || expired) active = nullptr;
    const int result = job.status;
    portEXIT_CRITICAL(&guard);
    if (rc) return rc;
    if (result >= 0) return result;
    if (expired) return BLE_HS_ETIMEOUT;
    vTaskDelay(1);
  }
}

static int service(uint16_t, const ble_gatt_error* e, const ble_gatt_svc* s, void* token) {
  return deliver(token, e->status, [s](GattJob& j) {
    if (!s) return BLE_HS_EINVAL;
    j.start = s->start_handle;
    j.end = s->end_handle;
    return BLE_HS_EDONE;
  });
}
static int characteristic(uint16_t, const ble_gatt_error* e, const ble_gatt_chr* c, void* token) {
  return deliver(token, e->status, [c](GattJob& j) {
    if (!c) return BLE_HS_EINVAL;
    j.handle = c->val_handle;
    j.properties = c->properties;
    return BLE_HS_EDONE;
  });
}
static int value(uint16_t, const ble_gatt_error* e, ble_gatt_attr* attr, void* token) {
  return deliver(token, e->status, [attr](GattJob& j) {
    if (!attr || !attr->om) return BLE_HS_EINVAL;
    const uint16_t n = OS_MBUF_PKTLEN(attr->om);
    if (n > j.capacity - j.length) return BLE_HS_EMSGSIZE;
    if (os_mbuf_copydata(attr->om, 0, n, j.bytes + j.length)) return BLE_HS_EINVAL;
    j.length += n;
    return j.single ? BLE_HS_EDONE : 0;
  });
}
static int written(uint16_t, const ble_gatt_error* e, ble_gatt_attr*, void* token) {
  return deliver(token, e->status, [](GattJob&) { return BLE_HS_EDONE; });
}

}
