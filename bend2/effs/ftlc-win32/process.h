#ifndef FTLC_PROCESS_H
#define FTLC_PROCESS_H
#include <stdint.h>
int ftlc_getpid(void);
#define _getpid ftlc_getpid
#endif
