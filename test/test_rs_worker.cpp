#include "rs_worker.h"
#include <cassert>
#include <cstdio>
#include <random>
using namespace bridge;

// Reference priority order from the 0.1.106 worker, before queue mutation.
static WorkerPlan reference(const WorkerQueue& q, unsigned cursor, bool quiet, bool remote,
                            int identify, bool scan, int resume) {
  const auto* s = q.states;
  const auto now = q.now;
  int i = selectStationCommand(s, cursor, now);
  const bool verify = i >= 0 && preferGroupConfirmation(s, s[i], now);
  const bool slow = i >= 0 && slowGroupCommand(s[i], now);
  const bool allowed = i < 0 || (!remote && !quiet && slow && refreshBeforeSlowGroup(s[resume], now))
                             || (verify && awaitingConfirmation(s[resume], now));
  auto read = [&](bool confirm, bool preserve) {
    return selectStationRead(q.configs, s, q.manual, q.retries, cursor, now, confirm, preserve);
  };
  bool reading = false;
  if (verify) {
    const int v = read(true, false);
    if (v >= 0 || slow) i = v;
    reading = v >= 0;
  }
  if (!quiet && i >= 0 && !reading && slowGroupCommand(s[i], now)) {
    const int v = read(false, true);
    if (v >= 0) { i = v; reading = true; }
  }
  if (i >= 0) return {int8_t(i), reading ? WorkerKind::Read : WorkerKind::Write, allowed};
  if (!verify) {
    if (identify >= 0) return {int8_t(identify), WorkerKind::Identify, allowed};
    if (scan && !quiet) return {-1, WorkerKind::Scan, allowed};
    i = read(remote || quiet, false);
  }
  return {int8_t(i), i >= 0 ? WorkerKind::Read : WorkerKind::Idle, allowed};
}

// Four reachable stations and twelve absent peers. Keep the priority cursor
// moving as in the actual worker. Only the ordinary read cursor differs.
static uint32_t simulate(bool separate, uint32_t start) {
  StationConfig c[kStations]{};
  StationState s[kStations]{};
  StationReadRetry r[kStations]{};
  bool manual[kStations]{}, completed[kStations]{};
  uint32_t firstRound = 0, maxAge = 0;
  unsigned cursor = 0;
  uint8_t readCursor = 0;
  for (unsigned i=0; i<kStations; ++i) {
    c[i].mac[0]='1';
    manual[i]=true;
    if (i<4) recordRead(s[i],0,start,StationError::None);
  }
  for (uint32_t elapsed=0; elapsed<600000;) {
    uint32_t now = start+elapsed;
    WorkerQueue q{c,s,r,manual,now};
    const auto plan = separate ? planWorker(q,cursor,false,false,-1,false,readCursor)
                               : reference(q,cursor,false,false,-1,false,0);
    if (plan.kind==WorkerKind::Idle) {elapsed+=20;continue;}
    assert(plan.kind==WorkerKind::Read);
    const unsigned i=plan.slot;
    cursor=(i+1)%kStations;
    manual[i]=false;
    elapsed+=i<4 ? 1600 : 3150;
    now=start+elapsed;
    for (unsigned k=0;k<4;++k) if (now-s[k].observedMs>maxAge) maxAge=now-s[k].observedMs;
    if (i>=4 && !r[i].pending) {
      r[i].pending=true;
      r[i].dueMs=now+500;
      continue;
    }
    r[i]=StationReadRetry{};
    recordRead(s[i],i<4 ? 0 : -1,now,i<4 ? StationError::None : StationError::ConnectFailed);
    completed[i]=true;
    bool all=true;
    for (bool done:completed) all&=done;
    if (all && !firstRound) firstRound=elapsed;
  }
  printf("rotation=%s first round=%u max age=%u ms\n",separate?"split":"shared",firstRound,maxAge);
  assert(maxAge<kMeasurementLifetimeMs);
  return firstRound ? firstRound : 600000;
}

int main() {
  for (uint32_t start : {1000U,0xffff0000U}) {
    const auto old=simulate(false,start);
    const auto current=simulate(true,start);
    assert(current<old && current<120000);
  }
  StationConfig c[kStations]{};
  StationState s[kStations]{};
  StationReadRetry r[kStations]{};
  bool manual[kStations]{};
  std::mt19937 rng(107);
  auto flag = [&]() { return (rng() & 1) != 0; };
  const uint32_t ages[] = {0, 1999, 2000, 4999, 5000, 14999, 15000, 29999, 30000, 59999, 60000, 70000};
  auto age = [&]() { return ages[rng()%12]; };
  for (unsigned n=0; n<50000; ++n) {
    const uint32_t now = n%2 ? 300 : rng();
    for (unsigned i=0; i<kStations; ++i) {
      auto& a = s[i];
      c[i].mac[0] = flag() ? '1' : 0;
      a.pending = n%4 && !(rng()%5);
      a.busy = !(rng()%8);
      a.groupCommand = n%3 || flag();
      a.commandAttempt = rng()%3;
      a.commandRetryDueMs = now + rng()%3 - 1;
      a.reachable = flag();
      a.observed = int(rng()%12)-1;
      a.observedMs = now-age();
      a.readFailures = rng()%3;
      a.lastReadAttemptMs = flag() ? now-age() : 0;
      a.hasRequest = a.sent = flag();
      a.commandConfirmed = flag();
      a.lastSentMs = now-age();
      r[i].pending = flag();
      r[i].memoryDeferred = flag();
      r[i].generation = rng()%2;
      r[i].dueMs = now + rng()%3 - 1;
      manual[i] = flag();
    }
    const WorkerQueue q{c,s,r,manual,now};
    const int cursor=rng()%16, identify=n%6 ? -1 : 3, resume=rng()%16;
    const bool quiet=flag(), remote=flag(), scan=flag();
    auto old = reference(q,cursor,quiet,remote,identify,scan,resume);
    uint8_t readCursor = cursor;
    auto rust = planWorker(q,cursor,quiet,remote,identify,scan,readCursor,resume);
    assert(old.slot==rust.slot && old.kind==rust.kind && old.resume==rust.resume);
    // An independent cursor can reorder ordinary reads only.
    uint8_t other = (cursor+7)%kStations;
    auto split = planWorker(q,cursor,quiet,remote,identify,scan,other,resume);
    assert(old.kind==split.kind && old.resume==split.resume);
    if (old.kind!=WorkerKind::Read || awaitingConfirmation(s[old.slot],now) ||
        refreshBeforeSlowGroup(s[old.slot],now)) {
      assert(old.slot==split.slot && other==(cursor+7)%kStations);
    } else {
      assert(split.slot>=0 && other==(split.slot+1)%kStations);
    }
    const uint32_t jitter=rng();
    assert(lh_worker_backoff(false,0,jitter)==350+jitter%301);
    assert(lh_worker_backoff(true,n%2,jitter)==600*(1+n%2)+jitter%301);
  }
  puts("BLE worker: 50000 queue, retry and timer comparisons passed");
}
