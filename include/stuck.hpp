// MOKI 64 0.108.2: the person clicks or types in the Dell Browser and no picture comes. That can be all right (nothing on the page changed), so MOKI asks for the
// whole picture: a Dell that works always sends that. No answer, though the Dell talks to us otherwise: the sharing there is stuck, so connect again.
// Pure rules: tests/stuck.cpp. The rest is in kernel/remote.inc; LAG shows the counts.
#pragma once
#include <stdint.h>
namespace stuck{
constexpr uint32_t patience=3000,answer_time=8000;
enum Do:unsigned{Nothing,Ask,Reconnect};
struct Watch{
 enum State:uint8_t{Fine,Waiting,Asked};State state=Fine;bool forgot=false;uint32_t since=0,seq=0;
 uint32_t asked=0,forgotten=0,old=0,same=0,again=0;                              // asked: how often; forgotten: MOKI had no question out; old, same: the whole picture was another one, or the one we had; again: no answer, connected again
 void reset(){asked=forgotten=old=same=again=0;}
 void drop(){state=Fine;}
 void input(uint32_t now){if(state==Fine){state=Waiting;since=now;}}
 // Something of a picture arrived.
 void sign(){if(state==Waiting)state=Fine;}
 void coming(uint32_t now){if(state==Asked)since=now;}                             // a long answer on a slow line is an answer
 // A picture is whole. differs: it is not the one we had.
 void picture(bool differs){if(state==Asked)++(differs?old:same);state=Fine;}
 // Every round. question: our program has a question for a picture out. talk: a number that grows whenever the Dell says anything at all.
 Do look(uint32_t now,bool question,uint32_t talk){
  if(state==Waiting&&now-since>=patience){state=Asked;since=now;seq=talk;++asked;if(!question)++forgotten;return Ask;}
  if(state==Asked&&now-since>=answer_time){
   if(talk==seq)return Nothing;                                                  // it says nothing at all: that is the network, and remote.inc looks after it
   state=Fine;++again;return Reconnect;}
  return Nothing;}
};
}
