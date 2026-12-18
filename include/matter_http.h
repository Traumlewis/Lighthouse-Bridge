#pragma once
#include "socket_write.h"
#include <errno.h>
#include <sys/socket.h>
#if defined(CONFIG_IDF_TARGET_ESP32C3)
#include <esp_heap_caps.h>
#endif
extern "C" int lh_rs_pump();

#ifdef LH_RUST_HTTP
#include "rs_http.h"
class MatterWebServer : public RustHttpServer {
#else
class MatterWebServer : public WebServer {
#endif
  uint32_t writeStarted = 0;
  bool writing = false;
  bool localPage = false;
#if defined(CONFIG_IDF_TARGET_ESP32C3)
  uint32_t pacedDmaMinimum = UINT32_MAX;
  uint32_t statusPollMs = 0;
  bool sendingStatus = false;
#endif
  struct Transport {
    NetworkClient& client;
    bool paced;
#if defined(CONFIG_IDF_TARGET_ESP32C3)
    uint32_t& dmaMinimum;
#endif
    int lastError;
    uint32_t now() { return millis(); }
    void pause() {
      lh_rs_pump();
      delay(paced ? 12 : 1);
    }
    int tryWrite(const uint8_t* data,size_t size) {
      if (client.fd() < 0) return 0;
#if defined(CONFIG_IDF_TARGET_ESP32C3)
      // Leave room for the Wi-Fi driver to allocate its next frame buffer.
      if (paced) {
        const uint32_t largest = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
        if (largest < dmaMinimum) dmaMinimum = largest;
        if (largest < 2048) { lastError = -1; return -1; }
      }
#endif
      const int count = ::send(client.fd(),data,size,MSG_DONTWAIT);
      lastError = count < 0 ? errno : 0;
      if (count >= 0) return count;
      return errno == EAGAIN || errno == ENOMEM || errno == ENOBUFS || errno == EINTR ? -1 : -2;
    }
  };
protected:
#ifndef LH_RUST_HTTP
  size_t _currentClientWrite(const char* bytes,size_t size) override {
    return writeBytes(reinterpret_cast<const uint8_t*>(bytes),size);
  }
  size_t _currentClientWrite_P(PGM_P bytes,size_t size) override { return _currentClientWrite(bytes,size); }
public:
  explicit MatterWebServer(uint16_t port) : WebServer(port) {}
#else
public:
  explicit MatterWebServer(uint16_t port) : RustHttpServer(port) {}
#endif
  void handleClient() {
    writing = false;
    localPage = false;
#if defined(CONFIG_IDF_TARGET_ESP32C3)
    pacedDmaMinimum = UINT32_MAX;
#endif
#ifdef LH_RUST_HTTP
    RustHttpServer::handleClient();
#else
    WebServer::handleClient();
#endif
  }
#if defined(CONFIG_IDF_TARGET_ESP32C3)
  uint32_t minimumPacedDmaBlock() const { return pacedDmaMinimum; }
  void beginStatus() {
    lh_rs_pump();
    statusPollMs = millis();
    sendingStatus = true;
  }
  void endStatus() { sendingStatus = false; }
#endif
  void beginDashboard(bool local) { localPage = local; }
  size_t requestBodySize() const { return _clientContentLength; }
  bool receivingRawBody() const { return bool(_currentRaw); }
  void clearResponseHeaders() { _clearResponseHeaders(); }
  size_t writeBytes(const uint8_t* bytes,size_t size,bool paced = false) {
    if (_currentClient.fd() < 0) return 0;
#if defined(CONFIG_IDF_TARGET_ESP32C3)
    // Coalesce two 12 ms status chunks. Socket backpressure still polls
    // on every pause, and the foreground loop polls after handleClient.
    if (!sendingStatus || millis() - statusPollMs >= 24) {
      lh_rs_pump();
      if (sendingStatus) statusPollMs = millis();
    }
#else
    lh_rs_pump();
#endif
    if (!writing) { writing = true; writeStarted = millis(); }
    Transport transport{_currentClient,paced
#if defined(CONFIG_IDF_TARGET_ESP32C3)
                        ,pacedDmaMinimum
#endif
                        ,0};
    bridge::WriteFailure failure;
    const size_t sent = bridge::writeSocketBody(transport,bytes,size,writeStarted,paced ? 768 : 256,localPage,&failure);
    if (sent != size) {
      _currentClient.stop();
#ifdef LH_RUST_HTTP
      static const char* const reasons[] = {"unknown","deadline","idle","closed","socket"};
      Serial.printf("HTTP incomplete: reason=%s last_errno=%d dma_wait=%u local_page=%u sent=%u/%u elapsed_ms=%u\n",
                    reasons[unsigned(failure)],transport.lastError < 0 ? 0 : transport.lastError,
                    unsigned(transport.lastError<0),unsigned(localPage),unsigned(sent),unsigned(size),
                    unsigned(millis()-writeStarted));
#endif
    }
    return sent;
  }
#ifndef LH_RUST_HTTP
  // Use the pinned WebServer's protected request arguments without copying the
  // full JSON body. The returned String owns it until zero-copy parsing ends.
  String takePlainBody() {
    for (int i = 0; i < _currentArgCount; ++i)
      if (_currentArgs[i].key == "plain") return std::move(_currentArgs[i].value);
    return String();
  }
#endif
};
