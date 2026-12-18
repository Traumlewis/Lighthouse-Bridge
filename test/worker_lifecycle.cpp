#include "rs_worker.h"
#include <cassert>
#include <cstdio>
#include <random>
using namespace bridge;
#ifndef LH_NATIVE_IDF
namespace bridge {
extern "C" uint32_t lh_worker_backoff(bool write, uint8_t attempt, uint32_t random) {
  return (write ? 600U * (attempt + 1U) : 350U) + random % 301;
}
}
#endif
// A RAM delay on a retry must not repeat recovery or create a third attempt.
static void recoverySequence() {
  StationState s{};
  StationReadRetry r{};
  WorkerJob j{};
  bool manual = false;
  uint32_t now = UINT32_MAX - 100;
  auto take = [&]() { lh_worker_take(&s, &r, &manual, now, WorkerKind::Read, &j); };
  take();
  lh_worker_read_done(&s, &r, &j, now, true, false, -1, StationError::ConnectFailed,
                      574, true, true, 0);
  assert(r.pending && r.recoverAddress && r.dueMs == 249 && !s.readFailures);
  now = r.dueMs;
  take();
  assert(j.retry && j.recover);
  auto fail = [&]() {
    return lh_worker_read_done(&s, &r, &j, now, true, false, -1, StationError::NoMemory,
                               0, false, true, 0);
  };
  assert(fail() == ReadOutcome::Deferred);
  assert(r.pending && r.memoryDeferred && !r.recoverAddress && r.dueMs == 999);
  now = r.dueMs;
  take();
  assert(j.retry && !j.recover);
  assert(fail() == ReadOutcome::Normal);
  assert(!r.pending && !r.memoryDeferred && s.readFailures == 1);
  manual = true;
  take();
  assert(j.manual && !manual);
  assert(fail() == ReadOutcome::Normal && r.pending && r.manuallyRequested);
  now = r.dueMs;
  take();
  ++s.generation;
  assert(!lh_worker_resume(&s, &j, now, false, false));
  assert(fail() == ReadOutcome::Normal && !r.pending && s.readFailures == 1 && !s.reading);
}

int main() {
  recoverySequence();
  for (int mask = 0; mask < 16; ++mask) {
    for (int slot = -1; slot < 16; ++slot) {
      uint8_t cursor = 7;
      auto wait = lh_worker_exit(mask & 1, mask & 2, mask & 4, slot, &cursor);
      auto admission = lh_worker_admit(mask & 2, mask & 8, mask & 4);
      printf("%u %u %u\n", wait, cursor, admission);
    }
  }
  std::mt19937 rng(128);
  auto flag = [&]() { return bool(rng() & 1); };
  constexpr int values[] = {-1, 0, 1, 2, 0x100, 0x101, 0x102};
  for (int i = 0; i < 50000; ++i) {
    uint32_t now = i % 2 ? UINT32_MAX - 100 : rng();
    StationState s{};
    s.generation = rng();
    s.requested = Target(rng() % 3);
    s.hasRequest = s.sent = flag();
    s.lastSentMs = now - (29999 + rng() % 3);
    s.commandAttempt = rng() % 3;
    s.commandRecoverAddress = flag();
    s.readFailures = rng();
    bool manual = flag();
    StationReadRetry r{s.generation - unsigned(flag()), 123, flag(), flag(), flag(), flag()};
    WorkerJob j{};
    auto kind = i % 4 ? WorkerKind::Read : WorkerKind::Write;
    s.pending = kind == WorkerKind::Write;
    lh_worker_take(&s, &r, &manual, now, kind, &j);
    if (rng() % 7 == 0) ++s.generation;
    bool blocked = flag(), restricted = flag();
    bool resume = lh_worker_resume(&s, &j, now, blocked, restricted);
    int value = values[rng() % 7];
    bool v1 = flag(), remote = flag(), sent = flag();
    bool done = lh_worker_write_done(v1, remote, s.requested, sent, value);
    if (kind == WorkerKind::Write) {
      s.groupCommand = flag();
      bool confirmed = false;
      bool retryAddress = flag();
      auto wait = lh_worker_after_write(&s, &j, now, rng(), retryAddress, sent, value,
                                         StationError::WriteFailed, 574, done, &confirmed);
      printf("%u %u %u %u %u %u %u %u %u %u %u\n", wait, confirmed, j.recover, j.attempt,
             s.pending, s.busy, s.commandAttempt, s.commandRetryDueMs, s.commandRecoverAddress,
             s.commandConfirmed, s.lastSentMs);
      continue;
    }
    printf("%u %u %u %u %u %u %u %u %u %u %u %u %u ", j.generation, unsigned(j.target),
           j.attempt, j.recover, j.retry, j.manual, j.confirmation, s.pending, s.busy,
           s.reading, manual, resume, done);
    bool allowed = rng() % 5, ok = flag(), recover = flag(), defer = flag();
    auto error = flag() ? StationError::NoMemory : StationError::ReadFailed;
    auto result = lh_worker_read_done(&s, &r, &j, now, allowed, ok, value, error, 574, recover, defer, rng());
    printf("%u %u %u %u %u %u %u %u %u %u %u %d %u %u %d\n", unsigned(result),
           r.generation, r.dueMs, r.pending, r.recoverAddress, r.memoryDeferred, r.manuallyRequested,
           s.commandConfirmed, s.reading, s.lastReadAttemptMs, s.readFailures, s.observed,
           s.reachable, unsigned(s.error), s.bleError);
  }
}
