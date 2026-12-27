#pragma once

#include <sys/types.h>

typedef struct __undos_DIR DIR;

struct dirent {
  ino_t d_ino;
  char d_name[256];
};

#ifdef __cplusplus
extern "C" {
#endif
DIR *opendir(const char *path);
struct dirent *readdir(DIR *directory);
int closedir(DIR *directory);
#ifdef __cplusplus
}
#endif
