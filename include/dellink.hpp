// MOKI 64 0.108.0: what the Dell Browser's program (apps/user/dell_app.cpp, slot 18) and MOKI tell each other. The program does the part that works on what
// comes from outside: SSH, RFB, squeezed data, JPEG. MOKI keeps the network connection, the password form, the list of known computers and the window.
// There is one call, 119: swap(Say*, Answer*). MOKI takes the bytes that are to be sent, copies the new part of the picture, and answers with what came.
// When there is nothing to do for either, the program sleeps in that call (it uses no processor) until rw_tick() in kernel/remote.inc wakes it.
#pragma once
#include <stdint.h>
namespace dl{
constexpr unsigned slot=18,call_swap=119,ev_max=64,in_cap=65536,clip_in_cap=16000,clip_out_cap=65536;
struct Event{uint32_t kind,a,b,c;};                                              // Pointer: x, y, buttons. Key: what, down. Paste: the text in clip_in is new, a bytes of it
enum EventKind:uint32_t{Pointer=1,Key=2,Paste=3};
struct Say{
 uint32_t step=0,error=0,seq=0;uint8_t hash[32]={};                             // of ssh2::Client; hash: the other computer's key
 uint32_t updates=0,half=0,sharings=0,pieces=0,running=0;                        // half: a part of a picture is here; running: RFB is past its greeting
 uint32_t over=0,failed=0,said=0;char text[200]={};                              // over: they said why (text); failed: damaged (text); said: a line for the person
 uint32_t w=0,h=0,changed=0,x0=0,y0=0,x1=0,y1=0;                                  // changed: the picture is whole again; this part of it is new
 uint32_t asked=0,got=0;                                                        // asked: a question for a picture is out; got: grows with every byte of the shared screen
 uint32_t out_n=0,clip_n=0,idle=0,room=0;                                        // idle: nothing left to do here; room: how many events may come
 uint64_t px=0,out=0,in=0,clip=0,clip_in=0;                                      // where these are in the program: picture (w pixels a row), to send, space for what came (in_cap), copied there (clip_n), space for a paste (clip_in_cap)
};
enum Order:uint32_t{Start=1,Trust=2,Distrust=4,Login=8,Ping=16,Refresh=32};                    // Refresh: ask for the whole picture, whatever is out already
struct Answer{
 uint32_t took=0,in_n=0,order=0,hidden=0,w=0,h=0,ev_n=0;                          // took: bytes of out that are on their way; w, h: the size the window has
 uint8_t seed[128]={};char user[96]={},pass[128]={};
 Event ev[ev_max]={};
};
}
