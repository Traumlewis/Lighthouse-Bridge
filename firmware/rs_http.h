#pragma once
#ifdef LH_NATIVE_IDF
#include "idf_bridge.h"
#define LH_NATIVE_ROUTES 1
#else
#include <NetworkServer.h>
#endif
extern "C" uint16_t lh_http_request(void*,size_t(*)(void*,uint8_t*,size_t),
                                    bool(*)(void*,uint8_t,const uint8_t*,size_t));
// Setup and dashboard share the parser, with separate routes for each boot mode.
struct HttpRoute { const char* path; uint8_t method; void (*run)(); };
static_assert(offsetof(HttpRoute,run)==2*sizeof(void*) && sizeof(HttpRoute)==3*sizeof(void*),"Rust route ABI");
extern "C" size_t lh_http_route(const HttpRoute*,size_t,uint8_t,const char*,size_t);

#ifdef LH_NATIVE_ROUTES
extern "C" uint8_t lh_api_route(bool,uint8_t,const char*,size_t,uint8_t*);
extern "C" size_t lh_api_count(bool);
extern "C" size_t lh_api_header(char*,size_t,uint32_t,const char*,uint32_t);
extern "C" uint8_t lh_api_poll(int,bool,uint32_t,uint32_t);
extern "C" uint16_t lh_api_credentials(uint8_t,void*,bool(*)(void*,uint8_t));
extern "C" void lh_api_dispatch(uint16_t,uint8_t,bool,bool(*)(uint8_t),void(*)(),void*,
                                  void(*)(void*,uint16_t,const char*));
