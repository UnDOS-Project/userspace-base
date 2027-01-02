#include "backend.h"
#include <dirent.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define LIBC_PATH_CAPACITY 256

struct __undos_DIR {
  HANDLE handle;
  uint32_t index;
  int overflow;
  struct dirent entry;
};

static int path_copy(const char *path, char out[LIBC_PATH_CAPACITY]) {
  if (!path || path[0] != '/') return EINVAL;
  size_t length = 0;
  while (path[length]) {
    if (length == LIBC_PATH_CAPACITY - 1) return ENAMETOOLONG;
    ++length;
  }
  size_t in = 1, used = 1;
  out[0] = '/';
  while (in < length) {
    while (in < length && path[in] == '/') ++in;
    size_t start = in;
    while (in < length && path[in] != '/') {
      if (path[in] == '\\' || (unsigned char)path[in] < 32) return EINVAL;
      ++in;
    }
    size_t part = in - start;
    if (!part || (part == 1 && path[start] == '.')) continue;
    if (part == 2 && path[start] == '.' && path[start + 1] == '.') return EINVAL;
    if (used > 1) out[used++] = '/';
    memcpy(out + used, path + start, part);
    used += part;
  }
  out[used] = '\0';
  return 0;
}

static int result(int error) {
  if (!error) return 0;
  errno = error;
  return -1;
}

static int close_with_error(HANDLE handle, int error) {
  int close_error = undos_libc_close(handle);
  return error ? error : close_error;
}

static mode_t file_mode(uint32_t attributes) {
  mode_t mode = (attributes & UNDOS_LIBC_FS_DIRECTORY) ? S_IFDIR | 0111 : S_IFREG;
  mode |= 0444;
  if (!(attributes & UNDOS_LIBC_FS_READ_ONLY)) mode |= 0222;
  return mode;
}

static time_t fat_time(uint32_t stamp) {
  if (!stamp) return 0;
  struct tm value = {.tm_year = (int)(stamp >> 25) + 80, .tm_mon = (int)((stamp >> 21) & 15) - 1,
                     .tm_mday = (int)((stamp >> 16) & 31), .tm_hour = (int)((stamp >> 11) & 31),
                     .tm_min = (int)((stamp >> 5) & 63), .tm_sec = (int)(stamp & 31) * 2};
  return mktime(&value);
}

int stat(const char *path, struct stat *buffer) {
  char name[LIBC_PATH_CAPACITY];
  if (!buffer) return result(EINVAL);
  int error = path_copy(path, name);
  if (error) return result(error);
  HANDLE handle;
  error = undos_libc_fs_open(name, UNDOS_LIBC_FS_READ, &handle);
  if (error) return result(error);
  uint32_t attributes = 0;
  error = undos_libc_fs_information(handle, &attributes);
  uint64_t size = 0;
  uint32_t modified = 0;
  if (!error) error = undos_libc_fs_details(handle, &size, &modified);
  error = close_with_error(handle, error);
  if (error) return result(error);
  if (size > INT32_MAX) return result(EOVERFLOW);
  buffer->st_mode = file_mode(attributes);
  buffer->st_size = (off_t)size;
  buffer->st_mtime = fat_time(modified);
  return 0;
}

int mkdir(const char *path, mode_t mode) {
  (void)mode;
  char name[LIBC_PATH_CAPACITY];
  int error = path_copy(path, name);
  if (error) return result(error);
  HANDLE handle;
  error = undos_libc_fs_open(name, UNDOS_LIBC_FS_CREATE_DIRECTORY, &handle);
  if (!error) error = close_with_error(handle, 0);
  return result(error);
}

int remove(const char *path) {
  char name[LIBC_PATH_CAPACITY];
  int error = path_copy(path, name);
  if (error) return result(error);
  HANDLE handle;
  error = undos_libc_fs_open(name, UNDOS_LIBC_FS_DELETE, &handle);
  if (error) return result(error);
  error = undos_libc_fs_delete(handle);
  return result(close_with_error(handle, error));
}

