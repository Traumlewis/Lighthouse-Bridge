#include "bridge_core.h"
#include <cassert>
#include <iostream>

void testGroupCommandSchedule() {
  using namespace bridge;
  StationState states[kStations]{};
  for (auto& s : states) request(s, Target::On, 100000, true);
  for (unsigned i = 0; i < 4; ++i) recordRead(states[i], 0, 99000, StationError::None);
  recordRead(states[7], 0, 40000, StationError::None);
  assert(selectStationCommand(states, 7, 100000) == 0);
  auto& real = states[0];
  real.pending = false;
  finish(real, real.generation, true, 8, 102000, StationError::None);
  assert(preferGroupConfirmation(states, states[7], 104000));
  assert(!preferGroupConfirmation(states, states[1], 104000));
  assert(preferGroupConfirmation(states, states[1], 117000));
  assert(selectStationCommand(states, 7, 104000) == 1);
  for (unsigned i = 1; i < 4; ++i) states[i].pending = false;
  const int other = selectStationCommand(states, 7, 104000);
  assert(other == 7 && slowGroupCommand(states[other], 104000));
  assert(!preferGroupConfirmation(states, states[7], 132000));
  recordRead(real, 11, 120000, StationError::None);
  assert(real.commandConfirmed && !preferGroupConfirmation(states, states[7], 120000));
  const auto generation = states[14].generation;
  request(states[14], Target::On, 120001);
  assert(states[14].generation == generation);
  assert(selectStationCommand(states, 7, 120001) == 14);
}

void testGroupRetrySchedule() {
  using namespace bridge;
  StationConfig configs[kStations]{};
  StationState states[kStations]{};
  StationReadRetry readRetries[kStations]{};
  bool refresh[kStations]{};
  unsigned attempts[kStations]{};
  uint32_t now = 100000;
  for (unsigned i = 0; i < kStations; ++i) {
    std::strcpy(configs[i].mac, "C0:00:00:00:00:01");
    if (i < 4) recordRead(states[i], 11, now, StationError::None);
    else request(states[i], Target::On, now, true);
  }
  unsigned cursor = 4;
  for (;;) {
    const int job = selectStationCommand(states, cursor, now);
    if (job < 0) break;
    assert(now < 300000);
    const int read = selectStationRead(configs, states, refresh, readRetries, cursor, now, false, true);
    if (read >= 0) {
      now += 2000;
      recordRead(states[read], 11, now, StationError::None);
      cursor = (read + 1) % kStations;
    } else {
      auto& state = states[job];
      assert(state.commandAttempt == attempts[job]);
      for (unsigned i = 4; i < kStations; ++i) assert(attempts[i] >= attempts[job]);
      state.pending = false;
      state.busy = true;
      now += 3200;
      const unsigned attempt = attempts[job]++;
      if (!deferGroupCommandRetry(state, state.generation, attempt, now + 800, true))
        finish(state, state.generation, false, -1, now, StationError::ConnectFailed);
      cursor = (job + 1) % kStations;
    }
    for (unsigned i = 0; i < 4; ++i) assert(freshMeasurement(states[i], now));
  }
  for (unsigned i = 4; i < kStations; ++i) {
    assert(attempts[i] == 3 && !states[i].pending && !states[i].busy);
    assert(std::strcmp(commandStatus(states[i], now), "failed") == 0);
  }
  auto& state = states[4];
  request(state, Target::On, 0xfffffff0U, true);
  assert(deferGroupCommandRetry(state, state.generation, 0, 20, true));
  assert(selectStationCommand(states, 4, 10) < 0);
  assert(selectStationCommand(states, 4, 20) == 4 && state.commandRecoverAddress);
  const auto generation = state.generation;
  request(state, Target::Sleep, 21, true);
  assert(!deferGroupCommandRetry(state, generation, 0, 22, false));
  assert(selectStationCommand(states, 4, 21) == 4 && state.commandAttempt == 0);
}

