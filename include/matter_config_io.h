#pragma once
struct ConfigStringSink {
  String& value;
  size_t write(const uint8_t* data,size_t size) {
    const size_t before = value.length();
    value.concat(reinterpret_cast<const char*>(data),size);
    return value.length()-before;
  }
};
bool makeJsonRecord(String& value,const JsonDocument& doc) {
  if (doc.overflowed() || !value.reserve(measureJson(doc))) return false;
  ConfigStringSink sink{value}; JsonStreamWriter writer(sink);
  return writeJsonDocument(doc,writer);
}
template<class Render> bool makeConfigString(String& value,Render render) {
  CountSink count; JsonStreamWriter counter(count);
  if (!render(counter) || !value.reserve(count.size)) return false;
  ConfigStringSink sink{value}; JsonStreamWriter writer(sink);
  return render(writer) && value.length() == count.size;
}

inline bool writeConfigNvsString(const char* nameSpace, const char* key, const String& value) {
  nvs_handle_t handle;
  const char* phase = "open";
  esp_err_t result = nvs_open(nameSpace, NVS_READWRITE, &handle);
  if (result == ESP_OK) {
    phase = "set";
    result = nvs_set_str(handle, key, value.c_str());
    if (result == ESP_OK) {
      phase = "commit";
      result = nvs_commit(handle);
    }
    nvs_close(handle);
  }
  if (result != ESP_OK) {
    Serial.printf("Config save: nvs_key=%s, phase=%s, error=%s, code=0x%x, value_bytes=%u\n",
                  key, phase, esp_err_to_name(result), static_cast<unsigned>(result),
                  static_cast<unsigned>(value.length()));
  }
  return result == ESP_OK;
}
