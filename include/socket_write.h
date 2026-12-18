#pragma once
#include <stddef.h>
#include <stdint.h>

namespace bridge {
// Transport.tryWrite returns positive progress, 0 for disconnect, -1 for a
// temporary shortage and -2 for a permanent error. No whole-body allocation.
enum class WriteFailure : uint8_t { None, Total, Idle, Closed, Socket };
#ifdef LH_RUST_CONFIG
struct HttpTransport {
  void* context;
  uint32_t (*now)(void*);
  int32_t (*send)(void*,const uint8_t*,size_t);
  void (*pause)(void*);
  bool localPage;
  WriteFailure failure;
};
extern "C" size_t lh_http_write(HttpTransport*,const uint8_t*,size_t,uint32_t,size_t);
#endif
template<class Transport> size_t writeSocketBody(Transport& transport, const uint8_t* data,
                                                size_t size, uint32_t started, size_t chunkSize = 256,
                                                bool localPage = false, WriteFailure* failure = nullptr) {
  if (failure) *failure = WriteFailure::None;
#ifdef LH_RUST_CONFIG
  HttpTransport io{
    &transport,
    [](void* p)->uint32_t { return static_cast<Transport*>(p)->now(); },
    [](void* p,const uint8_t* bytes,size_t n)->int32_t { return static_cast<Transport*>(p)->tryWrite(bytes,n); },
    [](void* p) { static_cast<Transport*>(p)->pause(); }, localPage, WriteFailure::None
  };
  const auto sent = lh_http_write(&io,data,size,started,chunkSize);
  if (failure) *failure = io.failure;
  return sent;
#else
  size_t sent = 0;
  uint32_t progress = transport.now();
  while (sent < size) {
    const uint32_t now = transport.now();
    if (now-started >= (localPage ? 10000u : 8000u)) {
      if (failure) *failure = WriteFailure::Total;
      break;
    }
    if (now-progress >= (localPage ? 5000u : 2500u)) {
      if (failure) *failure = WriteFailure::Idle;
      break;
    }
    const size_t count = size-sent < chunkSize ? size-sent : chunkSize;
    const int written = transport.tryWrite(data+sent,count);
    if (written > 0 && size_t(written) <= count) {
      sent += size_t(written); progress = transport.now();
    } else if (written != -1) {
      if (failure) *failure = written ? WriteFailure::Socket : WriteFailure::Closed;
      break;
    }
    if (sent == size) break;
    transport.pause();
  }
  return sent;
#endif
}
} // namespace bridge
