#pragma once
#include "bridge_core.h"

namespace bridge {
static_assert(kStations == 16 && kCommandAttempts == 3, "Rust worker queue limits");
struct WorkerRow {
  uint32_t age, sinceRead;
  int32_t observed;
  uint8_t attempt, failures;
  bool pending, group, commandDue, fresh, confirm, urgent;
  bool eligible, refresh, retry, due, manual, reachable, never;
};
enum class WorkerKind : uint8_t { Idle, Write, Read, Identify, Scan };
struct WorkerPlan { int8_t slot; WorkerKind kind; bool resume; };
static_assert(sizeof(WorkerRow) == 28 && sizeof(WorkerPlan) == 3, "Rust worker layout");
struct WorkerQueue {
  const StationConfig* configs;
  const StationState* states;
  const StationReadRetry* retries;
  const bool* manual;
  uint32_t now;
};
extern "C" void lh_worker_plan(const void*, void (*)(const void*, uint8_t, WorkerRow*),
                               uint8_t, bool, bool, int8_t, bool, int8_t, uint8_t*, WorkerPlan*);
extern "C" uint32_t lh_worker_backoff(bool, uint8_t, uint32_t);

inline void loadWorkerRow(const void* ctx, uint8_t i, WorkerRow* row) {
  const auto& q = *static_cast<const WorkerQueue*>(ctx);
  const auto& s = q.states[i];
  const auto& retry = q.retries[i];
  *row = {q.now - s.observedMs, q.now - s.lastReadAttemptMs, s.observed,
          s.commandAttempt, s.readFailures, s.pending, s.groupCommand,
          !s.commandAttempt || q.now - s.commandRetryDueMs < 0x80000000U,
          freshMeasurement(s,q.now), awaitingConfirmation(s,q.now),
          q.now - s.lastSentMs >= kCommandConfirmationWindowMs / 2,
          q.configs[i].mac[0] && !s.pending && !s.busy, refreshBeforeSlowGroup(s,q.now),
          retry.matches(s), retry.due(q.now), q.manual[i], s.reachable, !s.lastReadAttemptMs};
}

// Caller holds the worker lock for the entire synchronous borrow.
inline WorkerPlan planWorker(const WorkerQueue& q, unsigned cursor, bool quiet, bool remote,
                             int identify, bool scan, uint8_t& readCursor, int resume = -1) {
  WorkerPlan out{};
  lh_worker_plan(&q, loadWorkerRow, cursor, quiet, remote, identify, scan, resume, &readCursor, &out);
  return out;
}
}

namespace bridge {
struct WorkerJob {
  uint32_t generation;
  Target target;
  uint8_t attempt;
  bool recover, retry, manual, confirmation;
};
enum class ReadOutcome : uint8_t { Normal, Deferred, Confirmed };
static_assert(sizeof(WorkerJob)==12 && sizeof(StationReadRetry)==12 &&
              unsigned(StationError::NoMemory)==1, "Worker ABI");
#ifdef LH_NATIVE_IDF
extern "C" void lh_worker_take(StationState*, const StationReadRetry*, bool*, uint32_t, WorkerKind, WorkerJob*);
extern "C" bool lh_worker_resume(const StationState*, const WorkerJob*, uint32_t, bool, bool);
extern "C" bool lh_worker_write_done(bool, bool, Target, bool, int);
extern "C" ReadOutcome lh_worker_read_done(StationState*, StationReadRetry*, const WorkerJob*, uint32_t,
                                           bool, bool, int, StationError, int, bool, bool, uint32_t);
#else
inline void lh_worker_take(StationState* s, const StationReadRetry* r, bool* manual,
                           uint32_t now, WorkerKind kind, WorkerJob* j) {
  *j = {};
  j->generation = s->generation;
  if (kind == WorkerKind::Write) {
    j->target = s->requested;
    j->attempt = s->commandAttempt;
    j->recover = j->attempt && s->commandRecoverAddress;
    s->pending = false;
    s->busy = true;
  } else if (kind == WorkerKind::Read) {
    j->retry = r->pending && r->matches(*s);
    j->recover = j->retry && r->recoverAddress;
    j->manual = *manual || (j->retry && r->manuallyRequested);
    j->confirmation = awaitingConfirmation(*s, now);
    *manual = false;
    s->reading = true;
  }
}
inline bool lh_worker_resume(const StationState* s, const WorkerJob* j, uint32_t now,
                             bool blocked, bool restricted) {
  return !blocked && s->generation == j->generation && (!restricted || awaitingConfirmation(*s, now));
}
inline bool lh_worker_write_done(bool v1, bool remote, Target target, bool sent, int value) {
  return sent && (remote || !v1 || !knownV1Command(value) || matchesTarget(target, value));
}
inline ReadOutcome lh_worker_read_done(StationState* state, StationReadRetry* retry,
                                       const WorkerJob* j, uint32_t now, bool allowed, bool ok,
                                       int value, StationError error, int ble, bool recover,
                                       bool defer, uint32_t random) {
  auto& s = *state;
  auto& r = *retry;
  s.reading = false;
  if (s.generation != j->generation) r = {};
  else if (allowed) {
    if (defer && error == StationError::NoMemory && !j->manual && !j->confirmation && r.deferForMemory(s, now)) {
      if (j->retry) r.recoverAddress = false;
      return ReadOutcome::Deferred;
    }
    if (!j->retry && !ok) {
      if (!r.matches(s)) r = {};
      r.generation = j->generation;
      r.dueMs = now + lh_worker_backoff(false, 0, random);
      r.pending = true;
      r.recoverAddress = recover;
      r.manuallyRequested = j->manual;
    } else {
      r = {};
      const bool before = s.commandConfirmed;
      finishRead(s, j->generation, value, now, error, ble);
      if (!before && s.commandConfirmed) return ReadOutcome::Confirmed;
    }
  }
  return ReadOutcome::Normal;
}
#endif
}

namespace bridge {
#ifdef LH_NATIVE_IDF
extern "C" uint32_t lh_worker_after_write(StationState*, WorkerJob*, uint32_t, uint32_t, bool,
                                         bool, int, StationError, int, bool, bool*);
extern "C" uint8_t lh_worker_admit(bool, bool, bool);
extern "C" uint32_t lh_worker_exit(bool, bool, bool, int8_t, uint8_t*);
#else
inline uint32_t lh_worker_after_write(StationState* s, WorkerJob* job, uint32_t now,
                                      uint32_t random, bool recover, bool sent, int value,
                                      StationError error, int ble, bool done, bool* confirmed) {
  if (!done && job->attempt + 1U < kCommandAttempts && s->generation == job->generation) {
    const auto delay = lh_worker_backoff(true, job->attempt, random);
    if (deferGroupCommandRetry(*s, job->generation, job->attempt, now + delay, recover)) return UINT32_MAX;
    ++job->attempt;
    job->recover = recover;
    return delay;
  }
  finish(*s, job->generation, sent, value, now, error);
  s->bleError = ble;
  *confirmed = s->generation == job->generation && s->commandConfirmed;
  return 0;
}
inline uint8_t lh_worker_admit(bool paused, bool dashboard, bool quiet) {
  return paused || dashboard ? 0 : quiet ? 2 : 1;
}
inline uint32_t lh_worker_exit(bool remote, bool paused, bool linked, int8_t selected, uint8_t* cursor) {
  if (selected >= 0) *cursor = (selected + 1) % kStations;
  return remote && paused && !linked ? 0 : selected >= 0 ? 150 : 20;
}
#endif
}
