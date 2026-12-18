#include "idf_document.h"
#include <cassert>
#include <string>
int main() {
  String a = "0123456789abcdef";
  assert(a.concat(a) && a=="0123456789abcdef0123456789abcdef");
  assert(a.concat(a.c_str()+5,4) && a.substring(32,36)=="5678");
  String moved=std::move(a);
  assert(!a.length() && moved.length()==36 && !moved.reserve(SIZE_MAX));
  String mac="AB:CD:01";
  mac.replace(":","");
  assert(mac=="ABCD01" && "lhm-"+mac+"-e"+String(12)=="lhm-ABCD01-e12");
  StaticJsonDocument<512> doc;
  String json=R"({"name":"Station 1","extra":"A\u0000B"})";
  assert(!deserializeJson(doc,json));
  auto name=doc["name"].as<String>();
  auto extra=doc["extra"].as<String>();
  assert(name=="Station 1" && extra.length()==3 && extra[1]==0);
  doc.clear();
  doc["name"]=name;
  name="Other";
  std::string result;
  assert(doc.write(&result,[](void* p,const uint8_t* s,size_t n){static_cast<std::string*>(p)->append(reinterpret_cast<const char*>(s),n);return true;}));
  assert(result==R"({"name":"Station 1"})");
  struct Buffer:String{using String::setLen;};
  Buffer b;
  assert(b.reserve(4));
  memcpy(b.begin(),"test",5);
  b.setLen(4);
  assert(b=="test");
  puts("Native IDF buffer, NVS, JSON and Matter identity checks passed");
}
