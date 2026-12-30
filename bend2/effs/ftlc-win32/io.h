#ifndef FTLC_IO_H
#define FTLC_IO_H
#include <stdint.h>
#include <stdio.h>
#ifndef __int64
#define __int64 int64_t
#endif
#ifndef _S_IREAD
#define _S_IREAD  0x0100
#define _S_IWRITE 0x0080
#endif
#ifndef _O_RDONLY
#define _O_RDONLY 0x0000
#define _O_WRONLY 0x0001
#define _O_RDWR   0x0002
#define _O_APPEND 0x0008
#define _O_CREAT  0x0100
#define _O_TRUNC  0x0200
#define _O_EXCL   0x0400
#define _O_BINARY 0x8000
#define _O_TEXT   0x4000
#endif
#ifndef O_BINARY
#define O_BINARY _O_BINARY
#endif
int ftlc_open(const char *path, int oflag, ...);
int ftlc_close(int fd);
int ftlc_read(int fd, void *buf, unsigned int count);
int ftlc_write(int fd, const void *buf, unsigned int count);
int64_t ftlc_lseeki64(int fd, int64_t offset, int origin);
int64_t ftlc_telli64(int fd);
intptr_t ftlc_get_osfhandle(int fd);
int ftlc_open_osfhandle(intptr_t osfhandle, int flags);
int ftlc_pipe(int *pfds, unsigned int psize, int textmode);
int ftlc_dup(int fd);
int ftlc_dup2(int fd1, int fd2);
int ftlc_isatty(int fd);
int ftlc_setmode(int fd, int mode);
int ftlc_setmaxstdio(int newmax);
int ftlc_fileno(FILE *stream);
int ftlc_access(const char *path, int mode);
int ftlc_unlink(const char *path);
int ftlc_putenv_s(const char *name, const char *value);
#define _open ftlc_open
#define _close ftlc_close
#define _read ftlc_read
#define _write ftlc_write
#define _lseeki64 ftlc_lseeki64
#define _telli64 ftlc_telli64
#define _get_osfhandle ftlc_get_osfhandle
#define _open_osfhandle ftlc_open_osfhandle
#define _pipe ftlc_pipe
#define _dup ftlc_dup
#define _dup2 ftlc_dup2
#define _isatty ftlc_isatty
#define _setmode ftlc_setmode
#define _setmaxstdio ftlc_setmaxstdio
#define _fileno ftlc_fileno
#define _access ftlc_access
#define _unlink ftlc_unlink
#define _putenv_s ftlc_putenv_s
#endif

