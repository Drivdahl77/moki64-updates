#pragma once
#include <stddef.h>
#include <stdarg.h>
#define EOF (-1)
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#ifdef __cplusplus
extern "C" {
#endif
typedef struct mk_FILE FILE;
extern FILE *stdout,*stderr;                                                                       // the window of a program with main(), else MOKI's log
int snprintf(char*,size_t,const char*,...) __attribute__((format(__printf__,3,4)));int vsnprintf(char*,size_t,const char*,va_list);int sprintf(char*,const char*,...) __attribute__((format(__printf__,2,3)));
// A file is read into memory by fopen and written by fclose, so look at what fclose says: 0 is saved. Names as in mk_load.
FILE* fopen(const char*,const char*);int fclose(FILE*);size_t fread(void*,size_t,size_t,FILE*);size_t fwrite(const void*,size_t,size_t,FILE*);
int fgetc(FILE*);char* fgets(char*,int,FILE*);int fputc(int,FILE*);int fputs(const char*,FILE*);int fprintf(FILE*,const char*,...) __attribute__((format(__printf__,2,3)));int feof(FILE*);int fseek(FILE*,long,int);long ftell(FILE*);
int printf(const char*,...) __attribute__((format(__printf__,1,2)));int vprintf(const char*,va_list);int puts(const char*);int putchar(int);int fflush(FILE*);      // to the window of a program with main(), else to MOKI's log
extern void (*mk_printer)(const char*);
#ifdef __cplusplus
}
#endif
