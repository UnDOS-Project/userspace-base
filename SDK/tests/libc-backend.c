#include "../../CRT/libc/backend.h"
#include <errno.h>
#include <string.h>
#include <undoscrt/stdio.h>
#include <stdbool.h>

static _Alignas(16) unsigned char arena[128 * 1024];
static size_t allocated;
static const char *input = "ab\nZ";
static size_t position;
static size_t fileSize;
static unsigned lastOpenMode;
static uint64_t lastEnd;
static int endCalls;
static char output[16384];
static size_t written;
static bool available = true;
static int io_error;
static size_t write_limit = 2;
static size_t fail_after = sizeof(output);
static uint64_t tellOverride;
static bool tellOverrideEnabled;

_Noreturn void test_terminate(int code);
int crt_initialize_stdio(const uint32_t *handles, size_t count) { (void)handles; (void)count; return 0; }
int crt_get_std_handle(enum StdHandleSelector selector, HANDLE *handle) {
  if (!available) return -1;
  *handle = 37 + (unsigned)selector;
  return 0;
}
void test_io(int error, int present, size_t limit) {
  io_error = error;
  available = present;
  write_limit = limit;
}
const char *test_output(void) { output[written] = '\0'; return output; }
void test_clear_output(void) { written = 0; }
void test_fail_after(size_t count) { fail_after = count; }
void test_input(const char *text) { input = text; position = 0; }
void test_tell_position(uint64_t value) {
  tellOverride = value;
  tellOverrideEnabled = true;
}
void test_tell_native(void) { tellOverrideEnabled = false; }
unsigned test_last_open_mode(void) { return lastOpenMode; }
uint64_t test_last_end(void) { return lastEnd; }
int test_end_calls(void) { return endCalls; }
_Noreturn void undos_libc_terminate(int code) { test_terminate(code); }
void undos_libc_startup_error(void) { __builtin_trap(); }
void *undos_libc_allocate_pages(size_t size) {
  if (size > sizeof(arena) - allocated) return NULL;
  void *result = arena + allocated;
  allocated += size;
  return result;
}
int undos_libc_read(HANDLE handle, void *buffer, size_t *size) {
  if (*size > UNDOS_LIBC_IO_CHUNK_SIZE) return EINVAL;
  if (io_error) { *size = 0; return io_error; }
  if (handle != 37 && handle != 900) return EBADF;
  size_t done = 0;
  while (done < *size && (handle != 900 || position < fileSize) && input[position]) {
    ((char *)buffer)[done++] = input[position++];
  }
  *size = done;
  return 0;
}
int undos_libc_write(HANDLE handle, const void *buffer, size_t *size) {
  if (*size > UNDOS_LIBC_IO_CHUNK_SIZE) return EINVAL;
  if (io_error) { *size = 0; return io_error; }
  if (handle != 38 && handle != 39 && handle != 900) return EBADF;
  if (written >= fail_after) { *size = 0; return EIO; }
  if (*size > fail_after - written) *size = fail_after - written;
  if (*size > write_limit) *size = write_limit;
  if (*size > sizeof(output) - 1 - written) { *size = 0; return EIO; }
  memcpy(output + written, buffer, *size);
  written += *size;
  if (handle == 900) {
    position += *size;
    if (position > fileSize) fileSize = position;
  }
  return 0;
}
int undos_libc_open(const char *path, unsigned mode, HANDLE *handle) {
  if (strcmp(path, "/input")) return EIO;
  lastOpenMode = mode;
  fileSize = strlen(input);
  position = 0;
  endCalls = 0;
  *handle = 900;
  return 0;
}
int undos_libc_seek(HANDLE handle, int64_t offset, unsigned origin,
                    uint64_t *result) {
  if (io_error) return io_error;
  if (handle != 900) return EBADF;
  uint64_t base = 0;
  if (origin == 1) base = position;
  else if (origin == 2) base = fileSize;
  else if (origin != 0) return EINVAL;
  uint64_t target;
  if (offset >= 0) {
    if (base > UINT64_MAX - (uint64_t)offset) return EOVERFLOW;
    target = base + (uint64_t)offset;
  } else {
    const uint64_t magnitude = (uint64_t)(-(offset + 1)) + 1;
    if (magnitude > base) return EOVERFLOW;
    target = base - magnitude;
  }
  if (target > SIZE_MAX) return EOVERFLOW;
  position = (size_t)target;
  *result = target;
  tellOverrideEnabled = false;
  return 0;
}
int undos_libc_tell(HANDLE handle, uint64_t *result) {
  if (io_error) return io_error;
  if (handle != 900) return EBADF;
  *result = tellOverrideEnabled ? tellOverride : position;
  return 0;
}
int undos_libc_set_end_of_file(HANDLE handle, uint64_t endOfFile) {
  if (handle != 900) return EBADF;
  if (endOfFile > SIZE_MAX) return EOVERFLOW;
  fileSize = (size_t)endOfFile;
  lastEnd = endOfFile;
  ++endCalls;
  return 0;
}
static int fs_close_error;
static int fs_operation_error;
static int fs_move_error;
static int fs_close_count;
static int fs_move_count;
static int fs_replace;
static char fs_new_name[256];
static unsigned fs_last_mode;
static const char *const fs_paths[] = {
  "/VOL", "/VOL/DIR", "/VOL/OTHER", "/VOL/FILE", "/VOL/RO",
  "/VOL/DEST", "/VOL/DIR/INNER", "/VOL/NEW"
};
void test_fs_reset(void) {
  fs_close_error = fs_operation_error = fs_move_error = fs_close_count = fs_move_count = fs_replace = 0;
  fs_new_name[0] = '\0';
  fs_last_mode = 0;
}
void test_fs_move_error(int error) { fs_move_error = error; }
void test_fs_errors(int operation, int close_error) {
  fs_operation_error = operation;
  fs_close_error = close_error;
}
int test_fs_closes(void) { return fs_close_count; }
int test_fs_moves(void) { return fs_move_count; }
int test_fs_replace(void) { return fs_replace; }
unsigned test_fs_mode(void) { return fs_last_mode; }
const char *test_fs_name(void) { return fs_new_name; }
int undos_libc_close(HANDLE handle) {
  if (handle >= 1000 && handle < 1100) { ++fs_close_count; return fs_close_error; }
  return io_error;
}
int undos_libc_fs_open(const char *path, unsigned mode, HANDLE *handle) {
  fs_last_mode = mode;
  for (size_t i = 0; i < sizeof(fs_paths) / sizeof(fs_paths[0]); ++i) {
    if (strcmp(path, fs_paths[i])) continue;
    if (mode & UNDOS_LIBC_FS_CREATE_DIRECTORY) {
      if (i != 7) return EEXIST;
    } else if (i == 7) return ENOENT;
    *handle = (HANDLE)(1000 + i);
    return 0;
  }
  return ENOENT;
}
int undos_libc_fs_information(HANDLE handle, uint32_t *attributes) {
  if (fs_operation_error) return fs_operation_error;
  if (handle < 1000 || handle > 1007) return EBADF;
  *attributes = (handle <= 1002 || handle == 1007) ? UNDOS_LIBC_FS_DIRECTORY : 0;
  if (handle == 1004) *attributes |= UNDOS_LIBC_FS_READ_ONLY;
  return 0;
}
int undos_libc_fs_details(HANDLE handle, uint64_t *size, uint32_t *modified) {
  if (fs_operation_error) return fs_operation_error;
  *size = handle == 1003 ? 1234 : 0;
  *modified = handle == 1003 ? 0x5C21644Fu : 0; /* 2026-01-01 12:34:30 */
  return 0;
}
int undos_libc_fs_read_directory(HANDLE handle, uint32_t index, char *name,
                                 size_t capacity, int *found) {
  if (fs_operation_error) return fs_operation_error;
  if (handle != 1000) return EBADF;
  if (index >= 2) { *found = 0; return 0; }
  const char *entry = index ? "FILE" : "DIR";
  if (strlen(entry) + 1 > capacity) return EOVERFLOW;
  strcpy(name, entry);
  *found = 1;
  return 0;
}
int undos_libc_fs_move(HANDLE source, HANDLE directory, const char *name, int replace) {
  (void)source;
  (void)directory;
  ++fs_move_count;
  fs_replace = replace;
  strcpy(fs_new_name, name);
  return fs_move_error;
}
int undos_libc_fs_delete(HANDLE handle) {
  (void)handle;
  return fs_operation_error;
}

#include <pthread.h>
#include <sched.h>
static uint32_t uptime;
void test_uptime(uint32_t milliseconds) { uptime = milliseconds; }
uint32_t undos_libc_uptime_ms(void) { return uptime; }
void undos_libc_pause(void) { sched_yield(); }
uint32_t undos_libc_thread_id(void) {
  static uint32_t next;
  static _Thread_local uint32_t id;
  if (!id) id = __atomic_add_fetch(&next, 1, __ATOMIC_RELAXED);
  return id;
}
