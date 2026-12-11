#pragma once
// Included after production state/auth and the Matter adapter are defined.
void matterStatusRoute() {
  if (!authenticated()) return;
  const bool includeDiscovery = server.arg("discovery") != "0";
  const bool details = server.arg("details") != "0";
  StatusSnapshot view;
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
  StaticJsonDocument<JSON_OBJECT_SIZE(24)+256> header;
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
    // Batch the larger debug reply to reduce socket writes. Keep the
    // same transport pacing, DMA guard and response deadline.
    JsonSinkRef target(sink);
    StatusWriter<JsonSinkRef,512> writer(target);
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
