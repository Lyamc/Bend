#ifndef FTLC_DIRECT_H
#define FTLC_DIRECT_H
int ftlc_mkdir(const char *path);
int ftlc_chdir(const char *path);
char *ftlc_getcwd(char *buf, int maxlen);
#define _mkdir ftlc_mkdir
#define _chdir ftlc_chdir
#define _getcwd ftlc_getcwd
#endif
