#pragma once

#ifdef __cplusplus
extern "C" {
#endif
/* The descriptor is the kernel HANDLE value; the CRT keeps no descriptor table. */
int fsync(int fd);
void sync(void);
#ifdef __cplusplus
}
#endif
