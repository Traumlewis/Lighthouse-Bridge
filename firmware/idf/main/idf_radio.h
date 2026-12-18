#pragma once
struct IPAddress {
  uint32_t addr;
  IPAddress(uint32_t a = 0) : addr(a) {}
  IPAddress(unsigned a, unsigned b, unsigned c, unsigned d)
      : addr(htonl(a << 24 | b << 16 | c << 8 | d)) {}
  operator uint32_t() const { return addr; }
  unsigned operator[](int i) const { return (ntohl(addr) >> (24 - i * 8)) & 255; }
  String toString() const {
    char buf[16];
    inet_ntop(AF_INET, &addr, buf, sizeof buf);
    return String(buf);
  }
};
constexpr int WL_CONNECTED = 3, WL_CONNECT_FAILED = 4;
constexpr int WIFI_SCAN_FAILED = -2, WIFI_SCAN_RUNNING = -1;
constexpr auto WIFI_STA = WIFI_MODE_STA, WIFI_AP = WIFI_MODE_AP, WIFI_AP_STA = WIFI_MODE_APSTA;
using arduino_event_id_t = wifi_event_t;
struct arduino_event_info_t {
  wifi_event_ap_stadisconnected_t wifi_ap_stadisconnected;
};
constexpr auto ARDUINO_EVENT_WIFI_AP_START = WIFI_EVENT_AP_START,
               ARDUINO_EVENT_WIFI_AP_STOP = WIFI_EVENT_AP_STOP,
               ARDUINO_EVENT_WIFI_AP_STACONNECTED = WIFI_EVENT_AP_STACONNECTED,
               ARDUINO_EVENT_WIFI_AP_STADISCONNECTED = WIFI_EVENT_AP_STADISCONNECTED;

enum class LinkEvent : uint8_t { GotIp, LostIp, Disconnected, Auto, Manual, ScanStart, ScanStop, Failed, Poll, StartSaved };
extern "C" uint8_t lh_network_event(LinkEvent,uint32_t);
extern "C" uint32_t lh_network_state();
extern "C" uint8_t lh_network_mode(bool,bool,bool);
extern "C" uint16_t lh_network_change(bool,bool,bool,bool,bool,bool,bool,bool);
extern "C" bool lh_network_submit(bool,bool,bool,bool);
extern "C" bool lh_network_persist(bool,void*,bool(*)(void*,uint8_t));

enum class RadioStep : uint8_t {
  Stop, SetMode, Start, ConfigureStation, Connect, StopDhcp, SetIp, StartDhcp,
  Ram, ConfigureAp, Ipv6, Disconnect
};
using RadioCall = bool (*)(void*, RadioStep, void*);
extern "C" bool lh_radio_sequence(uint8_t,void*,void*,RadioCall);
extern "C" void lh_radio_event(LinkEvent,uint32_t,void*,RadioCall,uint32_t(*)());