extern "C" uint16_t lh_api_access(uint8_t,uint8_t,bool,bool,bool);
#endif
class RustHttpServer {
  using Handler = void(*)();
#ifdef LH_NATIVE_ROUTES
  Handler handlers[40]{};
  bool setupListener=false;
  bool (*authorize)(uint8_t)=nullptr;
  uint8_t gate=0;
#else
  HttpRoute routes[40]{};
#endif
  size_t count = 0;
  Handler missing = nullptr, uploadHandler = nullptr, selected = nullptr;
  NetworkServer listener;
  uint32_t accepted = 0;
  String fields[13], response;
  size_t length = SIZE_MAX;
  bool headersOk = true;
  struct Chunk { int status; uint8_t* buf; size_t currentSize; } chunk{};
  static size_t readSocket(void* ctx,uint8_t* buf,size_t cap) {
    auto& s = *static_cast<RustHttpServer*>(ctx);
    uint32_t started = millis();
    while (s._currentClient.fd()>=0 && millis()-started < 5000 &&
           millis()-s.accepted < (s.selected == s.otaRoute ? 180000u : 12000u)) {
      const int got = ::recv(s._currentClient.fd(),buf,cap,MSG_DONTWAIT);
      if (got>=0) return got;
      if (errno!=EAGAIN && errno!=EINTR) break;
      lh_rs_pump();
      delay(1);
    }
    return 0;
  }
  Handler otaRoute = nullptr;
  // Keep the event ABI in sync with rust/src/http.rs.
  enum : uint8_t { Get=7, Post=8, Body=12, RawStart=13, FileStart=17,
                   Continue=18, Unknown=19, Reserve=20 };
  static bool event(void* ctx,uint8_t tag,const uint8_t* data,size_t n) {
    auto& s=*static_cast<RustHttpServer*>(ctx);
    if (tag==Reserve) {
      uint32_t size;
      if (n!=sizeof(size)) return false;
      memcpy(&size,data,n);
      return s.fields[Body].reserve(size);
    }
    if (tag<=Body || tag==Unknown) {
      bool path = tag==Get || tag==Post || tag==Unknown;
      auto& field=s.fields[path ? 7 : tag];
      if (n && !field.concat(reinterpret_cast<const char*>(data),n)) return false;
#ifdef LH_NATIVE_ROUTES
      if (path) {
        const auto id=lh_api_route(s.setupListener,tag,field.c_str(),field.length(),&s.gate);
        if (id<40 && s.handlers[id]) s.selected=s.handlers[id];
      }
#else
      if (path && tag!=Unknown) {
        const size_t i=lh_http_route(s.routes,s.count,tag,field.c_str(),field.length());
        if (i<s.count) s.selected=s.routes[i].run;
      }
#endif
      return true;
    }
    if (tag==Continue) return s.writeText("HTTP/1.1 100 Continue\r\n\r\n");
    if (!s.uploadHandler || s.selected!=s.otaRoute) return false;
    if (tag==RawStart || tag==FileStart) {
      uint32_t size;
      if (n!=sizeof(size)) return false;
      memcpy(&size,data,n);
      s._clientContentLength=size;
      s._currentRaw=tag==RawStart;
    }
    s.chunk={tag==FileStart ? 0 : tag-RawStart,const_cast<uint8_t*>(data),n};
    s.uploadHandler();
    return s._currentClient.fd()>=0;
  }
  bool writeText(const char* text) {
    if (!text || !*text) return true;
    size_t n=strlen(text);
    return writeBytes(reinterpret_cast<const uint8_t*>(text),n,false)==n;
  }
protected:
  NetworkClient _currentClient;
  size_t _clientContentLength = 0;
  bool _currentRaw = false;
  virtual size_t writeBytes(const uint8_t*,size_t,bool)=0;
  void _clearResponseHeaders() { response=String(); headersOk=true; }
public:
  explicit RustHttpServer(uint16_t port) : listener(port) {}
#ifdef LH_NATIVE_ROUTES
  void setupRoutes() { setupListener=true; }
  void dashboardRoutes(bool (*check)(uint8_t)) { authorize=check; }
#endif
  void begin() {
#ifdef LH_NATIVE_ROUTES
    if (count!=lh_api_count(setupListener) || !missing || (!setupListener && !authorize)) abort();
#endif
    listener.begin();
  }
  void on(const char* path,HTTPMethod method,Handler run,Handler upload=nullptr) {
#ifdef LH_NATIVE_ROUTES
    uint8_t policy;
    auto id=lh_api_route(setupListener,method==HTTP_GET?Get:Post,path,strlen(path),&policy);
    if (id>=40 || handlers[id] || !run || bool(upload)!=(policy==8)) abort();
    handlers[id]=run;
    ++count;
#else
    if (count>=sizeof(routes)/sizeof(routes[0])) abort();
    routes[count++]={path,uint8_t(method==HTTP_GET ? Get : Post),run};
#endif
    if (upload) { uploadHandler=upload; otaRoute=run; }
  }
  void onNotFound(Handler fn) { missing=fn; }
  NetworkClient& client() { return _currentClient; }
  Chunk& upload() { return chunk; }
  Chunk& raw() { return chunk; }
  const String& uri() const { return fields[7]; }
  const String& hostHeader() const { return fields[0]; }
  const String& header(const char* name) const {
    static const char* names[]={"Host","X-API-Key","Origin","Content-Type","Cookie","X-OTA-Token","If-None-Match"};
    for (unsigned i=0;i<7;++i) if (!strcasecmp(name,names[i])) return fields[i];
    return fields[8];
  }
  const String& arg(const char* name) const {
    return fields[!strcmp(name,"plain")?12:!strcmp(name,"details")?9:
                  !strcmp(name,"memory")?10:!strcmp(name,"discovery")?11:8];
  }
  String takePlainBody() { return std::move(fields[12]); }
  void setContentLength(size_t n) { length=n; }
  void sendHeader(const char* name,const String& v) {
    headersOk = headersOk && response.concat(name) && response.concat(": ") &&
                response.concat(v) && response.concat("\r\n");
  }
  void send(int code,const char* type,const char* body) {
    char head[160];
#ifdef LH_NATIVE_ROUTES
    if (!headersOk || !lh_api_header(head,sizeof(head),code,type,length==SIZE_MAX?strlen(body):length)) {
      _currentClient.stop();return;
    }
#else
    int n=snprintf(head,sizeof(head),"HTTP/1.1 %d %s\r\nConnection: close\r\nContent-Type: %s\r\n",
                   code,code<300?"OK":code==304?"Not Modified":"Error",type);
    if (n<=0 || size_t(n)>=sizeof(head)) { _currentClient.stop(); return; }
    if (code!=304) n+=snprintf(head+n,sizeof(head)-n,"Content-Length: %u\r\n",
                              unsigned(length==SIZE_MAX ? strlen(body) : length));
    if (!headersOk || n<=0 || size_t(n)>=sizeof(head)) { _currentClient.stop(); return; }
#endif
    if (writeText(head) && writeText(response.c_str()) && writeText("\r\n") && *body) writeText(body);
  }
  void handleClient() {
    if (_currentClient.fd()<0) {
      _currentClient=listener.accept();
      if (_currentClient.fd()<0) return;
      accepted=millis();
    }
    uint8_t first;
    int got=::recv(_currentClient.fd(),&first,1,MSG_DONTWAIT|MSG_PEEK);
#ifdef LH_NATIVE_ROUTES
    const auto action=lh_api_poll(got,errno==EAGAIN,millis(),accepted);
    if (action==1) return;
    if (action==2) {
      selected=missing;
      gate=0;
      const auto error=lh_http_request(this,readSocket,event);
      lh_api_dispatch(error,gate,_currentClient.fd()>=0,authorize,selected,this,
        [](void* ctx,uint16_t code,const char* body) {
          static_cast<RustHttpServer*>(ctx)->send(code,"application/json",body);
        });
    }
#else
    if (got<0 && errno==EAGAIN && millis()-accepted<500) return;
    if (got>0) {
      selected=missing;
      auto error=lh_http_request(this,readSocket,event);
      if (_currentClient.fd()>=0) {
        if (error) send(error,"application/json",error==503?"{\"error\":\"OUT_OF_MEMORY\"}":error==413?"{\"error\":\"REQUEST_TOO_LARGE\"}":"{\"error\":\"REQUEST_INVALID\"}");
        else selected();
      }
    }
#endif
    _currentClient.stop();
    for (auto& f:fields) f=String();
    _clearResponseHeaders();
    length=SIZE_MAX;
    _currentRaw=false;
    _clientContentLength=0;
    chunk={};
  }
};
