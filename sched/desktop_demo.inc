// Included only in an opt-in kernel. All contexts are owned by this module.
#include "../sched/tasks.hpp"

namespace desktop_tasks {
tasks::Queue queue;
unsigned remaining[] = {2, 4, 3};
bool started;
bool reported;
char message[192];
unsigned written, sent;

void append(const char* text) {
 while (*text && written < sizeof(message)) message[written++] = *text++;
}

void flush_byte() {
 if (sent < written && (in(0x3fd) & 0x20))
  out(0x3f8, static_cast<uint8_t>(message[sent++]));
}

tasks::Result step(void* context) {
 auto& count = *static_cast<unsigned*>(context);
 --count;
 return {count ? tasks::Action::Yield : tasks::Action::Done, 0};
}

void counter(const char* label, uint64_t value) {
 char digits[24];
 gui::decimal(value, digits);
 append(label);
 append(digits);
}

void tick() {
 flush_byte();
 if (reported) return;
 if (!started) {
  started = true;
  for (unsigned& count : remaining) {
   tasks::Id id{};
   if (queue.submit(step, &count, nullptr, id) != tasks::Status::Ok) {
    append("TASK DEMO: submit failed\n");
    reported = true;
    return;
   }
  }
 }
 queue.pump_one();
 auto stats = queue.counts();
 if (stats.completed == 3) {
  append("TASK DEMO");
  counter(" created=", stats.created);
  counter(" completed=", stats.completed);
  counter(" canceled=", stats.canceled);
  counter(" failed=", stats.failed);
  counter(" ready=", stats.ready);
  counter(" waiting=", stats.waiting);
  counter(" max_steps=", stats.max_steps_per_pump);
  counter(" max_pending=", stats.max_pending);
  append("\n");
  reported = true;
 }
}
}
