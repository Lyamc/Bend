#ifndef FTLC_SYS_STAT_H
#define FTLC_SYS_STAT_H
/* Windows (UCRT) struct _stat64 layout for FTLC, whose own <sys/stat.h> is the
   Linux LP64 layout (144 bytes, st_size at 48). Bend's winposix maps
   stat/_stat64 and fstat/_fstat64 onto the UCRT 64-bit calls. */
#include <stdint.h>
#include <sys/types.h>
#ifndef _S_IFMT
#define _S_IFMT   0xF000
#define _S_IFDIR  0x4000
#define _S_IFCHR  0x2000
#define _S_IFIFO  0x1000
#define _S_IFREG  0x8000
#define _S_IREAD  0x0100
#define _S_IWRITE 0x0080
#define _S_IEXEC  0x0040
#endif
struct _stat64 {
    uint32_t st_dev;
    uint16_t st_ino;
    uint16_t st_mode;
    int16_t  st_nlink;
    int16_t  st_uid;
    int16_t  st_gid;
    uint32_t st_rdev;
    int64_t  st_size;
    int64_t  st_atime;
    int64_t  st_mtime;
    int64_t  st_ctime;
};
struct stat {
    uint32_t st_dev;
    uint16_t st_ino;
    uint16_t st_mode;
    int16_t  st_nlink;
    int16_t  st_uid;
    int16_t  st_gid;
    uint32_t st_rdev;
    int64_t  st_size;
    int64_t  st_atime;
    int64_t  st_mtime;
    int64_t  st_ctime;
};
int _fstat64(int fd, struct _stat64 *st);
int _stat64(const char *path, struct _stat64 *st);
#endif
