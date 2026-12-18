#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <string>
#include "local_wifi_page.h"
#include "rs_wifi_portal.h"

struct Page { const char *content,*head,*logo,*ssid,*token,*form,*error; };
extern "C" bool lh_wifi_origin(const char*,size_t,const char*,size_t);
extern "C" bool lh_wifi_redirect(const char*,size_t);
extern "C" size_t lh_wifi_page(const Page*,void*,bool (*)(void*,const uint8_t*,size_t),void (*)(void*));

static size_t limit, scans;
static bool append(void* ptr,const uint8_t* bytes,size_t len) {
  auto& out=*static_cast<std::string*>(ptr);
  if(out.size()+len>limit) return false;
  out.append(reinterpret_cast<const char*>(bytes),len);
  return true;
}
static void scan(void* ptr) {
  ++scans;
  static_cast<std::string*>(ptr)->append("net");
}
static void replace(std::string& page,const char* key,const char* value) {
  auto i=page.find(key);
  if(i!=std::string::npos) page.replace(i,strlen(key),value);
}
int main() {
  assert(lh_wifi_origin(nullptr,0,nullptr,0));
  const char hostName[]="192.168.4.1:80";
  for(const char* origin:{"http://192.168.4.1:80","http://192.168.4.1","https://192.168.4.1:80","http://192.168.4.1:800","null"}) {
    assert(lh_wifi_origin(origin,strlen(origin),hostName,strlen(hostName))==
           (std::string(origin)=="http://192.168.4.1:80"));
  }
  for(const char* host:{"192.168.4.1","192.168.4.1:80"})
    assert(!lh_wifi_redirect(host,strlen(host)));
  for(const char* host:{"","192.168.4.10","192.168.4.1:8080","example.org"})
    assert(lh_wifi_redirect(host,strlen(host)));
  for(const char* text:{kRsWifiPortalPage,kLocalWifiPage,kLocalWifiSaved,"before%FORM%after","100% ok"}) {
    Page page{text,kRsWifiPortalHead,"logo","<&>\"%TOKEN%","secret",kHomeForm,"failed"};
    std::string expected=text,out;
    const bool form=expected.find("%FORM%")!=std::string::npos;
    replace(expected,"%FORM%",(std::string("failed")+kHomeForm).c_str());
    replace(expected,"%PORTAL_HEAD%",page.head);
    replace(expected,"%PORTAL_LOGO%",page.logo);
    replace(expected,"%TOKEN%",page.token);
    replace(expected,"%SSID%","&lt;&amp;&gt;&quot;%TOKEN%");
    replace(expected,"%NETWORKS%","");
    scans=0;
    limit=lh_wifi_page(&page,nullptr,append,scan);
    assert(limit==expected.size() && !scans);
    if(form) {
      assert(!lh_wifi_page(&page,&out,append,scan) && scans==1);
      out.clear();
    }
    assert(lh_wifi_page(&page,&out,append,[](void*){})==limit && out==expected);
    out.clear();
    if(form) {
      limit+=3;
      replace(expected,"</datalist>","net</datalist>");
      assert(lh_wifi_page(&page,&out,append,scan)==limit-3 && out==expected && scans==2);
    }
  }
  puts("Wi-Fi pages: reference HTML, redirects, lengths and manual fallback passed");
}
