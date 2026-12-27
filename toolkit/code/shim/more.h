// What TinyCC wants besides the toolkit's own functions (included before everything else)
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
typedef long ssize_t;
FILE* fdopen(int,const char*);FILE* freopen(const char*,const char*,FILE*);int remove(const char*);int vfprintf(FILE*,const char*,va_list);
char* getenv(const char*);long double ldexpl(long double,int);double ldexp(double,int);
long long strtoll(const char*,char**,int);unsigned long long strtoull(const char*,char**,int);char* realpath(const char*,char*);char* strpbrk(const char*,const char*);char* strerror(int);int ungetc(int,FILE*);int getc(FILE*);