class Radio {
  esp_netif_t *sta = nullptr, *ap = nullptr;
  static bool sdk(void* ctx, RadioStep op, void* data) {
    auto& r = *static_cast<Radio*>(ctx);
    switch (op) {
      case RadioStep::Stop:
        esp_wifi_stop();
        r.link(LinkEvent::LostIp);
        return true;
      case RadioStep::SetMode: return esp_wifi_set_mode(*static_cast<wifi_mode_t*>(data)) == ESP_OK;
      case RadioStep::Start: return esp_wifi_start() == ESP_OK;
      case RadioStep::ConfigureStation: return esp_wifi_set_config(WIFI_IF_STA, static_cast<wifi_config_t*>(data)) == ESP_OK;
      case RadioStep::Connect: return esp_wifi_connect() == ESP_OK;
      case RadioStep::StopDhcp: return esp_netif_dhcps_stop(r.ap) == ESP_OK;
      case RadioStep::SetIp: return esp_netif_set_ip_info(r.ap, static_cast<esp_netif_ip_info_t*>(data)) == ESP_OK;
      case RadioStep::StartDhcp: return esp_netif_dhcps_start(r.ap) == ESP_OK;
      case RadioStep::Ram: return esp_wifi_set_storage(WIFI_STORAGE_RAM) == ESP_OK;
      case RadioStep::ConfigureAp: return esp_wifi_set_config(WIFI_IF_AP, static_cast<wifi_config_t*>(data)) == ESP_OK;
      case RadioStep::Ipv6: return r.enableIPv6();
      case RadioStep::Disconnect: return esp_wifi_disconnect() == ESP_OK;
    }
    return false;
  }
  void link(LinkEvent e) {
    lh_radio_event(e, millis(), this, sdk, []()->uint32_t { return millis(); });
  }
  void (*notify)(wifi_event_t, arduino_event_info_t) = nullptr;
  std::unique_ptr<wifi_ap_record_t[]> records;
  int count = WIFI_SCAN_FAILED;
  static void event(void *p, esp_event_base_t base, int32_t id, void *data) {
    auto &r = *static_cast<Radio *>(p);
    if (base == IP_EVENT) {
      if (id == IP_EVENT_STA_GOT_IP) r.link(LinkEvent::GotIp);
      if (id == IP_EVENT_STA_LOST_IP) r.link(LinkEvent::LostIp);
      return;
    }
    if (id == WIFI_EVENT_STA_DISCONNECTED) r.link(LinkEvent::Disconnected);
    if (id == WIFI_EVENT_SCAN_DONE) r.link(LinkEvent::ScanStop);
    arduino_event_info_t e{};
    if (id == WIFI_EVENT_AP_STADISCONNECTED)
      e.wifi_ap_stadisconnected = *static_cast<wifi_event_ap_stadisconnected_t *>(data);
    if (r.notify)
      r.notify(wifi_event_t(id), e);
  }
  IPAddress ip(esp_netif_t *net) {
    esp_netif_ip_info_t info{};
    if (net)
      esp_netif_get_ip_info(net, &info);
    return IPAddress(info.ip.addr);
  }

public:
  void onEvent(void (*handler)(wifi_event_t, arduino_event_info_t)) { notify = handler; }
  void setAutoReconnect(bool enable) { link(enable?LinkEvent::Auto:LinkEvent::Manual); }
  void startSavedJoin() { link(LinkEvent::StartSaved); }
  void poll() { if (lh_network_state()&4) link(LinkEvent::Poll); }
  void persistent(bool flash) {
    ESP_ERROR_CHECK(esp_wifi_set_storage(flash ? WIFI_STORAGE_FLASH : WIFI_STORAGE_RAM));
  }
  void setSleep(wifi_ps_type_t ps) {
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    sta = esp_netif_create_default_wifi_sta();
    ap = esp_netif_create_default_wifi_ap();
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, event, this));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, ESP_EVENT_ANY_ID, event, this));
    ESP_ERROR_CHECK(esp_wifi_set_ps(ps));
  }
  wifi_mode_t getMode() {
    wifi_mode_t mode = WIFI_MODE_NULL;
    esp_wifi_get_mode(&mode);
    return mode;
  }
  bool mode(wifi_mode_t m) {
    // Defer AP startup until credentials have been configured.
    // Stop a failed station before entering setup. Do not start a default
    // AP while the password and IP settings are still being prepared.
    const auto plan=lh_network_mode(getMode()==WIFI_STA,m==WIFI_AP_STA,m==WIFI_STA);
    return lh_radio_sequence(plan, this, &m, sdk);
  }
  bool setHostname(const char *name) { return esp_netif_set_hostname(sta, name) == ESP_OK; }
  bool enableIPv6() { return esp_netif_create_ip6_linklocal(sta) == ESP_OK; }
  bool softAPenableIPv6() { return esp_netif_create_ip6_linklocal(ap) == ESP_OK; }
  IPAddress localIP() { return ip(sta); }
  IPAddress softAPIP() { return ip(ap); }
  int status() const { return (lh_network_state()&1) ? WL_CONNECTED : 0; }
  String macAddress() {
    uint8_t mac[6]{};
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    char buf[18];
    snprintf(buf, sizeof buf, "%02X:%02X:%02X:%02X:%02X:%02X", MAC2STR(mac));
    return String(buf);
  }
  int begin() { return lh_radio_sequence(7, this, nullptr, sdk) ? 0 : WL_CONNECT_FAILED; }
  int begin(const char *name, const char *password) {
    wifi_config_t cfg{};
    memcpy(cfg.sta.ssid, name, strnlen(name, sizeof(cfg.sta.ssid)));
    memcpy(cfg.sta.password, password, strnlen(password, sizeof(cfg.sta.password)));
    cfg.sta.threshold.authmode = *password ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
    cfg.sta.pmf_cfg.capable = true;
    return lh_radio_sequence(4, this, &cfg, sdk) ? 0 : WL_CONNECT_FAILED;
  }
  void disconnect(bool, bool) {
    link(LinkEvent::LostIp);
    lh_radio_sequence(8, this, nullptr, sdk);
  }
  bool softAPConfig(IPAddress address, IPAddress gateway, IPAddress mask) {
    esp_netif_ip_info_t net{};
    net.ip.addr = address;
    net.gw.addr = gateway;
    net.netmask.addr = mask;
    return lh_radio_sequence(5, this, &net, sdk);
  }
  bool softAP(const char *name, const char *password, int channel, bool hidden, int clients) {
    wifi_config_t cfg{};
    cfg.ap.ssid_len = strnlen(name, sizeof(cfg.ap.ssid));
    memcpy(cfg.ap.ssid, name, cfg.ap.ssid_len);
    memcpy(cfg.ap.password, password, strnlen(password, sizeof(cfg.ap.password)));
    cfg.ap.authmode = WIFI_AUTH_WPA2_PSK;
    cfg.ap.channel = channel;
    cfg.ap.max_connection = clients;
    cfg.ap.ssid_hidden = hidden;
    return lh_radio_sequence(6, this, &cfg, sdk);
  }
  unsigned softAPgetStationNum() {
    wifi_sta_list_t list{};
    return esp_wifi_ap_get_sta_list(&list) == ESP_OK ? list.num : 0;
  }
  void scanNetworks(bool) {
    if (getMode() == WIFI_AP && !mode(WIFI_AP_STA))
      return;
    link(LinkEvent::ScanStart);
    if (esp_wifi_scan_start(nullptr, false) != ESP_OK)
      link(LinkEvent::ScanStop);
  }
  int scanComplete() {
    if (lh_network_state()&8)
      return WIFI_SCAN_RUNNING;
    if (records)
      return count;
    uint16_t n = 0;
    if (esp_wifi_scan_get_ap_num(&n) != ESP_OK)
      return WIFI_SCAN_FAILED;
    if (!n) {
      esp_wifi_clear_ap_list();
      return 0;
    }
    n = std::min<uint16_t>(n, 24);
    records.reset(new (std::nothrow) wifi_ap_record_t[n]);
    if (!records || esp_wifi_scan_get_ap_records(&n, records.get()) != ESP_OK) {
      records.reset();
      esp_wifi_clear_ap_list();
      return WIFI_SCAN_FAILED;
    }
    return count = n;
  }
  String SSID(uint8_t i) {
    return records && i < count ? String((const char *)records[i].ssid) : String();
  }
  void scanDelete() {
    if (lh_network_state()&8)
      esp_wifi_scan_stop();
    link(LinkEvent::ScanStop);
    esp_wifi_clear_ap_list();
    records.reset();
    count = WIFI_SCAN_FAILED;
  }
};
inline Radio WiFi;
// The foreground setup loop services at most one UDP request per iteration.
struct AsyncUDPPacket {
  int fd;
  sockaddr_in peer{};
  uint8_t bytes[512]{};
  int len = 0;
  size_t length() const { return len; }
  uint8_t *data() { return bytes; }
  void write(const uint8_t *p, size_t n) { sendto(fd, p, n, 0, (sockaddr *)&peer, sizeof(peer)); }
};
class AsyncUDP {
  int sock = -1;
  void (*reply)(AsyncUDPPacket &) = nullptr;

public:
  ~AsyncUDP() {
    if (sock >= 0)
      close(sock);
  }
  void onPacket(void (*f)(AsyncUDPPacket &)) { reply = f; }
  bool listen(uint16_t port) {
    sockaddr_in local{};
    local.sin_family = AF_INET;
    local.sin_port = htons(port);
    local.sin_addr.s_addr = WiFi.softAPIP();
    sock = socket(AF_INET, SOCK_DGRAM, 0);
    return sock >= 0 && bind(sock, (sockaddr *)&local, sizeof(local)) == 0;
  }
  void poll() {
    if (sock < 0)
      return;
    AsyncUDPPacket packet{sock};
    socklen_t n = sizeof(packet.peer);
    packet.len = recvfrom(sock, packet.bytes, sizeof(packet.bytes), MSG_DONTWAIT,
                          (sockaddr *)&packet.peer, &n);
    if (packet.len > 0)
      reply(packet);
  }
};
