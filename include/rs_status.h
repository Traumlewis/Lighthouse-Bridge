#pragma once
#include <cstddef>
#include <cstdint>

// Borrow the snapshot for a synchronous call. The sink may stop on a short
// write. No pointers survive the call and no C++ enum crosses the ABI.
struct RsStatusRow {
  const char *name, *mac, *offState, *requested, *error, *command;
  uint32_t id, bsid, lastReadAttempt, requestedMs, lastSent, observedMs;
  int32_t observed, bleError;
  uint8_t addressType, failures;
  bool compat, pending, busy, reachable, reading, queued, huePending, sent, confirmed;
};
using RsStatusSink = bool (*)(void*, const uint8_t*, size_t);
extern "C" bool lh_status_row(const RsStatusRow*, void*, RsStatusSink);
extern "C" bool lh_status_discovery(const char*, const char*, uint8_t, int32_t, void*, RsStatusSink);

template<class Writer> bool rsStatusWrite(void* ctx, const uint8_t* bytes, size_t count) {
  return static_cast<Writer*>(ctx)->write(bytes,count) == count;
}

// Query strings are consumed immediately. The header borrows stable values
// for both length calculation and transmission. Null memory omits diagnostics.
struct RsStatusOptions { bool discovery, details, memory; };
extern "C" RsStatusOptions lh_status_options(const char*, const char*, const char*);
struct RsStatusMemory {
  uint32_t failures, wifiFailures, dmaFailures, duringHttp, bleRefusals;
  uint32_t dmaLargest, dmaFree, loopMin, workerMin;
};
struct RsStatusHeader {
  const RsStatusMemory* memory;
  const char *version, *matterError, *bleError, *product, *ssid, *ip, *hostname;
  uint32_t maxStations, freeHeap, largestHeap, minHeap, freeData, largestData, uptime, scanFinished;
  bool matterReady, paired, worker, ota, maintenance, local, connected, scanning, truncated;
};
extern "C" bool lh_status_prefix(const RsStatusHeader*, void*, RsStatusSink);
