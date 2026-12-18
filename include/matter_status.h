#pragma once
// Included after production state/auth and the Matter adapter are defined.
#if defined(CONFIG_IDF_TARGET_ESP32C3)
// Keep the snapshot frame off the stack during the initial Matter poll.
__attribute__((noinline))
#endif
void matterStatusRoute() {
#ifndef LH_NATIVE_IDF
  if (!authenticated()) return;
#endif
  const auto options = lh_status_options(server.arg("discovery").c_str(),server.arg("details").c_str(),
#if defined(CONFIG_IDF_TARGET_ESP32C3)
                                         server.arg("memory").c_str());
#else
                                         nullptr);
#endif
  const bool includeDiscovery = options.discovery, details = options.details;
#if defined(CONFIG_IDF_TARGET_ESP32C3)
  StatusStationBuffer storage[kStations];
  // Native 64-bit tests have wider command pointers and alignment.
  static_assert(sizeof(storage) <= (sizeof(void*) == 8 ? 2048 : 1920), "Bound C3 status stack usage");
  StatusSnapshot view(storage);
#else
  StatusSnapshot view;
#endif
  {
    Lock lock;
    view.capture(configs,states,refreshRequested,found,includeDiscovery ? foundCount : 0,millis(),details);
    view.scanFinishedMs = scanFinishedMs;
    view.scanning = scanning || scanPending; view.foundTruncated = foundTruncated;
    view.maintenance = blePaused || portalRequested || otaPrepared;
  }
  if (!view.valid) {
    Serial.printf("Status snapshot allocation failed: free_8bit=%u, largest_8bit=%u\n",
                  matterDataFree(),matterDataLargest());
    fail(503,"OUT_OF_MEMORY"); return;
  }
  RsStatusHeader header{};
#if defined(CONFIG_IDF_TARGET_ESP32C3)
  RsStatusMemory memory;
  if (options.memory) {
    memory.failures = lh_rs_allocation_failures();
    memory.wifiFailures = lh_rs_failures_2312();
    memory.dmaFailures = lh_rs_failures_dma();
    memory.duringHttp = failuresDuringHttp;
    memory.bleRefusals = bleMemoryRefusals.load(std::memory_order_relaxed);
    memory.dmaLargest = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
    memory.dmaFree = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
    memory.loopMin = uxTaskGetStackHighWaterMark(nullptr);
    memory.workerMin = bleStackFreeMin.load(std::memory_order_relaxed);
    header.memory = &memory;
  }
#endif
  // Keep the IP string alive through both passes. Names are owned by the
  // foreground task and cannot change until the request finishes.
  const String ip = bridgeAddress().toString();
  header.version = LH_FIRMWARE_VERSION;
  header.matterReady = matterReady.load();
  header.paired = matterPaired.load();
  header.matterError = matterError.load();
  header.maxStations = kStations;
  header.worker = bleWorkerAvailable.load();
  header.bleError = bleStartupError.load();
  header.ota = esp_ota_get_next_update_partition(nullptr) != nullptr;
  header.product = kOtaProduct;
  header.ssid = apName.c_str();
  header.maintenance = view.maintenance;
  header.ip = ip.c_str();
  header.local = usingLocalWifi();
  header.hostname = hostname.c_str();
  header.connected = WiFi.status() == WL_CONNECTED;
  header.freeHeap = ESP.getFreeHeap();
  header.largestHeap = ESP.getMaxAllocHeap();
  header.minHeap = ESP.getMinFreeHeap();
  header.freeData = matterDataFree();
  header.largestData = matterDataLargest();
  header.uptime = view.now;
  header.scanning = view.scanning;
  header.scanFinished = view.scanFinishedMs;
  header.truncated = view.foundTruncated;
  CountSink count; JsonStreamWriter counter(count);
  if (!streamStatus(header,view,counter,true)) { view.clear(); fail(503,"OUT_OF_MEMORY"); return; }
#if defined(CONFIG_IDF_TARGET_ESP32C3)
  const HttpDmaSample dma;
#endif
  server.sendHeader("Cache-Control","no-store");
  server.setContentLength(count.size);
  server.send(200,"application/json; charset=utf-8","");
#if defined(CONFIG_IDF_TARGET_ESP32C3)
  JsonHttpSink sink(true);
#else
  JsonHttpSink sink;
#endif
  bool complete;
#if defined(CONFIG_IDF_TARGET_ESP32C3)
  if (details) {
    // Match the C3 paced socket chunk to avoid extra pauses on full replies.
    JsonSinkRef target(sink);
    StatusWriter<JsonSinkRef,768> writer(target);
    complete = streamStatus(header,view,writer,true);
  } else
#endif
  {
    JsonStreamWriter writer(sink);
    complete = streamStatus(header,view,writer,true);
  }
  if (!complete) server.client().stop();
#if defined(CONFIG_IDF_TARGET_ESP32C3)
  dma.report(details ? HttpDmaRoute::FullStatus : HttpDmaRoute::CompactStatus,count.size,complete);
#endif
}
