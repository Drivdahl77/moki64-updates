#pragma once
// assert(x): stops the program and says where when x is not true
#ifdef __cplusplus
extern "C" {
#endif
void mk_assert(const char* what,const char* file,int line);
#ifdef __cplusplus
}
#endif
#define assert(x) ((x)?(void)0:mk_assert(#x,__FILE__,__LINE__))
