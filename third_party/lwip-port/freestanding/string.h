/* The few C library string functions lwIP uses (kernel build only). */
#ifndef MOKI_STRING_H
#define MOKI_STRING_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
void* memset(void* p, int v, size_t n);
void* memcpy(void* d, const void* s, size_t n);
void* memmove(void* d, const void* s, size_t n);
int memcmp(const void* a, const void* b, size_t n);
size_t strlen(const char* s);
int strcmp(const char* a, const char* b);
int strncmp(const char* a, const char* b, size_t n);
char* strncpy(char* d, const char* s, size_t n);
#ifdef __cplusplus
}
#endif
#endif
