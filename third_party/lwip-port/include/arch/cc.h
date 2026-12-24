/* lwIP compiler and platform definitions for MOKI 64 (x86-64, GCC). */
#ifndef MOKI_LWIP_ARCH_CC_H
#define MOKI_LWIP_ARCH_CC_H

#include <stdint.h>
#include <stddef.h>

#ifndef BYTE_ORDER
#define BYTE_ORDER LITTLE_ENDIAN
#endif
#define LWIP_NO_INTTYPES_H 1
#define U8_F  "u"
#define S8_F  "d"
#define X8_F  "x"
#define U16_F "u"
#define S16_F "d"
#define X16_F "x"
#define U32_F "u"
#define S32_F "d"
#define X32_F "x"
#define SZT_F "lu"

#define LWIP_PROVIDE_ERRNO 1
#define LWIP_NO_CTYPE_H 1
#define LWIP_NO_LIMITS_H 0

#ifdef __cplusplus
extern "C" {
#endif
void moki_lwip_assert(const char* message, const char* file, int line);
#ifdef __cplusplus
}
#endif

/* Diagnostics go nowhere; a failed assertion stops the system with a message. */
#define LWIP_PLATFORM_DIAG(x) do {} while (0)
#define LWIP_PLATFORM_ASSERT(x) moki_lwip_assert((x), __FILE__, __LINE__)

#endif
