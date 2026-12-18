#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

extern "C" uint8_t lh_wifi_scan(int16_t,void*,size_t (*)(uint8_t,uint8_t*),
                                bool (*)(void*,const uint8_t*,size_t));
static std::string names[24];
static unsigned reads,remaining;
static size_t readName(uint8_t index,uint8_t* out) {
  assert(index<24 && index==reads++);
  const auto& s=names[index];
  if(s.size()<=32) memcpy(out,s.data(),s.size());
  return s.size();
}
static bool append(void* page,const uint8_t* bytes,size_t length) {
  if(!remaining) return false;
  --remaining;
  static_cast<std::string*>(page)->append(reinterpret_cast<const char*>(bytes),length);
  return true;
}
static std::string reference(const std::string& name) {
  if(name.empty() || name.size()>32) return "";
  std::string row="<option value=\"";
  for(char c:name) {
    switch(c) {
      case '&': row+="&amp;"; break;
      case '<': row+="&lt;"; break;
      case '>': row+="&gt;"; break;
      case '"': row+="&quot;"; break;
      default: row+=c;
    }
  }
  return row+"\"></option>";
}
int main() {
  std::string page;
  assert(lh_wifi_scan(-1,&page,readName,append)==0);
  assert(lh_wifi_scan(-2,&page,readName,append)==1);
  assert(lh_wifi_scan(0,&page,readName,append)==2 && reads==0);
  names[0]="A&B <\"wifi\">";
  names[1]="Küche";
  names[2]=names[1];
  names[3]=std::string(32,'"');
  names[4]="%TOKEN% %NETWORKS%";
  names[5]=std::string(33,'x');
  names[23]="Last";
  std::string expected;
  for(const auto& name:names) expected+=reference(name);
  remaining=24;
  assert(lh_wifi_scan(300,&page,readName,append)==2);
  assert(page==expected && reads==24);
  page.clear();reads=0;remaining=1;
  assert(lh_wifi_scan(24,&page,readName,append)==2);
  assert(page==reference(names[0]) && reads==2);
  puts("Wi-Fi scan: pending, failed, empty, 24-entry limit, escaping, duplicates and failed append passed");
}
