#include "validate.hpp"
#include <cassert>
int main(){
 using joe::framebuffer;
 assert(framebuffer(1024,768,4096,32,1,8,8,8,16,8,0));
 assert(!framebuffer(1024,768,1024,32,1,8,8,8,16,8,0));
 assert(!framebuffer(1024,768,4096,32,1,8,8,8,8,8,0));
 assert(!framebuffer(1024,768,4096,24,1,8,8,8,16,8,0));
 assert(!framebuffer(UINT64_MAX,768,4096,32,1,8,8,8,16,8,0));
 assert(!framebuffer(1024,768,4096,32,1,8,8,8,25,8,0));
 assert(!joe::span(UINT64_MAX-2,4));assert(!joe::span(0,0));assert(joe::span(4096,4096));
}
