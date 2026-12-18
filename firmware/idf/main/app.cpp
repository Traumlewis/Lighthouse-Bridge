#include "main.cpp"
extern "C" void app_main() {
  ESP_ERROR_CHECK(nvs_flash_init());
#if defined(ARDUINO_XIAO_ESP32C6)
  // Match Seeed initVariant: enable antenna switch, select onboard antenna.
  for (auto pin : {GPIO_NUM_3, GPIO_NUM_14}) {
    ESP_ERROR_CHECK(gpio_set_level(pin, 0));
    ESP_ERROR_CHECK(gpio_set_direction(pin, GPIO_MODE_OUTPUT));
  }
#endif
  setup();
  // An OTA from an Arduino bootloader may be pending verification.
  // Wait for the setup portal or dashboard to start before confirming.
  esp_ota_img_states_t state;
  const auto *running = esp_ota_get_running_partition();
  bool pending = esp_ota_get_state_partition(running, &state) == ESP_OK &&
                 state == ESP_OTA_IMG_PENDING_VERIFY;
  for (;;) {
    loop();
    if (pending && NetworkServer::listening) {
      ESP_ERROR_CHECK(esp_ota_mark_app_valid_cancel_rollback());
      pending = false;
    }
  }
}
