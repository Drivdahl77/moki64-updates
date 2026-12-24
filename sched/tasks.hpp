#pragma once
#include <stddef.h>
#include <stdint.h>

namespace tasks {
enum class State { Free, Ready, Waiting, Running, Finished, Canceled, Failed };
enum class Action { Yield, Wait, Done, Error };
enum class Status { Ok, Invalid, Full, StateConflict, Reentrant };
struct Id { unsigned slot; uint64_t generation; };
struct Result { Action action; unsigned detail; };
using Step = Result (*)(void*);
using Cleanup = void (*)(void*);
struct Info {
 State state{};
 uint64_t steps{};
 unsigned detail{};
 bool cancellation_requested{};
};
struct Counters {
 uint64_t created{}, completed{}, canceled{}, failed{};
 unsigned ready{}, waiting{}, max_steps_per_pump{}, max_pending{};
};

class Queue {
public:
 static constexpr unsigned capacity = 8;
 static constexpr unsigned budget = 1;

 Queue() = default;
 Queue(const Queue&) = delete;
 Queue& operator=(const Queue&) = delete;

 Status submit(Step step, void* context, Cleanup cleanup, Id& id) {
  if (pumping) return Status::Reentrant;
  if (!step) return Status::Invalid;
  for (unsigned i = 0; i < capacity; ++i) {
   Entry& entry = entries[i];
   if (entry.info.state != State::Free || entry.generation == UINT64_MAX) continue;
   ++entry.generation;
   entry.info = {State::Ready, 0, 0, false};
   entry.step = step;
   entry.context = context;
   entry.cleanup = cleanup;
   id = {i, entry.generation};
   ++totals.created;
   unsigned pending = counts().ready + counts().waiting;
   if (pending > totals.max_pending) totals.max_pending = pending;
   verify();
   return Status::Ok;
  }
  return Status::Full;
 }

 Status query(Id id, Info& info) const {
  const Entry* entry = lookup(id);
  if (!entry) return Status::Invalid;
  info = entry->info;
  return Status::Ok;
 }

 Status wake(Id id, unsigned reason) {
  if (pumping) return Status::Reentrant;
  Entry* entry = lookup(id);
  if (!entry) return Status::Invalid;
  if (entry->info.state != State::Waiting || entry->info.detail != reason)
   return Status::StateConflict;
  entry->info.state = State::Ready;
  entry->info.detail = 0;
  verify();
  return Status::Ok;
 }

 Status cancel(Id id) {
  if (pumping) return Status::Reentrant;
  Entry* entry = lookup(id);
  if (!entry) return Status::Invalid;
  if (entry->info.state != State::Ready && entry->info.state != State::Waiting)
   return Status::StateConflict;
  entry->info.cancellation_requested = true;
  pumping = true;
  finish(*entry, State::Canceled, 0);
  pumping = false;
  verify();
  return Status::Ok;
 }

 Status reap(Id id) {
  if (pumping) return Status::Reentrant;
  Entry* entry = lookup(id);
  if (!entry) return Status::Invalid;
  if (!terminal(entry->info.state)) return Status::StateConflict;
  entry->info = {};
  verify();
  return Status::Ok;
 }

 Status pump_one() {
  if (pumping) return Status::Reentrant;
  for (unsigned offset = 0; offset < capacity; ++offset) {
   unsigned index = (next + offset) % capacity;
   Entry& entry = entries[index];
   if (entry.info.state != State::Ready) continue;
   next = (index + 1) % capacity;
   pumping = true;
   entry.info.state = State::Running;
   ++entry.info.steps;
   totals.max_steps_per_pump = budget;
   Result result = entry.step(entry.context);
   switch (result.action) {
    case Action::Yield: entry.info.state = State::Ready; break;
    case Action::Wait:
     if (!result.detail) finish(entry, State::Failed, invalid_result);
     else {
      entry.info.state = State::Waiting;
      entry.info.detail = result.detail;
     }
     break;
    case Action::Done: finish(entry, State::Finished, 0); break;
    case Action::Error: finish(entry, State::Failed, result.detail); break;
    default: finish(entry, State::Failed, invalid_result); break;
   }
   pumping = false;
   break;
  }
  verify();
  return Status::Ok;
 }

 Counters counts() const {
  Counters result = totals;
  for (const Entry& entry : entries) {
   result.ready += entry.info.state == State::Ready;
   result.waiting += entry.info.state == State::Waiting;
  }
  return result;
 }

 static constexpr unsigned invalid_result = UINT32_MAX;

private:
 struct Entry {
  uint64_t generation{};
  Info info{};
  Step step{};
  void* context{};
  Cleanup cleanup{};
 };
 Entry entries[capacity]{};
 Counters totals{};
 unsigned next{};
 bool pumping{};

 static bool terminal(State state) {
  return state == State::Finished || state == State::Canceled || state == State::Failed;
 }

 Entry* lookup(Id id) {
  if (id.slot >= capacity) return nullptr;
  Entry& entry = entries[id.slot];
  return entry.info.state != State::Free && entry.generation == id.generation ? &entry : nullptr;
 }
 const Entry* lookup(Id id) const {
  if (id.slot >= capacity) return nullptr;
  const Entry& entry = entries[id.slot];
  return entry.info.state != State::Free && entry.generation == id.generation ? &entry : nullptr;
 }

 void finish(Entry& entry, State state, unsigned detail) {
  entry.info.state = state;
  entry.info.detail = detail;
  totals.completed += state == State::Finished;
  totals.canceled += state == State::Canceled;
  totals.failed += state == State::Failed;
  Cleanup cleanup = entry.cleanup;
  void* context = entry.context;
  entry.cleanup = nullptr;
  entry.context = nullptr;
  entry.step = nullptr;
  if (cleanup) cleanup(context);
 }

 void verify() const {
#ifdef MOKI_TASK_DEBUG
  for (const Entry& entry : entries) {
   State state = entry.info.state;
   bool live = state == State::Ready || state == State::Waiting;
   if (state == State::Running || live != bool(entry.step) ||
       (state == State::Waiting && !entry.info.detail) ||
       (state != State::Free && !entry.generation) ||
       (!live && (entry.cleanup || entry.context))) __builtin_trap();
  }
#endif
 }
};
}