void testStationReadSchedule() {
  using namespace bridge;
  StationConfig configs[kStations]{};
  StationState states[kStations]{};
  StationReadRetry retries[kStations]{};
  bool refresh[kStations]{};
  for (auto& config : configs) std::strcpy(config.mac, "C0:00:00:00:00:01");

  // An in-flight retry cannot bypass its minimum delay, even across millis wrap.
  retries[0].pending = true;
  retries[0].dueMs = 15;
  assert(retries[0].matches(states[0]) && !retries[0].due(0xfffffff0U));
  assert(retries[0].due(15));
  ++states[0].generation;
  assert(!retries[0].matches(states[0]));
  retries[0] = StationReadRetry{};

  // Memory deferral is generation-bound and does not become a second attempt.
  const uint32_t deferAt = 0xffffff00U;
  assert(retries[0].deferForMemory(states[0],deferAt));
  assert(!retries[0].pending && retries[0].matches(states[0]));
  assert(!retries[0].due(deferAt+749) && retries[0].due(deferAt+750));
  assert(selectStationRead(configs,states,refresh,retries,0,deferAt,false) == 1);
  assert(selectStationRead(configs,states,refresh,retries,0,deferAt+750,false) == 0);
  assert(!retries[0].deferForMemory(states[0],deferAt+750));
  ++states[0].generation;
  assert(!retries[0].matches(states[0]));
  assert(retries[0].deferForMemory(states[0],400));
  retries[0] = StationReadRetry{};

  // Power verification has priority and is the only read admitted in quiet mode.
  recordRead(states[0], 0, 100, StationError::None);
  recordRead(states[1], 0, 5000, StationError::None);
  assert(selectStationRead(configs, states, refresh, retries, 1, 40000, false) == 0);
  retries[0].pending = true;
  retries[0].generation = states[0].generation;
  retries[0].dueMs = 40500;
  assert(selectStationRead(configs, states, refresh, retries, 0, 40000, false) == 1);
  assert(selectStationRead(configs, states, refresh, retries, 0, 40500, false) == 0);
  retries[0] = StationReadRetry{};
  assert(selectStationRead(configs, states, refresh, retries, 1, 40000, true) == -1);
  request(states[5], Target::On, 39000);
  states[5].pending = false;
  finish(states[5], states[5].generation, true, -1, 39500, StationError::None);
  assert(selectStationRead(configs, states, refresh, retries, 1, 41000, true) == -1);
  assert(selectStationRead(configs, states, refresh, retries, 1, 41500, true) == 5);
  assert(selectStationRead(configs, states, refresh, retries, 1, 41500, false) == 5);
  for (auto& state : states) state = StationState{};

  // Model four real stations and twelve absent peers for five minutes.
  unsigned cursor = 0;
  unsigned attempts[kStations]{};
  for (uint32_t now = 100; now < 300000;) {
    const int picked = selectStationRead(configs, states, refresh, retries, cursor, now, false);
    if (picked < 0) { now += 20; continue; }
    auto& state = states[picked];
    auto& retry = retries[picked];
    ++attempts[picked];
    now += picked < 4 ? 2000 : 3500;
    for (unsigned i = 0; i < 4; ++i)
      if (states[i].observed >= 0) assert(freshMeasurement(states[i], now));
    if (picked < 4 || retry.matches(state)) {
      retry.pending = false;
      recordRead(state, picked < 4 ? 0 : -1, now, StationError::None);
    } else {
      retry.pending = true;
      retry.generation = state.generation;
      retry.dueMs = now + 500;
    }
    cursor = (picked + 1) % kStations;
  }
  for (unsigned count : attempts) assert(count >= 2);
}

