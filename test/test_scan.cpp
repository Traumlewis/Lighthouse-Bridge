#include "status_api.h"
#include <atomic>
#include <cassert>
#include <cstdlib>
#include <new>
#include <cstdio>
using namespace bridge;
using FoundStation = StatusDiscovery;
void vTaskDelay(unsigned);
#define pdMS_TO_TICKS(ms) (ms)
#include "matter_scan.h"

size_t newCalls = 0;
void* operator new(size_t size) {
  ++newCalls; if (void* result = std::malloc(size)) return result;
  throw std::bad_alloc();
}
void operator delete(void* pointer) noexcept { std::free(pointer); }
int idError = 0, startError = 0, endReason = 0, starts = 0, waits = 0;
bool passive = false;
int32_t duration = 0;
int(*callback)(ble_gap_event*,void*) = nullptr;
void* context = nullptr;
int ble_hs_id_infer_auto(int privacy,uint8_t* type) {
  assert(!privacy); *type = 1; return idError;
}
int ble_gap_disc(uint8_t own,int32_t time,const ble_gap_disc_params* params,
                 int(*handler)(ble_gap_event*,void*),void* argument) {
  ++starts; assert(own == 1 && params->itvl == 155 && params->window == 107);
  assert(params->filter_duplicates && !params->limited && !params->filter_policy);
  passive = params->passive; duration = time;
  if (!startError) { callback = handler; context = argument; }
  return startError;
}
const uint8_t named[] = {9,9,'L','H','B','-','t','e','s','t'};
const uint8_t foreign[] = {5,9,'t','e','s','t'};
void vTaskDelay(unsigned ms) {
  assert(ms == 20 && callback); ++waits;
  ble_gap_event event{}; event.type = BLE_GAP_EVENT_DISC;
  event.disc.data = named; event.disc.length_data = sizeof(named);
  event.disc.addr.type = 1; event.disc.rssi = -60;
  event.disc.data = foreign; event.disc.length_data = sizeof(foreign);
  for (unsigned i = 0; i < 4000; ++i) {
    event.disc.addr.val[0] = i%250; callback(&event,context);
  }
  event.disc.data = named; event.disc.length_data = sizeof(named);
  for (unsigned i = 0; i < 4000; ++i) {
    event.disc.addr.val[0] = i%20; callback(&event,context);
  }
  event.type = BLE_GAP_EVENT_DISC_COMPLETE; event.disc_complete.reason = endReason;
  callback(&event,context); callback = nullptr; context = nullptr;
}
#ifdef LH_RUST_SCAN
extern "C" bool lh_scan_complete(FoundStation*, const FoundStation*, unsigned*, bool*, uint32_t*,
                                  int, unsigned, bool, uint32_t);
