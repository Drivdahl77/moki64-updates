#include "../sched/tasks.hpp"
#include <cassert>
#include <vector>
#include <cstdio>

using namespace tasks;
struct Context {
 unsigned index{}, left{}, cleaned{};
 Action final = Action::Done;
 unsigned detail{};
 std::vector<unsigned>* trace{};
 Queue* nested{};
};

Result step(void* opaque) {
 auto& c = *static_cast<Context*>(opaque);
 if (c.nested) assert(c.nested->pump_one() == Status::Reentrant);
 if (c.trace) c.trace->push_back(c.index);
 if (--c.left) return {Action::Yield, 0};
 return {c.final, c.detail};
}
void cleanup(void* opaque) {
 auto& c = *static_cast<Context*>(opaque);
 ++c.cleaned;
 if (c.nested) assert(c.nested->pump_one() == Status::Reentrant);
}
Id submit(Queue& queue, Context& c) {
 Id id{};
 assert(queue.submit(step, &c, cleanup, id) == Status::Ok);
 return id;
}
Info query(const Queue& queue, Id id) {
 Info info{};
 assert(queue.query(id, info) == Status::Ok);
 return info;
}

int main() {
 Queue queue;
 std::vector<unsigned> trace;
 Context a{1, 2, 0, Action::Done, 0, &trace};
 Context b{2, 4, 0, Action::Done, 0, &trace};
 Context c{3, 3, 0, Action::Done, 0, &trace};
 Id first = submit(queue, a);
 Id second = submit(queue, b);
 Id third = submit(queue, c);
 assert(queue.reap(first) == Status::StateConflict);
 const std::vector<unsigned> expected{1, 2, 3, 1, 2, 3, 2, 3, 2};
 for (unsigned i = 0; i < expected.size(); ++i) {
  assert(queue.pump_one() == Status::Ok);
  assert(trace.size() == i + 1);
 }
 assert(trace == expected && a.cleaned == 1 && b.cleaned == 1 && c.cleaned == 1);
 assert(queue.counts().max_steps_per_pump == 1);
 assert(query(queue, first).state == State::Finished);
 assert(queue.cancel(first) == Status::StateConflict);
 assert(queue.cancel({99, 1}) == Status::Invalid);
 for (Id id : {first, second, third}) assert(queue.reap(id) == Status::Ok);
 puts("PASS B03 B04 B08 and host work budget B13");

 Context wait{1, 1, 0, Action::Wait, 42};
 Id waiting = submit(queue, wait);
 assert(first.slot == waiting.slot && first.generation != waiting.generation);
 assert(queue.cancel(first) == Status::Invalid);
 assert(queue.pump_one() == Status::Ok);
 for (unsigned i = 0; i < 12; ++i) assert(queue.pump_one() == Status::Ok);
 assert(query(queue, waiting).steps == 1 && queue.counts().waiting == 1);
 assert(queue.wake(waiting, 41) == Status::StateConflict);
 wait.left = 1;
 wait.final = Action::Done;
 assert(queue.wake(waiting, 42) == Status::Ok);
 assert(queue.pump_one() == Status::Ok && wait.cleaned == 1);
 assert(query(queue, waiting).steps == 2);
 assert(queue.reap(waiting) == Status::Ok);

 Context canceled{1, 1};
 Id ready = submit(queue, canceled);
 assert(queue.cancel(ready) == Status::Ok && canceled.cleaned == 1);
 assert(query(queue, ready).cancellation_requested);
 assert(queue.cancel(ready) == Status::StateConflict);
 assert(queue.pump_one() == Status::Ok && canceled.left == 1);
 assert(queue.reap(ready) == Status::Ok);

 Context canceled_wait{1, 1, 0, Action::Wait, 42};
 waiting = submit(queue, canceled_wait);
 assert(queue.pump_one() == Status::Ok);
 assert(queue.cancel(waiting) == Status::Ok && canceled_wait.cleaned == 1);
 assert(queue.wake(waiting, 42) == Status::StateConflict);
 assert(queue.pump_one() == Status::Ok && query(queue, waiting).steps == 1);
 assert(queue.reap(waiting) == Status::Ok);
 puts("PASS B05 B06 B07 B09");

 Context full[Queue::capacity]{};
 Id ids[Queue::capacity]{};
 for (unsigned i = 0; i < Queue::capacity; ++i) {
  full[i].left = 1;
  ids[i] = submit(queue, full[i]);
 }
 Id extra{};
 assert(queue.submit(step, &canceled, cleanup, extra) == Status::Full);
 assert(queue.counts().max_pending == Queue::capacity);
 for (unsigned i = 0; i < Queue::capacity; ++i) assert(queue.pump_one() == Status::Ok);
 for (unsigned i = 0; i < Queue::capacity; ++i) {
  assert(full[i].cleaned == 1 && query(queue, ids[i]).state == State::Finished);
  assert(queue.reap(ids[i]) == Status::Ok);
 }
 Context failure{1, 1, 0, Action::Error, 7, nullptr, &queue};
 Id failed = submit(queue, failure);
 assert(queue.pump_one() == Status::Ok && failure.cleaned == 1);
 assert(query(queue, failed).state == State::Failed && query(queue, failed).detail == 7);
 Context invalid{1, 1, 0, Action::Wait};
 Id bad = submit(queue, invalid);
 assert(queue.pump_one() == Status::Ok && invalid.cleaned == 1);
 assert(query(queue, bad).detail == Queue::invalid_result);
 assert(queue.counts().failed == 2 && queue.counts().canceled == 2);
 printf("PASS B10 B11 B12 B17 static queue %zu bytes\n", sizeof(Queue));
}
