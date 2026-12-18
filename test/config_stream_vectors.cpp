#include "config_stream.h"
#include <cassert>
#include <iostream>
using namespace bridge;

struct Output {
  std::string bytes;
  size_t write(const uint8_t* data, size_t n) {
    bytes.append(reinterpret_cast<const char*>(data),n);
    return n;
  }
};

int main() {
  StationConfig rows[kStations]{};
  StaticJsonDocument<256> header;
  header["version"]=1;
  header["room_name"]="VR \"Zimmer\"";
  for (unsigned n=0; n<=kStations; ++n) {
    for (bool bundled : {false,true}) for (bool storage : {false,true}) {
      auto render = [&](JsonStreamWriter& w) {
        return bundled ? streamStationRecord(w,header,rows,storage)
                       : streamConfiguration(w,rows,2147483648u,!storage);
      };
      CountSink size;
      JsonStreamWriter count(size);
      Output out;
      JsonStreamWriter writer(out);
      assert(render(count) && render(writer) && size.size == out.bytes.size());
      DynamicJsonDocument parsed(16384);
      assert(!deserializeJson(parsed,out.bytes) && parsed["stations"].size()==n);
      std::cout << out.bytes << '\n';
    }
    if (n==kStations) break;
    unsigned i=(n*7)%kStations;
    auto& row=rows[i];
    row.id=i+1; row.hueId=i+17;
    std::snprintf(row.name,sizeof(row.name),"Tür \"%u\" \\ Test",i);
    if (i%2) std::snprintf(row.mac,sizeof(row.mac),"AA:BB:CC:DD:EE:%02X",i);
    row.alexaCompat=i%3==0;
    if (i%4==1) { row.bsid=0xabc0+i; row.addressType=i%3==0; }
    else if (i%3==1) row.offState=Target::Standby;
  }
}
