#pragma once
#include <mbedtls/platform_util.h>
// Only loaded at boot, before BLE and Matter. The setup and dashboard
// listeners never coexist. A successful setup restarts into normal mode.
namespace setupWifi {
enum class Phase:uint8_t { Home,Local,Portal,Joining,Failed };
enum class Action:uint8_t { Wait,Serve,Setup,Restart,Retry,Exit,Handle };
enum class Operation:uint8_t { ConnectSaved,StartLocal,SaveCredentials,SaveHome };
struct State { uint32_t started,opened; Phase phase; bool timed; };
static_assert(sizeof(State)==12 && offsetof(State,phase)==8 && offsetof(State,timed)==9,"Rust Wi-Fi ABI");
static State state{};
struct Credentials { char ssid[33], password[65]; };
using Run=bool (*)(Operation);
extern "C" Action lh_wifi_begin(State*,NetworkStart,uint32_t,Run);
extern "C" Action lh_wifi_step(State*,uint32_t,bool,Run);
extern "C" void lh_wifi_join(State*,uint32_t);
extern "C" bool lh_wifi_form(const char*,size_t,const char*,size_t,Credentials*,bool);

static std::unique_ptr<AsyncUDP> dns;
static const IPAddress ip(192,168,4,1);
extern "C" size_t lh_portal_dns(const uint8_t*,size_t,uint8_t*,size_t);
static void dnsReply(AsyncUDPPacket& packet) {
  uint8_t reply[320];
  const size_t n=lh_portal_dns(packet.data(),packet.length(),reply,sizeof(reply));
  if(n) packet.write(reply,n);
}

void html(const String& page) {
  server.sendHeader("Cache-Control","no-store");
  server.sendHeader("X-Frame-Options","DENY");
  server.sendHeader("X-Content-Type-Options","nosniff");
  server.send(200,"text/html; charset=utf-8",page.c_str());
}
void asset(const char* type,const uint8_t* bytes,size_t size) {
  server.sendHeader("Content-Encoding","gzip");
  server.sendHeader("Cache-Control","no-store");
  server.setContentLength(size);
  server.send(200,type,"");
  server.writeBytes(bytes,size);
}
void redirect() {
  server.sendHeader("Location","http://192.168.4.1/");
  server.send(302,"text/plain","");
}
enum class ScanAction:uint8_t { Wait,Start,ReleaseAndStart };
static_assert(WIFI_SCAN_RUNNING==-1 && WIFI_SCAN_FAILED < -1,"Rust scan status mapping");
extern "C" ScanAction lh_wifi_scan(int16_t,void*,size_t (*)(uint8_t,uint8_t*),
                                   bool (*)(void*,const uint8_t*,size_t));
static size_t readSsid(uint8_t index,uint8_t* bytes) {
  const auto name=WiFi.SSID(index);
  if(!name.length() || name.length()>32) return 0;
  memcpy(bytes,name.c_str(),name.length());
  return name.length();
}
static bool appendPage(void* page,const uint8_t* data,size_t size) {
  return static_cast<String*>(page)->concat(data,size);
}
static void networks(void* page) {
  const auto action=lh_wifi_scan(WiFi.scanComplete(),page,readSsid,appendPage);
  if (action==ScanAction::ReleaseAndStart) WiFi.scanDelete();
  if (action!=ScanAction::Wait) WiFi.scanNetworks(true);
}
struct Page { const char *content,*head,*logo,*ssid,*token,*form,*error; };
extern "C" bool lh_wifi_redirect(const char*,size_t);
extern "C" size_t lh_wifi_page(const Page*,void*,bool (*)(void*,const uint8_t*,size_t),void (*)(void*));

static void render(const char* content) {
  const Page input{content,kRsWifiPortalHead,kLhbLogoSvg,apName.c_str(),portalModeToken.c_str(),
                   kHomeForm,state.phase==Phase::Failed ?
                   "<p data-portal-de='Verbindung oder Speichern fehlgeschlagen.'>Connection or save failed.</p>" : ""};
  String page;
  const auto required=lh_wifi_page(&input,nullptr,appendPage,networks);
  if (required && page.reserve(required)) {
    if (lh_wifi_page(&input,&page,appendPage,networks)) {html(page);return;}
    // Reuse the reserved storage without reading or restarting the scan again.
    page.remove(0);
    if (lh_wifi_page(&input,&page,appendPage,[](void*){})) {html(page);return;}
  }
  server.send(503,"text/plain","Wi-Fi form unavailable");
}
#define LH_PANEL_START "<!doctype html><html lang=en><head><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'>%PORTAL_HEAD%"
#define LH_PANEL_BODY "</head><body><main class=wrap>"
#define LH_PANEL_END "<p><a href='/' data-portal-de='Zurück'>Back</a></p></main></body></html>"
void home() {
  if (state.phase==Phase::Joining) {
    render(LH_PANEL_START "<meta http-equiv=refresh content='3;url=/wifi'>" LH_PANEL_BODY
           "<p data-portal-de='Verbinde …'>Connecting …</p>" LH_PANEL_END);
    return;
  }
  render(LH_PANEL_START LH_PANEL_BODY "%FORM%" LH_PANEL_END);
}
enum class RadioMode:uint8_t {Saved,Local,Setup,Join};
enum class RadioOp:uint8_t {Manual,Disconnect,Dual,Configure,Start,ConnectSaved,Ram,ClearScan,Connect,StartSaved};
extern "C" bool lh_wifi_radio(RadioMode,const Credentials*,bool (*)(RadioOp,const Credentials*));
static bool radio(RadioOp op,const Credentials* creds) {
  switch(op) {
    case RadioOp::StartSaved:
#ifdef LH_NATIVE_IDF
      WiFi.startSavedJoin();
#else
      WiFi.setAutoReconnect(false);
#endif
      return true;
    case RadioOp::Manual: WiFi.setAutoReconnect(false);return true;
    case RadioOp::Disconnect: WiFi.disconnect(false,false);return true;
    case RadioOp::Dual: return WiFi.mode(WIFI_AP_STA);
    case RadioOp::Configure: return WiFi.softAPConfig(ip,ip,IPAddress(255,255,255,0));
    case RadioOp::Start: return WiFi.softAP(apName.c_str(),accessKey.c_str(),1,false,4);
    case RadioOp::ConnectSaved: return WiFi.begin()!=WL_CONNECT_FAILED;
    case RadioOp::Ram: return esp_wifi_set_storage(WIFI_STORAGE_RAM)==ESP_OK;
    case RadioOp::ClearScan: WiFi.scanDelete();return true;
    case RadioOp::Connect: return WiFi.begin(creds->ssid,creds->password)!=WL_CONNECT_FAILED;
  }
  return false;
}
void submit(bool homeMode) {
  Credentials creds{};
  String body=server.takePlainBody();
  const bool form=server.header("Content-Type").startsWith("application/x-www-form-urlencoded");
#ifdef LH_NATIVE_IDF
  bool ok=lh_network_submit(state.phase==Phase::Joining,restartPending,form,requestOriginMatches()) &&
#else
  bool ok=state.phase!=Phase::Joining && !restartPending && form && requestOriginMatches() &&
#endif
    lh_wifi_form(body.c_str(),body.length(),portalModeToken.c_str(),portalModeToken.length(),&creds,homeMode);
  if (body.length()) mbedtls_platform_zeroize(body.begin(),body.length());
  if (ok && homeMode) {
    ok=lh_wifi_radio(RadioMode::Join,&creds,radio);
    if(ok) lh_wifi_join(&state,millis());
  }
  mbedtls_platform_zeroize(&creds,sizeof(creds));
  if(!ok) {server.send(403,"text/plain","Request denied"); return;}
  if(homeMode) {home(); return;}
  if(!saveNetworkMode(prefs,NetworkMode::Local)){server.send(500,"text/plain","Save failed");return;}
  portalModeToken="";
  render(kLocalWifiSaved);
  restartAt=millis();restartPending=true;
}
static void root() {
  const auto& host=server.hostHeader();
  if(lh_wifi_redirect(host.c_str(),host.length())) redirect();
  else render(kRsWifiPortalPage);
}
void open() {
  if(!lh_wifi_radio(RadioMode::Setup,nullptr,radio)){
    Serial.println("SETUP_AP_FAILED");restartPending=true;restartAt=millis();return;
  }
  state.opened=millis();
  portalModeToken=randomHex(16);
  dns.reset(new(std::nothrow) AsyncUDP);
  if(dns) dns->onPacket(dnsReply);
  if(!dns || !dns->listen(53)) Serial.println("SETUP_DNS_FAILED");
#ifdef LH_NATIVE_IDF
  server.setupRoutes();
#endif
  server.on("/",HTTP_GET,root);
  server.on("/wifi-portal.css",HTTP_GET,[]{asset("text/css; charset=utf-8",WIFI_PORTAL_CSS_GZIP,sizeof(WIFI_PORTAL_CSS_GZIP));});
  server.on("/wifi-portal.js",HTTP_GET,[]{asset("text/javascript; charset=utf-8",WIFI_PORTAL_JS_GZIP,sizeof(WIFI_PORTAL_JS_GZIP));});
  server.on("/wifi",HTTP_GET,home);
  server.on("/wifisave",HTTP_POST,[]{submit(true);});
  server.on("/local",HTTP_GET,[]{
    render(kLocalWifiPage);
  });
  server.on("/local",HTTP_POST,[]{submit(false);});
  server.on("/info",HTTP_GET,[]{render(LH_PANEL_START LH_PANEL_BODY "LH-Bridge " LH_FIRMWARE_VERSION "<p>%SSID%</p>http://192.168.4.1/" LH_PANEL_END);});
  server.on("/exit",HTTP_GET,[]{
    render(LH_PANEL_START LH_PANEL_BODY "<p data-portal-de='Neustart …'>Restarting …</p>" LH_PANEL_END);
    restartAt=millis();restartPending=true;
  });
  server.onNotFound(redirect);
  server.begin();
  WiFi.scanNetworks(true);
  emitWifiInfo();
  Serial.println("Setup: http://192.168.4.1/");
}
#undef LH_PANEL_START
#undef LH_PANEL_BODY
#undef LH_PANEL_END
bool run(Operation op) {
  switch(op) {
    case Operation::ConnectSaved:
      return lh_wifi_radio(RadioMode::Saved,nullptr,radio);
    case Operation::StartLocal:
      localApReady=lh_wifi_radio(RadioMode::Local,nullptr,radio);
      if(localApReady) {
        WiFi.softAPenableIPv6();
        Serial.println("Local Wi-Fi ready: http://192.168.4.1/");
        emitWifiInfo();
      } else {
        Serial.println("LOCAL_WIFI_START_FAILED; opening setup recovery.");
        localWifiMode=false; // Preserve the saved choice.
      }
      return localApReady;
    case Operation::SaveCredentials: return persistWifiCredentials();
    case Operation::SaveHome: return saveNetworkMode(prefs,NetworkMode::Home);
  }
  return false;
}
void begin(NetworkStart mode) {
  if(lh_wifi_begin(&state,mode,millis(),run)==Action::Setup) open();
}
void poll() {
#ifdef LH_NATIVE_IDF
  if(dns)dns->poll();
#endif
  if(restartPending) return;
  const bool online=state.phase!=Phase::Local && WiFi.status()==WL_CONNECTED;
  // Dispatch HTTP only after Rust has released its exclusive state borrow.
  switch(lh_wifi_step(&state,millis(),online,run)) {
    case Action::Serve: startServices();return;
    case Action::Setup: open();return;
    case Action::Restart:
      portalModeToken="";restartAt=millis();restartPending=true;return;
    case Action::Retry: radio(RadioOp::Disconnect,nullptr);break;
    case Action::Exit: restartBridge();return;
    case Action::Wait: return;
    case Action::Handle: break;
  }
  server.handleClient();
}
}
