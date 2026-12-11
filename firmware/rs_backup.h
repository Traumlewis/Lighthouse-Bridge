#pragma once

// An imported snapshot is stored in the same NVS record as the stations so
// its labels and GPIO bindings become active together at boot.
bool bundledSettings = false;

void writeButtonBindings(JsonArray records, const ButtonBinding* bindings) {
  for (unsigned i=0; i<2; ++i) {
    auto item=records.createNestedObject();
    item["pin"]=bindings[i].pin;
    item["action"]=bindings[i].action==ButtonAction::AllOn ? "all_on" :
                   bindings[i].action==ButtonAction::AllOff ? "all_off" : "disabled";
  }
}

template<class Writer> bool streamBridgeSettings(Writer& writer, const StationConfig* stations,
    uint32_t counter, const char* owner, const char* device, const ButtonBinding* buttons, bool storage) {
  StaticJsonDocument<JSON_OBJECT_SIZE(4)+JSON_ARRAY_SIZE(2)+2*JSON_OBJECT_SIZE(2)> header;
  if (storage) header["next_id"]=counter;
  else header["version"]=1;
  header["room_name"]=owner;
  header["device_name"]=device;
  writeButtonBindings(header.createNestedArray("buttons"),buttons);
  return !header.overflowed() && streamStationRecord(writer,header,stations,storage);
}

bool saveBridgeSettings(const StationConfig* stations, uint32_t counter, const char* owner,
                         const char* device, const ButtonBinding* buttons) {
  String saved;
  return makeConfigString(saved,[&](auto& writer) {
    return streamBridgeSettings(writer,stations,counter,owner,device,buttons,true);
  }) && writeConfigNvsString("lhbridge","stations",saved);
}

bool loadBundledSettings() {
  const String saved=prefs.getString("stations","");
  if (!saved.length()) return false;
  StaticJsonDocument<128> filter;
  filter["device_name"]=true;
  filter["room_name"]=true;
  filter["buttons"]=true;
  StaticJsonDocument<384> doc;
  if (deserializeJson(doc,saved,DeserializationOption::Filter(filter))) return false;
  ButtonBinding restored[2];
  const char* owner=doc["room_name"];
  const char* device=doc["device_name"];
  if (!owner || !device || (*owner && !validRoomName(owner)) || (*device && !validDeviceName(device))) return false;
  // A raw flash move to another board cannot enable unsupported pins.
  if (parseButtons(doc["buttons"],restored))
    for (unsigned i=0;i<2;++i) gpioButtons[i]=restored[i];
  roomName=owner;
  customDeviceName=device;
  return true;
}

bool backupString(JsonVariantConst field) {
  return field.is<const char*>() && field.as<JsonString>().size()==strlen(field.as<const char*>());
}

void configureBackupRoutes() {
  server.on("/api/configuration-backup",HTTP_GET,[]{
    if (!authenticated(true)) return;
    if (!servicesStarted || restartPending || otaPrepared || portalRequested) { fail(409,"BLE_BUSY"); return; }
    auto render=[&](auto& writer) {
      return streamBridgeSettings(writer,configs,0,roomName.c_str(),customDeviceName.c_str(),gpioButtons,false);
    };
    CountSink count; JsonStreamWriter counter(count);
    if (!render(counter)) { fail(503,"OUT_OF_MEMORY"); return; }
    server.sendHeader("Cache-Control","no-store");server.setContentLength(count.size);
    server.send(200,"application/json; charset=utf-8","");
    JsonHttpSink sink; JsonStreamWriter writer(sink);
    if (!render(writer)) server.client().stop();
  });
  server.on("/api/configuration-backup",HTTP_POST,[]{
    if (!authenticated(true) || !sameOriginJson()) return;
    if (!servicesStarted || blePaused || restartPending || otaPrepared || portalRequested) { fail(409,"BLE_BUSY"); return; }
    StationConfig next[kStations];
    uint32_t counter=nextHueId;
    std::string error;
    char ownerName[65], deviceName[33];
    ButtonBinding buttons[2]{gpioButtons[0],gpioButtons[1]};
    {
      String body=server.takePlainBody();
      if (body.length()>8192) { fail(413,"REQUEST_TOO_LARGE"); return; }
      DynamicJsonDocument doc(kConfigRequestCapacity+JSON_OBJECT_SIZE(6)+JSON_ARRAY_SIZE(2)+2*JSON_OBJECT_SIZE(2));
      if (!doc.capacity()) { fail(503,"OUT_OF_MEMORY"); return; }
      if (deserializeJson(doc,body.begin()) || !doc.is<JsonObject>() || doc.size()!=6 ||
          !doc["version"].is<unsigned>() || doc["version"]!=1 || !doc["confirm"].is<bool>() || !doc.containsKey("buttons") ||
          !backupString(doc["room_name"]) || !backupString(doc["device_name"])) { fail(400,"BACKUP_INVALID"); return; }
      const char* owner=doc["room_name"];
      const char* device=doc["device_name"];
      if (*owner && !validRoomName(owner)) { fail(400,"ROOM_NAME_INVALID"); return; }
      if (*device && !validDeviceName(device)) { fail(400,"DEVICE_NAME_INVALID"); return; }
      if (!doc["buttons"].isNull() && !parseButtons(doc["buttons"],buttons)) {
        fail(400,"BUTTON_CONFIG_INVALID"); return;
      }
      const auto list=doc["stations"].as<JsonArray>();
      if (list.isNull() || list.size()>kStations) { fail(400,"CONFIG_LIMIT"); return; }
      for (auto item : list) {
        if (!item.is<JsonObject>() || !backupString(item["name"]) || !backupString(item["mac"]) ||
            (item.containsKey("bsid") && !backupString(item["bsid"]))) { fail(400,"BACKUP_INVALID"); return; }
        item.remove("id"); // Local IDs and Matter identities belong to the target.
        char mac[18]{};
        const char* rawMac=item["mac"];
        if (*rawMac && !normalizeMac(rawMac,mac)) { fail(400,"CONFIG_MAC"); return; }
        uint32_t bsid=0;
        const char* rawBsid=item["bsid"]|"";
        if (*rawBsid && !parseBsid(rawBsid,bsid)) { fail(400,"CONFIG_BSID"); return; }
        if (!item.containsKey("bsid")) item["bsid"]="";
        for (const auto& current : configs) {
          if (!current.id || strcmp(current.mac,mac) || current.bsid!=bsid ||
              (!*mac && strcmp(current.name,item["name"]))) continue;
          item["id"]=current.id;
          break;
        }
      }
      if (doc.overflowed()) { fail(503,"OUT_OF_MEMORY"); return; }
      if (!parseStationList(list,next,configs,counter,false,false,error)) { fail(400,error.c_str()); return; }
      if (!doc["confirm"].as<bool>()) {
        StaticJsonDocument<64> response;response["valid"]=true;sendJson(200,response);return;
      }
      strcpy(ownerName,owner);strcpy(deviceName,device);
    }
    {
      Lock lock;
      if (occupied(false)) { fail(409,"BLE_BUSY"); return; }
      if (!matterPrepareConfiguration(next,error)) { fail(503,error.c_str()); return; }
      if (!saveBridgeSettings(next,counter,ownerName,deviceName,buttons)) { fail(503,"SAVE_FAILED"); return; }
      blePaused=true;matterReady=false;matterError="RESTARTING";restartPending=true;restartAt=millis();
    }
    StaticJsonDocument<64> response;response["restarting"]=true;sendJson(202,response);
    restartAt=millis();
  });
}