int main() {
  using namespace bridge;
  testStationReadSchedule();
  testGroupCommandSchedule();
  testGroupRetrySchedule();
  assert(!matchesTarget(Target::Sleep, 2)); // STANDBY never confirms SLEEP.
  assert(!matchesTarget(Target::On, 1)); // Starting never confirms steady ON.
  // Writing without response is not a physical-state confirmation.
  StationState verification;
  assert(std::strcmp(commandStatus(verification, 0), "none") == 0);
  request(verification, Target::On, 100);
  assert(std::strcmp(commandStatus(verification, 101), "queued") == 0);
  verification.pending = false; verification.busy = true;
  assert(std::strcmp(commandStatus(verification, 102), "sending") == 0);
  finish(verification, verification.generation, true, 0, 200, StationError::None);
  assert(verification.sent && !verification.commandConfirmed);
  assert(std::strcmp(commandStatus(verification, 201), "verifying") == 0);
  assert(readInterval(verification, 201) == 2000 && !hueTargetPending(verification, 201));
  assert(!hueOn(verification, 201)); // Do not extend the approved Alexa window.
  finishRead(verification, verification.generation, 9, 1000, StationError::None, 0);
  assert(!verification.commandConfirmed && measuredOn(verification)); // Starting is not steady ON.
  finishRead(verification, verification.generation, 11, 2000, StationError::None, 0);
  assert(verification.commandConfirmed && !awaitingConfirmation(verification, 2001));
  assert(readInterval(verification, 2001) == 15000);
  assert(std::strcmp(commandStatus(verification, 2001), "confirmed") == 0);
  recordRead(verification, 0, 3000, StationError::None); // Later external switching does not rewrite command history.
  assert(verification.commandConfirmed && !measuredOn(verification));
  request(verification, Target::Sleep, 4000);
  assert(!verification.commandConfirmed);
  verification.pending = false; verification.busy = true;
  finish(verification, verification.generation, true, 0, 4100, StationError::None);
  assert(verification.commandConfirmed && std::strcmp(commandStatus(verification, 4101), "confirmed") == 0);
  request(verification, Target::On, 5000);
  verification.pending = false; verification.busy = true;
  finish(verification, verification.generation, true, -1, 5100, StationError::ReadFailed);
  assert(awaitingConfirmation(verification, 5101) && !freshMeasurement(verification, 5101));
  assert(readInterval(verification, 5101) == 2000);
  assert(awaitingConfirmation(verification, 35099) && !awaitingConfirmation(verification, 35100));
  finishRead(verification, verification.generation, 11, 35100, StationError::None, 0);
  assert(!verification.commandConfirmed && std::strcmp(commandStatus(verification, 35101), "unconfirmed") == 0);
  assert(measuredOn(verification) && freshMeasurement(verification, 35101));
  request(verification, Target::Sleep, 36000);
  verification.pending = false; verification.busy = true;
  finish(verification, verification.generation, false, -1, 36100, StationError::ConnectFailed);
  assert(std::strcmp(commandStatus(verification, 36101), "failed") == 0);
  assert(!awaitingConfirmation(verification, 36101));
  request(verification, Target::On, 0xffffff00U);
  verification.pending = false; verification.busy = true;
  finish(verification, verification.generation, true, 9, 0xfffffff0U, StationError::None);
  assert(awaitingConfirmation(verification, 0x20));
  finishRead(verification, verification.generation, 11, 0x20, StationError::None, 0);
  assert(verification.commandConfirmed);
  // Alexa may briefly expose an accepted in-flight goal; measurements stay real.
  StationState hue;
  recordRead(hue, 0, 100, StationError::None);
  assert(!hueTargetPending(hue, 150) && !hueOn(hue, 150));
  request(hue, Target::On, 200);
  const auto firstGeneration = hue.generation;
  assert(hueTargetPending(hue, 201) && hueOn(hue, 201));
  assert(!measuredOn(hue) && hue.observedMs == 100 && freshMeasurement(hue, 201));
  request(hue, Target::On, 10000);
  assert(hue.requestedMs == 200 && hue.generation == firstGeneration);
  assert(hueTargetPending(hue, 30199) && !hueTargetPending(hue, 30200));
  assert(!hueOn(hue, 30200)); // No indefinite target if worker is delayed/stuck.
  hue.pending = false; hue.busy = true;
  assert(hueOn(hue, 300));
  finish(hue, hue.generation, true, 0, 400, StationError::None);
  assert(!hueTargetPending(hue, 401) && !hueOn(hue, 401));
  request(hue, Target::On, 500); // A new request after completion can retry.
  assert(hue.generation != firstGeneration && hue.requestedMs == 500);
  hue.pending = false; hue.busy = true;
  finish(hue, hue.generation, false, -1, 600, StationError::ConnectFailed);
  assert(!hueTargetPending(hue, 601) && !freshMeasurement(hue, 601));
  recordRead(hue, 11, 700, StationError::None);
  request(hue, Target::Sleep, 800);
  assert(measuredOn(hue) && !hueOn(hue, 801));
  const auto sleepGeneration = hue.generation;
  request(hue, Target::On, 900);
  assert(hue.generation != sleepGeneration && hueOn(hue, 901));
  hue.pending = false; hue.busy = true;
  finish(hue, hue.generation, true, 9, 1000, StationError::None);
  assert(!hueTargetPending(hue, 1001) && hueOn(hue, 1001));
  request(hue, Target::Sleep, 0xfffffff0U);
  assert(hueTargetPending(hue, 0x20) && !hueOn(hue, 0x20));
  assert(!hueTargetPending(hue, static_cast<uint32_t>(0xfffffff0U + 30000U)));
  StationState noMeasurement;
  request(noMeasurement, Target::On, 10);
  assert(hueOn(noMeasurement, 11) && !freshMeasurement(noMeasurement, 11));
  // Legacy HCI report types are enum values. A bitmask test rejects normal
  // connectable ADV_IND (0) and accepts non-connectable types 3 and 4.
  assert(isConnectableLegacyAdvertisement(0)); // ADV_IND
  assert(isConnectableLegacyAdvertisement(1)); // ADV_DIRECT_IND
  assert(!isConnectableLegacyAdvertisement(2)); // ADV_SCAN_IND
  assert(!isConnectableLegacyAdvertisement(3)); // ADV_NONCONN_IND
  assert(!isConnectableLegacyAdvertisement(4)); // SCAN_RSP
  assert(!isConnectableLegacyAdvertisement(255));
  Target target = Target::On;
  assert(parseTarget("sleep", target) && static_cast<uint8_t>(target) == 0x00);
  assert(parseTarget("on", target) && static_cast<uint8_t>(target) == 0x01);
  for (auto invalid : {"standby", "off", "0", "2", "ON", "", "sleep now"})
    assert(!parseTarget(invalid, target));
  assert(!parseTarget(nullptr, target));
  assert(std::strcmp(observedName(0x01), "booting") == 0);
  assert(std::strcmp(observedName(0x0b), "on") == 0);
  assert(std::strcmp(observedName(0x02), "standby") == 0);
  char mac[18]{};
  assert(normalizeMac("aa:bb:cc:dd:ee:ff", mac));
  assert(std::strcmp(mac, "AA:BB:CC:DD:EE:FF") == 0);
  for (auto invalid : {"", "aabbccddeeff", "GG:BB:CC:DD:EE:FF", "AA-BB-CC-DD-EE-FF"})
    assert(!normalizeMac(invalid, mac));
  assert(validName("Base station 1"));
  for (auto invalid : {"", "   ", "a\"b", "a\\b", "a<b", "a\nb", "a&b"})
    assert(!validName(invalid));
  StationState state;
  assert(!state.hasRequest && !state.pending); // Boot never sends SLEEP.
  request(state, Target::On);
  auto old = state.generation;
  request(state, Target::On);
  assert(state.generation == old && state.pending);
  state.pending = false;
  state.busy = true;
  request(state, Target::On);
  assert(state.generation == old && !state.pending && state.busy);
  request(state, Target::Sleep);
  finish(state, old, true, 0x08, 10, StationError::None);
  assert(state.pending && !state.sent && state.requested == Target::Sleep);
  assert(!state.commandConfirmed);
  state.pending = false;
  finish(state, state.generation, false, -1, 20, StationError::ConnectFailed);
  assert(!state.sent && state.error == StationError::ConnectFailed);
  assert(state.observed == 0x08); // Failed read does not invent a state.
  request(state, Target::Sleep);
  state.pending = false;
  finish(state, state.generation, true, 0x00, 30, StationError::None);
  assert(state.sent && state.lastSentMs == 30 && state.observedMs == 30);
  // Background measurements stay separate from requested targets.
  request(state, Target::On);
  recordRead(state, 0x00, 100, StationError::None);
  assert(!measuredOn(state));
  assert(freshMeasurement(state, 110));
  recordRead(state, 0x0b, 200, StationError::None);
  assert(measuredOn(state) && freshMeasurement(state, 210));
  recordRead(state, -1, 300, StationError::ConnectFailed);
  assert(state.observed == 0x0b && freshMeasurement(state, 301));
  assert(state.observedMs == 200 && state.readFailures == 1);
  assert(readInterval(state, 301) == 5000);
  recordRead(state, -1, 5300, StationError::ConnectFailed);
  assert(!freshMeasurement(state, 5301) && state.readFailures == 2);
  assert(state.observedMs == 200 && readInterval(state, 5301) == 30000);
  recordRead(state, 0x0b, 5400, StationError::None);
  assert(state.readFailures == 0 && state.error == StationError::None && freshMeasurement(state, 5401));
  assert(readInterval(state, 5401) == 15000);
  recordRead(state, 0x02, 400, StationError::None);
  assert(!measuredOn(state));
  recordRead(state, 0x01, 500, StationError::None);
  assert(measuredOn(state));
  assert(!freshMeasurement(state, 60500));
  recordRead(state, 0x00, 0xfffffff0U, StationError::None);
  assert(freshMeasurement(state, 10)); // millis wraparound.
  recordRead(state, -1, 20, StationError::ReadFailed);
  assert(freshMeasurement(state, 21) && state.observedMs == 0xfffffff0U);
  assert(!freshMeasurement(state, 60000)); // Grace never extends the reading's age.
  StationState neverRead;
  recordRead(neverRead, -1, 100, StationError::ConnectFailed);
  assert(!freshMeasurement(neverRead, 101)); // No fake initial state.
  for (unsigned i = 0; i < 300; ++i) recordRead(neverRead, -1, 200 + i, StationError::ConnectFailed);
  assert(neverRead.readFailures == 255); // Saturate instead of reviving after overflow.
  state.pending = false; state.busy = true;
  finish(state, state.generation, true, -1, 70000, StationError::ReadFailed);
  assert(!freshMeasurement(state, 70001) && !state.commandConfirmed && readInterval(state, 70001) == 2000);
  StationState replaced;
  replaced.reading = true;
  const auto oldRead = replaced.generation;
  ++replaced.generation; // Reassignment or a newer user command.
  finishRead(replaced, oldRead, 0x0b, 100, StationError::None, 0);
  assert(!replaced.reading && replaced.observed == -1);
  finishRead(replaced, replaced.generation, 0x00, 200, StationError::None, 0);
  assert(freshMeasurement(replaced, 201) && replaced.observed == 0);
  std::cout << "Core tests passed (ON/SLEEP, validation, superseded commands, failures).\n";
}
