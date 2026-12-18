#pragma once
#include <esp_image_format.h>
#include "ota_slot.h"
#include "slot_identity.h"

const esp_partition_t* verifiedSlot(SlotVersion& version) {
  const auto* slot = esp_ota_get_next_update_partition(nullptr);
  if (!slot || slot == esp_ota_get_running_partition() || slot->size != 0x1e0000) return nullptr;
  esp_ota_img_states_t state;
  const auto err = esp_ota_get_state_partition(slot, &state);
  if (err == ESP_OK && state != ESP_OTA_IMG_VALID && state != ESP_OTA_IMG_UNDEFINED) return nullptr;
  if (err != ESP_OK && err != ESP_ERR_NOT_FOUND) return nullptr;
  const esp_partition_pos_t pos = {slot->address, slot->size};
  esp_image_metadata_t meta{};
  meta.start_addr = slot->address;
  if (esp_image_verify(ESP_IMAGE_VERIFY_SILENT, &pos, &meta) != ESP_OK ||
      meta.image_len > slot->size) return nullptr;
  auto read = [slot](uint32_t offset, uint8_t* buf, unsigned len) {
    return esp_partition_read(slot,offset,buf,len) == ESP_OK;
  };
  if (!readSlotVersion(read, meta.image_len, LH_SLOT_PREFIX, legacyDashboards, version) ||
      !strcmp(version.text,LH_FIRMWARE_VERSION)) return nullptr;
  return slot;
}

void slotStatus() {
#ifndef LH_NATIVE_IDF
  if (!authenticated(true)) return;
#endif
  StaticJsonDocument<160> doc;
  doc["current"] = LH_SLOT_PREFIX LH_FIRMWARE_VERSION;
  SlotVersion version;
  if (!otaPrepared && !restartPending && verifiedSlot(version)) doc["previous"] = version.text;
  sendJson(200,doc);
}

void switchSlot() {
#ifndef LH_NATIVE_IDF
  if (!authenticated(true) || !sameOriginJson()) return;
#endif
  if (!sameOtaOwner()) { fail(403,"LOGIN_REQUIRED"); return; }
  StaticJsonDocument<128> request;
  if (!readBody(request)) return;
  if (!lh_ota_can_switch(otaState(), otaStream.started, blePaused, bleActive, restartPending,
                         portalRequested, matterWindowOpen || matterWindowPending)) {
    fail(409,"BLE_BUSY"); return;
  }
  SlotVersion version;
  const auto* slot = verifiedSlot(version);
  if (!slot || request["version"] != version.text || esp_ota_set_boot_partition(slot) != ESP_OK) {
    cancelOta("OTA_UNAVAILABLE"); fail(409,"OTA_UNAVAILABLE"); return;
  }
  otaSucceeded = true;
  otaOwner = otaToken = "";
  restartPending = true;
  StaticJsonDocument<48> reply; reply["restarting"] = true; sendJson(200,reply);
  restartAt = millis();
}
