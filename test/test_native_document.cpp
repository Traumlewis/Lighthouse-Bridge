#include "idf_document.h"
#include <cassert>
#include <string>

struct Output {
  std::string bytes;
  size_t write(const uint8_t *src, size_t len) {
    bytes.append(reinterpret_cast<const char *>(src), len);
    return len;
  }
};

int main() {
  StaticJsonDocument<512> doc;
  for (const char *bad :
       {"", "[", "[1,]", "false 1", R"({"x":1,"\u0078":2})", R"({"x\u0000":1})",
        R"("\ud800")", R"("\udfff")", R"("\x")", R"("\u00zz")",
        "[[[[[[[[[]]]]]]]]]", "-2147483649", "4294967296", "01", "-", "1.5",
        "1e9", "\"\xff\""}) {
    assert(deserializeJson(doc, bad));
  }
  char trailing[] = "{}\0{}";
  assert(deserializeJson(doc, trailing, sizeof(trailing) - 1));
  assert(!deserializeJson(
      doc,
      R"({"s":"M\u00fcnchen \ud83d\ude00\n\t\u0001","xs":[true,false,null,-2147483648,4294967295]})"));
  assert(doc["xs"][0].is<bool>() && !doc["xs"][0].is<int>());
  assert(!doc["xs"][1].as<bool>() && doc["xs"][2].isNull());
  assert(doc["xs"][3].as<int>() == INT32_MIN && !doc["xs"][3].is<unsigned>());
  assert(doc["xs"][4].as<uint32_t>() == UINT32_MAX && !doc["xs"][4].is<int>());
  assert(doc.size() == 2 && doc["missing"].isNull() && doc.size() == 2);
  Output out;
  assert(serializeJson(doc, out) && measureJson(doc) == out.bytes.size());
  assert(
      out.bytes ==
      R"({"s":"München 😀\n\t\u0001","xs":[true,false,null,-2147483648,4294967295]})");
  assert(!doc.write(nullptr,
                    [](void *, const uint8_t *, size_t) { return false; }));
  StaticJsonDocument<JSON_OBJECT_SIZE(1)> small;
  assert(deserializeJson(small, "[1,2]") == DeserializationError::NoMemory);
  small.clear();
  small["key"] = String("no space");
  assert(small.overflowed());
  String bundled =
      R"({"stations":[{"id":1},{"id":2}],"room_name":"VR","buttons":[{"pin":-1},{"pin":2}]})";
  StaticJsonDocument<JSON_OBJECT_SIZE(2)> filter;
  filter["buttons"] = true;
  filter["room_name"] = true;
  StaticJsonDocument<JSON_OBJECT_SIZE(6)> selected;
  assert(!deserializeJson(selected, bundled,
                          DeserializationOption::Filter(filter)));
  assert(selected.size() == 2 && selected["room_name"] == "VR" &&
         selected["buttons"][0]["pin"] == -1);
  assert(!deserializeJson(doc, String(R"({"id":9,"name":"abc"})")));
  doc.remove("id");
  doc["id"] = 7;
  assert(doc.size() == 2 && doc["id"] == 7 && doc["name"] == "abc");
  puts("Native document types, UTF-8, filtering, malformed input, capacity and "
       "sink failure passed");
}
