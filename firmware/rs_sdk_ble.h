#pragma once
// The ESP-IDF host owns its pools and task. One bridge worker uses one
// central connection at a time even on SDKs with larger configured pools.
#include <atomic>
#include <nimble/nimble_port.h>
#include <nimble/nimble_port_freertos.h>
#include <host/ble_hs.h>
#include <host/ble_gatt.h>
#include <host/ble_gap.h>
#include <host/util/util.h>
#include <services/gap/ble_svc_gap.h>
extern "C" void ble_store_config_init(void);
extern "C" bool btInUse(void) { return true; }
namespace bridgeBle {
static std::atomic<bool> ready{false};
static void task(void *) {
  nimble_port_run();
  nimble_port_freertos_deinit();
}
static bool init(const char *name) {
  ready = false;
  if (nimble_port_init() != ESP_OK)
    return false;
  ble_hs_cfg.reset_cb = [](int) { ready = false; };
  ble_hs_cfg.sync_cb = []() { ready = ble_hs_util_ensure_addr(0) == 0; };
  ble_hs_cfg.store_status_cb = ble_store_util_status_rr;
  ble_hs_cfg.sm_io_cap = BLE_HS_IO_NO_INPUT_OUTPUT;
  ble_hs_cfg.sm_bonding = 0;
  ble_hs_cfg.sm_mitm = 0;
  ble_hs_cfg.sm_sc = 0;
  ble_hs_cfg.sm_our_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
  ble_hs_cfg.sm_their_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
  ble_store_config_init();
#if CONFIG_BT_NIMBLE_ROLE_PERIPHERAL
  if (ble_svc_gap_device_name_set(name) != 0) {
    nimble_port_deinit();
    return false;
  }
#else
  (void)name; // Central-only builds have no local GAP name service.
#endif
  nimble_port_freertos_init(task);
  uint32_t start = millis();
  while (!ready && millis() - start < 5000)
    vTaskDelay(1);
  return ready;
}
static bool deinit() { return !nimble_port_stop() && !nimble_port_deinit(); }
} // namespace bridgeBle
