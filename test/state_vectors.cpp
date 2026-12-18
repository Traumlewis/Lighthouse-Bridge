#include "bridge_core.h"
#include <cstdio>
#include <random>
using namespace bridge;
int main() {
  std::mt19937 rand(126);
  StationState s;
  static const int values[] = {-1, 0, 1, 2, 8, 9, 11, 0x100, 0x101, 0x102};
  uint32_t now = 0xfffff000;
  for (unsigned i = 0; i < 50000; ++i) {
    now += rand() % 35000;
    auto generation = s.generation - (rand() % 5 == 0);
    int observed = values[rand() % 10];
    auto err = StationError(rand() % 8);
    switch (rand() % 5) {
    case 0:
      request(s, Target(rand() % 3), now, rand() % 2);
      break;
    case 1:
      s.busy = true;
      s.pending = false;
      break;
    case 2:
      finishRead(s, generation, observed, now, err, rand() % 576);
      break;
    case 3:
      finish(s, generation, rand() % 2, observed, now, err);
      break;
    default:
      deferGroupCommandRetry(s, generation, rand() % 4, now, rand() % 2);
      break;
    }
    printf("%u %u %u %u %u %u %u %u %u %u %d %u %u %u %u %u %d %u %u %u %u\n",
           unsigned(s.requested), s.hasRequest, s.pending, s.busy, s.sent,
           s.commandConfirmed, s.reading, s.reachable, s.readFailures,
           s.groupCommand, s.bleError, s.lastReadAttemptMs, s.requestedMs,
           s.generation, s.lastSentMs, s.observedMs, s.observed,
           unsigned(s.error), s.commandRetryDueMs, s.commandAttempt,
           s.commandRecoverAddress);
  }
}
