#pragma once

#include <sys/types.h>
#include <time.h>

#define S_IFMT  0170000
#define S_IFDIR 0040000
#define S_IFREG 0100000
#define S_ISDIR(mode) (((mode) & S_IFMT) == S_IFDIR)
#define S_ISREG(mode) (((mode) & S_IFMT) == S_IFREG)

#define S_IRUSR 0400
#define S_IWUSR 0200
#define S_IXUSR 0100
#define S_IRGRP 0040
#define S_IWGRP 0020
#define S_IXGRP 0010
#define S_IROTH 0004
#define S_IWOTH 0002
#define S_IXOTH 0001

struct stat {
  mode_t st_mode;
  off_t st_size;
  time_t st_mtime; /* 0 when unknown */
};

#ifdef __cplusplus
extern "C" {
#endif
int stat(const char *path, struct stat *buffer);
int mkdir(const char *path, mode_t mode);
#ifdef __cplusplus
}
#endif