extern "C" uint8_t lh_identify_complete(const FoundStation*, unsigned, const char*, char*, bool, bool, bool);
static void testResults() {
  FoundStation previous[16]{}, next[16]{};
  unsigned count = 2;
  bool truncated = true;
  uint32_t finished = 42;
  strcpy(next[0].mac, "01:02:03:04:05:06");
  strcpy(next[0].name, "LHB-example");
  assert(!lh_scan_complete(previous,next,&count,&truncated,&finished,1,1,false,43));
  assert(!lh_scan_complete(previous,next,&count,&truncated,&finished,0,17,false,43));
  assert(count == 2 && truncated && finished == 42 && !previous[0].name[0]);
  assert(lh_scan_complete(previous,next,&count,&truncated,&finished,0,1,false,44));
  assert(count == 1 && !truncated && finished == 44);
  char name[32]{};
  auto complete = [&](bool ok, bool info, bool unsupported) {
    return lh_identify_complete(previous,count,next[0].mac,name,ok,info,unsupported);
  };
  assert(complete(false,true,true) == 1 && complete(false,false,true) == 2);
  assert(complete(false,false,false) == 3 && complete(true,false,false) == 0 && !name[0]);
  assert(complete(true,true,false) == 0 && !strcmp(name, next[0].name));
  strcpy(name,"device");
  assert(!complete(true,true,false) && !strcmp(name,"device"));
}
#endif
int main() {
#ifdef LH_RUST_SCAN
  testResults();
#endif

  const size_t baseline = newCalls;
  FoundStation entries[16]{};
  MatterScanCapture scan; scan.entries = entries;
  assert(runMatterScan(scan,true,5000) == 0);
  assert(!passive && duration == 5000 && waits == 1);
  assert(scan.count == 16 && scan.truncated);
  assert(!std::strcmp(entries[0].name,"LHB-test"));
  assert(!std::strcmp(entries[0].mac,"00:00:00:00:00:00"));
  assert(!std::strcmp(entries[15].mac,"00:00:00:00:00:0F"));
  assert(newCalls == baseline); // Flood/complete path cannot copy a heap vector.
  MatterScanCapture recovery; recovery.assigned = "00:00:00:00:00:03";
  assert(runMatterScan(recovery,false,2000) == 0);
  assert(passive && duration == 2000 && recovery.recovery.seen);
  assert(newCalls == baseline);
  startError = 17; MatterScanCapture failed;
  assert(runMatterScan(failed,true,5000) == 17 && !failed.complete && !callback);
  const int attempts = starts;
  idError = 2; MatterScanCapture noId;
  assert(runMatterScan(noId,true,5000) == 2 && starts == attempts);
  idError = startError = 0; endReason = 19;
  MatterScanCapture interrupted; interrupted.entries = entries;
  assert(runMatterScan(interrupted,true,5000) == 19 && interrupted.complete);

  char name[48];
  assert(!lighthouseReportName(nullptr,0,name,sizeof(name)));
  const uint8_t malformed[] = {20,9,'L','H','B','-'};
  assert(!lighthouseReportName(malformed,sizeof(malformed),name,sizeof(name)));
  const uint8_t other[] = {5,9,'t','e','s','t'};
  assert(!lighthouseReportName(other,sizeof(other),name,sizeof(name)));
  const uint8_t vive[] = {14,9,'H','T','C',' ','B','S',' ','1','2','A','B','C','D'};
  assert(lighthouseReportName(vive,sizeof(vive),name,sizeof(name)) && !std::strcmp(name,"HTC BS 12ABCD"));
  const uint8_t both[] = {5,8,'L','H','B','-',9,9,'L','H','B','-','f','u','l','l'};
  assert(lighthouseReportName(both,sizeof(both),name,sizeof(name)) && !std::strcmp(name,"LHB-full"));
  uint8_t longName[80]; std::memset(longName,'x',sizeof(longName));
  longName[0] = 79; longName[1] = 9; std::memcpy(longName+2,"LHB-",4);
  assert(lighthouseReportName(longName,sizeof(longName),name,sizeof(name)) && std::strlen(name) == 47);
  const uint8_t address[6] = {1,2,3,4,5,6};
  FoundStation row[1]{};
  unsigned used=0; bool truncated=false;
  auto feed=[&](const uint8_t* bytes,size_t n,int signal){
    captureDiscoveryReport(row,1,used,truncated,address,1,signal,bytes,n);
  };
  feed(nullptr,0,-80); feed(malformed,sizeof(malformed),-80); feed(other,sizeof(other),-80);
  assert(!used && !truncated);
  feed(vive,sizeof(vive),-67);
  assert(used==1 && !std::strcmp(row[0].name,"HTC BS 12ABCD"));
  feed(longName,sizeof(longName),-68);
  assert(used==1 && std::strlen(row[0].name)==47 && !truncated);
  feed(both,sizeof(both),-42);
  assert(used==1 && !truncated && row[0].rssi==-42 && row[0].type==1);
  assert(!std::strcmp(row[0].name,"LHB-full") && !std::strcmp(row[0].mac,"06:05:04:03:02:01"));
  // Compare every bounded AD length, malformed fields, zero terminators
  // and shortened/full name priority against the original parser.
  uint32_t seed=31337;
  for(unsigned i=0;i<8192;++i) {
    uint8_t bytes[64];
    for(auto& byte:bytes) { seed=seed*1664525u+1013904223u; byte=uint8_t(seed>>24); }
    const size_t n=i%sizeof(bytes);
    if(i%3==0) std::memcpy(bytes,named,sizeof(named));
    if(i%3==1) std::memcpy(bytes,both,sizeof(both));
    const bool valid=lighthouseReportName(bytes,n,name,sizeof(name));
    used=0; truncated=false;
    feed(bytes,n,-50);
    assert(!truncated && used==unsigned(valid));
    if(valid) assert(!std::strcmp(row[0].name,name));
  }
  RecoveryCapture stable;
  stable.reports=UINT32_MAX-1;
  stable.capture(row[0].mac,address,1,0,-51);
  stable.capture(row[0].mac,address,0,4,-66);
  assert(stable.seen && stable.reports==UINT32_MAX && stable.rssi==-51 && stable.type==0 && stable.addressType==1);
  for (uint8_t type = 0; type < 6; ++type) {
    RecoveryCapture result;
    result.capture("06:05:04:03:02:01",address,1,type,-40);
    assert(result.matched && result.seen == (type < 2));
  }
  RecoveryCapture wrong;
  wrong.capture("06:05:04:03:02:02",address,1,0,-40);
  assert(!wrong.seen && !wrong.matched);
  assert(newCalls == baseline);
  puts("Matter raw scans passed: allocation-free flood, capacity/dedup, AD parser, recovery MAC/type, worker wait and start/end errors.");
}
