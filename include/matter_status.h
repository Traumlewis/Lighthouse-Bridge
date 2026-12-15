#pragma once
// Included after production state/auth and the Matter adapter are defined.
#if defined(CONFIG_IDF_TARGET_ESP32C3)
// Keep the snapshot frame off the stack during the initial Matter poll.
__attribute__((noinline))
#endif
void matterStatusRoute() {
  if (!authenticated()) return;
  const bool includeDiscovery = server.arg("discovery") != "0";
  const bool details = server.arg("details") != "0";
#if defined(CONFIG_IDF_TARGET_ESP32C3)
  StatusStationBuffer storage[kStations];
  static_assert(sizeof(storage) <= 1920, "Bound C3 status stack usage");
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
#if defined(CONFIG_IDF_TARGET_ESP32C3)
  StaticJsonDocument<JSON_OBJECT_SIZE(33)+256> header;
  if (server.arg("memory") == "1") {
    header["alloc_failures"] = lh_rs_allocation_failures();
    header["alloc_2312"] = lh_rs_failures_2312();
    header["alloc_dma"] = lh_rs_failures_dma();
    header["alloc_during_http"] = failuresDuringHttp;
    header["ble_memory_refusals"] = bleMemoryRefusals.load(std::memory_order_relaxed);
    header["dma_largest"] = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
    header["dma_free"] = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
    header["loop_stack_min"] = uxTaskGetStackHighWaterMark(nullptr);
    const uint32_t worker = bleStackFreeMin.load(std::memory_order_relaxed);
    if (worker != UINT32_MAX) header["ble_stack_min"] = worker;
  }
#else
  StaticJsonDocument<JSON_OBJECT_SIZE(24)+256> header;
#endif
  header["version"] = LH_FIRMWARE_VERSION; header["alexa_protocol"] = "matter";
  header["matter_ready"] = matterReady.load() && bleWorkerAvailable.load(); header["matter_paired"] = matterPaired.load();
  header["matter_error"] = matterError.load(); header["poll_interval_ms"] = 15000;
  header["max_stations"] = kStations;
  header["ble_worker_available"] = bleWorkerAvailable.load(); header["ble_startup_error"] = bleStartupError.load();
  header["ota_supported"] = esp_ota_get_next_update_partition(nullptr) != nullptr;
  header["ota_product"] = kOtaProduct; header["setup_ssid"] = apName;
  header["maintenance"] = view.maintenance; header["ip"] = bridgeAddress().toString();
  header["network_mode"] = usingLocalWifi() ? "local" : "home";
  header["hostname"] = hostname; header["wifi_connected"] = WiFi.status() == WL_CONNECTED;
  header["alexa_started"] = matterReady.load() && bleWorkerAvailable.load(); header["free_heap"] = ESP.getFreeHeap();
  header["largest_free_block"] = ESP.getMaxAllocHeap(); header["min_free_heap"] = ESP.getMinFreeHeap();
  header["free_data_heap"] = matterDataFree(); header["largest_data_block"] = matterDataLargest();
  header["uptime_ms"] = view.now; header["scanning"] = view.scanning;
  header["scan_finished_ms"] = view.scanFinishedMs; header["scan_truncated"] = view.foundTruncated;
  if (header.overflowed()) { fail(503,"OUT_OF_MEMORY"); return; }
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
