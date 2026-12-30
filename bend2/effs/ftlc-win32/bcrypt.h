#ifndef FTLC_BCRYPT_H
#define FTLC_BCRYPT_H
#include <stdint.h>
typedef int32_t NTSTATUS;
typedef unsigned char *PUCHAR;
typedef uint32_t ULONG;
#define BCRYPT_USE_SYSTEM_PREFERRED_RNG 0x00000002u
NTSTATUS ftlc_BCryptGenRandom(void *hAlgorithm, PUCHAR pbBuffer, ULONG cbBuffer, ULONG dwFlags);
#define BCryptGenRandom ftlc_BCryptGenRandom
#endif
