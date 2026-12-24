/* Kernel build: lwIP uses only atoi from <stdlib.h> (netif_find). */
#ifndef MOKI_STDLIB_H
#define MOKI_STDLIB_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
int atoi(const char* s);
#ifdef __cplusplus
}
#endif
#endif
