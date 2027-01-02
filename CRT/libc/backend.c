#include "backend.h"
#include <errno.h>
#include <userspace.h>

static int status(uint32_t code) {
  switch (code) {
    case SyscallReturnCode_OKAY: return 0;
    case SyscallReturnCode_OUT_OF_MEMORY: return ENOMEM;
    case SyscallReturnCode_UNSUPPORTED: return ENOSYS;
    default: return EIO;
  }
}
_Noreturn void undos_libc_terminate(int code) {
  (void) UD_SYS_ExitV1((uint32_t)code);
  __builtin_trap();
}
void undos_libc_startup_error(void) {
  (void) UD_SYS_PrintV1("CRT: incompatible application startup ABI\n");
}
int undos_libc_read(HANDLE handle, void *buffer, size_t *size) {
  uint32_t length = (uint32_t)*size;
  const int error = status(UD_SYS_ReadV1(handle, buffer, &length));
  *size = error ? 0 : length;
  return error;
}
int undos_libc_write(HANDLE handle, const void *buffer, size_t *size) {
  uint32_t length = 0;
  const int error = status(UD_SYS_WriteV1(handle, buffer, (uint32_t)*size, &length));
  *size = error ? 0 : length;
  return error;
}
static int file_status(uint32_t code) {
  switch (code) {
    case SyscallReturnCode_OKAY: return 0;
    case SyscallReturnCode_OUT_OF_MEMORY: return ENOMEM;
    case SyscallReturnCode_INVALID_ARGUMENT: return EINVAL;
    case SyscallReturnCode_INVALID_ADDRESS: return EFAULT;
    case SyscallReturnCode_INVALID_SIZE: return EOVERFLOW;
    case SyscallReturnCode_UNSUPPORTED: return ENOSYS;
    case SyscallReturnCode_NOT_FOUND: return ENOENT;
    case SyscallReturnCode_ALREADY_EXISTS: return EEXIST;
    case SyscallReturnCode_ACCESS_DENIED: return EACCES;
    case SyscallReturnCode_RESOURCE_CONFLICT:
    case SyscallReturnCode_RETRY: return EBUSY;
    default: return EIO;
  }
}
int undos_libc_open(const char *path, unsigned mode, HANDLE *handle) {
  uint32_t flags = 0;
  if (mode & UNDOS_LIBC_OPEN_READ) flags |= FileOpenMode_Read;
  if (mode & UNDOS_LIBC_OPEN_WRITE) flags |= FileOpenMode_Write;
  if (mode & UNDOS_LIBC_OPEN_CREATE) flags |= FileOpenMode_Create;
  return file_status(UD_SYS_OpenV1(path, (enum FileOpenMode)flags, handle));
}
int undos_libc_seek(HANDLE handle, int64_t offset, unsigned origin,
                    uint64_t *position) {
  return file_status(UD_SYS_SeekV1(handle, offset,
      (enum FileSeekOrigin)origin, position));
}
int undos_libc_tell(HANDLE handle, uint64_t *position) {
  return file_status(UD_SYS_TellV1(handle, position));
}
int undos_libc_set_end_of_file(HANDLE handle, uint64_t endOfFile) {
  return file_status(UD_SYS_SetEndOfFileByHandleV1(handle, endOfFile));
}
int undos_libc_fs_open(const char *path, unsigned mode, HANDLE *handle) {
  uint32_t flags = 0;
  if (mode & UNDOS_LIBC_FS_READ) flags |= FileOpenMode_Read;
  if (mode & UNDOS_LIBC_FS_RENAME) flags |= FileOpenMode_Rename;
  if (mode & UNDOS_LIBC_FS_DELETE) flags |= FileOpenMode_Delete;
  if (mode & UNDOS_LIBC_FS_CREATE_DIRECTORY)
    flags |= FileOpenMode_Write | FileOpenMode_CreateDirectory;
  return file_status(UD_SYS_OpenV1(path, (enum FileOpenMode)flags, handle));
}
int undos_libc_fs_information(HANDLE handle, uint32_t *attributes) {
  struct FileInformation info = {0};
  int error = file_status(UD_SYS_GetFileInformationV1(handle, &info));
  if (!error) *attributes = info.attributes;
  return error;
}
int undos_libc_fs_details(HANDLE handle, uint64_t *size, uint32_t *modified) {
  struct FileInformation info = {0};
  int error = file_status(UD_SYS_GetFileInformationV1(handle, &info));
  if (!error) {
    *size = info.size;
    *modified = info.lastWriteTime;
  }
  return error;
}
int undos_libc_fs_read_directory(HANDLE handle, uint32_t index, char *name,
                                 size_t capacity, int *found) {
  struct FileInformation info = {0};
  uint32_t length = (uint32_t)capacity, present = 0;
  int error = file_status(UD_SYS_ReadDirectoryV1(handle, index, name, &length, &info, &present));
  if (!error) *found = present != 0;
  return error;
}
int undos_libc_fs_move(HANDLE source, HANDLE directory, const char *name, int replace) {
  return file_status(UD_SYS_MoveFileV1(source, directory, name,
      (enum FileMoveFlags)(replace ? FileMoveFlags_ReplaceExisting : 0)));
}
int undos_libc_fs_delete(HANDLE handle) {
  return file_status(UD_SYS_DeleteFileByHandleV1(handle));
}
int undos_libc_close(HANDLE handle) { return status(UD_SYS_CloseV1(handle)); }
int undos_libc_sync(HANDLE handle) { return status(UD_SYS_SyncV1(handle)); }
int undos_libc_sync_all(void) {
  int firstError = 0;
  for (uint32_t index = 0;; ++index) {
    char path[256];
    uint32_t length = sizeof(path), found = 0;
    int error = status(UD_SYS_QueryMountV1(index, path, &length, &found));
    if (error) return firstError ? firstError : error;
    if (!found) return firstError;
    HANDLE mount = 0;
    error = status(UD_SYS_OpenV1(path, FileOpenMode_Read | FileOpenMode_Mount, &mount));
    if (!error) {
      error = status(UD_SYS_SyncV1(mount));
      const int closeError = status(UD_SYS_CloseV1(mount));
      if (!error) error = closeError;
    }
    if (!firstError && error) firstError = error;
    if (index == UINT32_MAX) return firstError ? firstError : EIO;
  }
}
void *undos_libc_allocate_pages(size_t size) {
  uintptr_t address = 0;
  if (UD_SYS_AllocatePagesV1((uint32_t)size,
      MemoryProtectFlags_Read | MemoryProtectFlags_Write,
      &address) != SyscallReturnCode_OKAY) return NULL;
  return (void *)address;
}
uint32_t undos_libc_thread_id(void) {
  uint32_t id = 0;
  (void) UD_SYS_GetCurrentThreadIdV1(&id);
  return id;
}
void undos_libc_pause(void) {
  // A timed wait on an event that is never set. A yield could keep switching
  // between waiters while a lower-priority owner gets no time.
  static HANDLE event;
  HANDLE handle = __atomic_load_n(&event, __ATOMIC_ACQUIRE);
  if (!handle) {
    if (UD_SYS_CreateEventV1((enum EventFlags)0, &handle) != SyscallReturnCode_OKAY) return;
    const HANDLE other = __atomic_exchange_n(&event, handle, __ATOMIC_ACQ_REL);
    if (other) (void) UD_SYS_CloseV1(other);
  }
  (void) UD_SYS_WaitForObjectV1(handle, 1);
}
uint32_t undos_libc_uptime_ms(void) {
  uint32_t milliseconds = 0;
  (void) UD_SYS_GetTickCountV1(&milliseconds);
  return milliseconds;
}
