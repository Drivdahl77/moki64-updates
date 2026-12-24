#pragma once
#include <stdint.h>
namespace perf {
inline bool enabled=false;
inline uint64_t ticks(){uint32_t lo,hi;asm volatile("lfence; rdtsc":"=a"(lo),"=d"(hi)::"memory");return (uint64_t(hi)<<32)|lo;}
inline uint64_t reads=0,writes=0,flushes=0,polls=0,timeouts=0;
inline uint64_t read_cycles=0,write_cycles=0,flush_cycles=0;
struct Span {uint64_t& total;uint64_t start;bool on;
 Span(uint64_t& target):total(target),start(enabled?ticks():0),on(enabled){}
 ~Span(){if(on)total+=ticks()-start;}
};
}