DIR *opendir(const char *path) {
  char name[LIBC_PATH_CAPACITY];
  int error = path_copy(path, name);
  if (error) { errno = error; return NULL; }
  HANDLE handle;
  error = undos_libc_fs_open(name, UNDOS_LIBC_FS_READ, &handle);
  if (error) { errno = error; return NULL; }
  uint32_t attributes = 0;
  error = undos_libc_fs_information(handle, &attributes);
  if (!error && !(attributes & UNDOS_LIBC_FS_DIRECTORY)) error = ENOTDIR;
  DIR *directory = NULL;
  if (!error) {
    directory = malloc(sizeof(*directory));
    if (!directory) error = ENOMEM;
  }
  if (error) {
    errno = close_with_error(handle, error);
    return NULL;
  }
  directory->handle = handle;
  directory->index = 0;
  directory->overflow = 0;
  return directory;
}

struct dirent *readdir(DIR *directory) {
  if (!directory) { errno = EBADF; return NULL; }
  if (directory->overflow) { errno = EOVERFLOW; return NULL; }
  int found = 0;
  int error = undos_libc_fs_read_directory(directory->handle, directory->index,
      directory->entry.d_name, sizeof(directory->entry.d_name), &found);
  if (error) { errno = error; return NULL; }
  if (!found) return NULL;
  directory->entry.d_ino = 0;
  if (directory->index == UINT32_MAX) directory->overflow = 1;
  else ++directory->index;
  return &directory->entry;
}

int closedir(DIR *directory) {
  if (!directory) return result(EBADF);
  int error = undos_libc_close(directory->handle);
  free(directory);
  return result(error);
}

static char *split_parent(char *path) {
  char *last = strrchr(path, '/');
  if (last == path) {
    memmove(path + 2, path + 1, strlen(path + 1) + 1);
    path[1] = '\0';
    return path + 2;
  }
  *last = '\0';
  return last + 1;
}

int rename(const char *oldpath, const char *newpath) {
  char oldname[LIBC_PATH_CAPACITY + 1], newname[LIBC_PATH_CAPACITY + 1];
  int error = path_copy(oldpath, oldname);
  if (!error) error = path_copy(newpath, newname);
  if (error) return result(error);
  if (!strcmp(oldname, "/") || !strcmp(newname, "/")) return result(EACCES);
  HANDLE source;
  error = undos_libc_fs_open(oldname, UNDOS_LIBC_FS_READ | UNDOS_LIBC_FS_RENAME, &source);
  if (error) return result(error);
  uint32_t source_attributes = 0;
  error = undos_libc_fs_information(source, &source_attributes);
  if (!error && !strcmp(oldname, newname)) return result(close_with_error(source, 0));
  char *oldleaf = split_parent(oldname);
  char *newleaf = split_parent(newname);
  (void)oldleaf;
  if (!error && (source_attributes & UNDOS_LIBC_FS_DIRECTORY) && strcmp(oldname, newname))
    error = ENOSYS;
  HANDLE destination;
  int destination_open = 0;
  if (!error) {
    error = undos_libc_fs_open(newname, UNDOS_LIBC_FS_READ | UNDOS_LIBC_FS_RENAME, &destination);
    if (!error) destination_open = 1;
  }
  if (!error) {
    uint32_t attributes = 0;
    error = undos_libc_fs_information(destination, &attributes);
    if (!error && !(attributes & UNDOS_LIBC_FS_DIRECTORY)) error = ENOTDIR;
  }
  int replace = 0;
  if (!error) {
    char full[LIBC_PATH_CAPACITY];
    error = path_copy(newpath, full);
    HANDLE existing;
    if (!error) {
      int open_error = undos_libc_fs_open(full, UNDOS_LIBC_FS_READ, &existing);
      if (!open_error) {
        uint32_t attributes = 0;
        error = undos_libc_fs_information(existing, &attributes);
        if (!error && (source_attributes & UNDOS_LIBC_FS_DIRECTORY)) error = EEXIST;
        else if (!error && (attributes & UNDOS_LIBC_FS_DIRECTORY)) error = EISDIR;
        else if (!error) replace = 1;
        error = close_with_error(existing, error);
      } else if (open_error != ENOENT) {
        error = open_error;
      }
    }
  }
  if (!error) error = undos_libc_fs_move(source, destination, newleaf, replace);
  if (destination_open) error = close_with_error(destination, error);
  return result(close_with_error(source, error));
}
