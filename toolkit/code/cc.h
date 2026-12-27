// The C compiler inside Moki Code: TinyCC (third_party/tinycc) as one function. toolkit/code/cc.c
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
typedef struct{int line;int warning;char file[64];char text[240];}cc_message;              // line 0: about the whole program
typedef struct{unsigned long at;int line;}cc_place;
typedef struct{
 const char* name;                                                     // of the text, for messages: HELLO.C
 const char* folder;                                                   // where #include "..." looks
 cc_message* messages;int most,count,errors;
 unsigned char* app;long size;                                         // the finished program (free it), when there are no errors
 int has_main;                                                         // it got the window for printed text
}cc_job;
int cc_build(const char* text,cc_job* job);                            // 1: made
int cc_where(unsigned long address,char* function,int room);           // the line of the last program made that this address belongs to, 0: not known
const char* cc_file(const char* name,int* size);                       // one of the files inside: "moki.h", "hello.c"
#ifdef __cplusplus
}
#endif
