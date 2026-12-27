#pragma once
#include <stddef.h>
#define RAND_MAX 2147483647
#ifdef __cplusplus
extern "C" {
#endif
void* malloc(size_t);void* calloc(size_t,size_t);void* realloc(void*,size_t);void free(void*);      // 48 MB in all
int atoi(const char*);long atol(const char*);double atof(const char*);long strtol(const char*,char**,int);unsigned long strtoul(const char*,char**,int);double strtod(const char*,char**);float strtof(const char*,char**);long double strtold(const char*,char**);
void qsort(void*,size_t,size_t,int(*)(const void*,const void*));void* bsearch(const void*,const void*,size_t,size_t,int(*)(const void*,const void*));
int abs(int);long labs(long);int rand(void);void srand(unsigned);                                   // starts differently every time
void exit(int) __attribute__((noreturn));void abort(void) __attribute__((noreturn));
#ifdef __cplusplus
}
#endif
