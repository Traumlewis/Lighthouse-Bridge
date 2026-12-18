// Emit deterministic responses for byte comparison across the two serializers.
#include "status_api.h"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace bridge;

struct Output {
  unsigned calls = 0, failAt = 0;
  size_t write(const uint8_t* src, size_t count) {
    ++calls;
    if (failAt) return calls == failAt ? count-1 : count;
    return std::fwrite(src,1,count,stdout);
  }
};

template<size_t Chunk> void vectors() {
  StationConfig configs[kStations]{};
  StationState states[kStations]{};
  bool queued[kStations]{};
  StatusDiscovery found[kStations]{};
  const int observed[] = {0,1,2,8,9,11,-1,255,kV1LastOn,kV1LastOff,kV1LastUnknown};
  StaticJsonDocument<128> header;
  header["uptime_ms"] = UINT32_MAX;
  for (unsigned i=0; i<kStations; ++i) {
    auto& c=configs[i];
    c.id=i+1;
    c.alexaCompat=i%2;
    c.offState=i%2 ? Target::Sleep : Target::Standby;
    std::strcpy(c.name,"Raum 🥽 \"\\/\t\r\n\b\f");
    if (i!=0) std::strcpy(c.mac,"01:23:45:67:89:AB");
    c.addressType=i%2;
    auto& state=states[i];
    state.error=static_cast<StationError>(i%8);
    state.hasRequest=i%3!=0;
    state.requested=static_cast<Target>(i%3);
    state.reachable=i%2;
    state.pending=i%4==1;
    state.busy=i%4==2;
    state.sent=i%4==3;
    state.commandConfirmed=i%8==7;
    state.reading=i%2;
    queued[i]=i%3;
    state.readFailures=255-i;
    state.bleError=i%2 ? std::numeric_limits<int>::min() : 574;
    state.observedMs=UINT32_MAX-i;
    state.requestedMs=UINT32_MAX-42;
    state.lastReadAttemptMs=12345;
    state.lastSentMs=UINT32_MAX;
    std::strcpy(found[i].name,c.name);
    std::strcpy(found[i].mac,c.mac);
    found[i].rssi=-100+i;
    found[i].type=i%2;
  }
  for (unsigned n=0; n<12; ++n) {
    for (unsigned i=0;i<kStations;++i) {
      configs[i].id=n==0 || (n==1 && i%3) ? 0 : i+1;
      configs[i].bsid=i%2 ? 0x0012abcd : 0;
      states[i].observed=observed[(i+n)%11];
    }
    for (bool details : {false,true}) for (bool matter : {false,true}) {
      StatusSnapshot view;
      assert(view.capture(configs,states,queued,found,n ? kStations : 0,UINT32_MAX,details));
      Output out;
      StatusWriter<Output,Chunk> writer(out);
      assert(streamStatus(header,view,writer,matter));
      if (n>1) for (unsigned fail : {1u,out.calls/2,out.calls}) {
        Output broken; broken.failAt=fail;
        StatusWriter<Output,Chunk> shortWriter(broken);
        assert(!streamStatus(header,view,shortWriter,matter));
        assert(broken.calls==fail);
      }
    }
  }
}

int main() {
  vectors<1>();
  vectors<256>();
  vectors<768>();
}
