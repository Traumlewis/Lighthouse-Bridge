#pragma once
#include <atomic>
#include <memory>
#include <utility>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <fcntl.h>
#include <unistd.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include <driver/gpio.h>
#if CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG
#include <driver/usb_serial_jtag.h>
#include <driver/usb_serial_jtag_vfs.h>
#endif
#include <esp_event.h>
#include <esp_netif.h>
#include <esp_wifi.h>
#include <esp_mac.h>
#include <esp_timer.h>
#include <esp_random.h>
#include <esp_heap_caps.h>
#include <lwip/sockets.h>
#include <lwip/tcp.h>
#include <nvs_flash.h>
#include <esp_system.h>

using PGM_P = const char *;
#define PROGMEM
constexpr int LOW = 0, INPUT = 0, INPUT_PULLUP = 1;
inline void pinMode(int pin, int mode) {
  gpio_config_t c{};
  c.pin_bit_mask = 1ULL << pin;
  c.mode = GPIO_MODE_INPUT;
  c.pull_up_en = mode == INPUT_PULLUP ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE;
  gpio_config(&c);
}
inline int digitalRead(int pin) { return gpio_get_level(gpio_num_t(pin)); }
inline uint32_t millis() { return esp_timer_get_time() / 1000; }
inline void delay(uint32_t ms) { vTaskDelay(pdMS_TO_TICKS(ms)); }
inline void yield() { taskYIELD(); }
inline struct System {
  uint32_t getFreeHeap() { return esp_get_free_heap_size(); }
  uint32_t getMinFreeHeap() { return esp_get_minimum_free_heap_size(); }
  uint32_t getMaxAllocHeap() { return heap_caps_get_largest_free_block(MALLOC_CAP_8BIT); }
  void restart() { esp_restart(); }
} ESP;

#include "idf_text.h"
struct Print {
  void flush() { fflush(stdout); }
  int pending = -1;
  void begin(unsigned) {
#if CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG
    // Drain host packets while the foreground loop serves HTTP.
    usb_serial_jtag_driver_config_t cfg = USB_SERIAL_JTAG_DRIVER_CONFIG_DEFAULT();
    cfg.tx_buffer_size = 1024;
    if (usb_serial_jtag_is_driver_installed() || usb_serial_jtag_driver_install(&cfg) == ESP_OK)
      usb_serial_jtag_vfs_use_driver();
#endif
    fcntl(STDIN_FILENO, F_SETFL, O_NONBLOCK);
    setvbuf(stdout, nullptr, _IONBF, 0);
  }
  int available() {
    if (pending < 0) {
      uint8_t b;
      if (::read(STDIN_FILENO, &b, 1) == 1)
        pending = b;
    }
    return pending >= 0;
  }
  int read() { return std::exchange(pending, -1); }
  size_t write(const uint8_t *p, size_t n) { return fwrite(p, 1, n, stdout); }
  void print(const char *s) { fputs(s, stdout); }
  void println(const char *s = "") { puts(s); }
  void println(const String &s) { println(s.c_str()); }
  template <typename... T> void printf(const char *s, T... args) { ::printf(s, args...); }
};
inline Print Serial;

class NetworkClient {
  int sock = -1;

public:
  explicit NetworkClient(int fd = -1) : sock(fd) {}
  ~NetworkClient() { stop(); }
  NetworkClient(const NetworkClient &) = delete;
  NetworkClient &operator=(NetworkClient &&o) {
    stop();
    sock = std::exchange(o.sock, -1);
    return *this;
  }
  int fd() const { return sock; }
  void stop() {
    if (sock >= 0)
      ::close(std::exchange(sock, -1));
  }
  bool connected() const {
    char c;
    int n = recv(sock, &c, 1, MSG_DONTWAIT | MSG_PEEK);
    return n > 0 || (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK));
  }
};
class NetworkServer {
  int sock = -1;
  uint16_t port;

public:
  static inline bool listening = false;
  explicit NetworkServer(uint16_t p) : port(p) {}
  void begin() {
    sock = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in local{};
    local.sin_family = AF_INET;
    local.sin_port = htons(port);
    int one = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    if (sock < 0 || bind(sock, (sockaddr *)&local, sizeof(local)) || listen(sock, 4) ||
        fcntl(sock, F_SETFL, O_NONBLOCK) < 0)
      abort();
    listening = true;
  }
  NetworkClient accept() {
    int fd = ::accept(sock, nullptr, nullptr);
    if (fd >= 0) {
      int one = 1;
      setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
    }
    return NetworkClient(fd);
  }
};
#include "idf_radio.h"
