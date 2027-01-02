#pragma once

#include <stddef.h>
#include <stdint.h>
#include <undos/syscalls/__aliases.h>

#ifdef __cplusplus
extern "C" {
#endif
// Bulk stdio transfers are split into requests of at most this many bytes.
#define UNDOS_LIBC_IO_CHUNK_SIZE 4096
int undos_libc_read(HANDLE handle, void *buffer, size_t *size);
int undos_libc_write(HANDLE handle, const void *buffer, size_t *size);
enum {
  UNDOS_LIBC_OPEN_READ = 1,
  UNDOS_LIBC_OPEN_WRITE = 2,
  UNDOS_LIBC_OPEN_CREATE = 4
};
int undos_libc_open(const char *path, unsigned mode, HANDLE *handle);
int undos_libc_close(HANDLE handle);
int undos_libc_seek(HANDLE handle, int64_t offset, unsigned origin,
                    uint64_t *position);
int undos_libc_tell(HANDLE handle, uint64_t *position);
int undos_libc_set_end_of_file(HANDLE handle, uint64_t endOfFile);
int undos_libc_sync(HANDLE handle);
int undos_libc_sync_all(void);
enum {
  UNDOS_LIBC_FS_READ = 1,
  UNDOS_LIBC_FS_RENAME = 2,
  UNDOS_LIBC_FS_DELETE = 4,
  UNDOS_LIBC_FS_CREATE_DIRECTORY = 8,
  UNDOS_LIBC_FS_DIRECTORY = 16,
  UNDOS_LIBC_FS_READ_ONLY = 1
};
int undos_libc_fs_open(const char *path, unsigned mode, HANDLE *handle);
int undos_libc_fs_information(HANDLE handle, uint32_t *attributes);
/* modified: packed FAT date and time, 0 when unknown. */
int undos_libc_fs_details(HANDLE handle, uint64_t *size, uint32_t *modified);
int undos_libc_fs_read_directory(HANDLE handle, uint32_t index, char *name,
                                 size_t capacity, int *found);
int undos_libc_fs_move(HANDLE source, HANDLE directory, const char *name, int replace);
int undos_libc_fs_delete(HANDLE handle);
void *undos_libc_allocate_pages(size_t size);
uint32_t undos_libc_thread_id(void);
// Lets other threads run; used while waiting for a lock.
void undos_libc_pause(void);
uint32_t undos_libc_uptime_ms(void);
#ifdef __cplusplus
[[noreturn]]
#else
_Noreturn
#endif
void undos_libc_terminate(int code);
void undos_libc_startup_error(void);
#ifdef __cplusplus
}
#endif
