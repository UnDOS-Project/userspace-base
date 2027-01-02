#include <string.h>
#include <errno.h>
#include <stdlib.h>

void *memchr(const void *memory, int ch, size_t size) {
  const unsigned char *bytes = memory;
  for (size_t i = 0; i < size; ++i)
    if (bytes[i] == (unsigned char)ch) return (void *)(bytes + i);
  return NULL;
}
char *strncat(char *destination, const char *source, size_t size) {
  char *out = destination + strlen(destination);
  while (size-- && *source) *out++ = *source++;
  *out = '\0';
  return destination;
}
char *strstr(const char *text, const char *needle) {
  const size_t size = strlen(needle);
  if (!size) return (char *)text;
  for (; *text; ++text)
    if (!strncmp(text, needle, size)) return (char *)text;
  return NULL;
}
size_t strspn(const char *text, const char *accept) {
  size_t size = 0;
  while (text[size] && strchr(accept, text[size])) ++size;
  return size;
}
size_t strcspn(const char *text, const char *reject) {
  size_t size = 0;
  while (text[size] && !strchr(reject, text[size])) ++size;
  return size;
}
char *strpbrk(const char *text, const char *accept) {
  const size_t offset = strcspn(text, accept);
  return text[offset] ? (char *)(text + offset) : NULL;
}
char *strtok(char *text, const char *delimiters) {
  static char *next;
  if (!text) text = next;
  if (!text) return NULL;
  text += strspn(text, delimiters);
  if (!*text) { next = NULL; return NULL; }
  char *end = text + strcspn(text, delimiters);
  next = *end ? end + 1 : NULL;
  if (*end) *end = '\0';
  return text;
}
int strcoll(const char *a, const char *b) { return strcmp(a, b); }
size_t strxfrm(char *destination, const char *source, size_t size) {
  const size_t length = strlen(source);
  if (size) {
    const size_t copied = length < size ? length : size - 1;
    memcpy(destination, source, copied);
    destination[copied] = '\0';
  }
  return length;
}
char *strerror(int error) {
  const char *message;
  switch (error) {
    case 0: message = "No error"; break;
    case ENOENT: message = "No such file or directory"; break;
    case EIO: message = "Input/output error"; break;
    case EBADF: message = "Invalid stream handle"; break;
    case ENOMEM: message = "Out of memory"; break;
    case EACCES: message = "Permission denied"; break;
    case EFAULT: message = "Invalid address"; break;
    case EBUSY: message = "Resource busy"; break;
    case EEXIST: message = "File exists"; break;
    case EXDEV: message = "Cross-device operation"; break;
    case ENOTDIR: message = "Not a directory"; break;
    case EISDIR: message = "Is a directory"; break;
    case EINVAL: message = "Invalid argument"; break;
    case EMFILE: message = "Too many open streams"; break;
    case ENOTTY: message = "Not a terminal"; break;
    case ERANGE: message = "Result out of range"; break;
    case ENAMETOOLONG: message = "Name too long"; break;
    case ENOSYS: message = "Operation not supported"; break;
    case ENOTEMPTY: message = "Directory not empty"; break;
    case EOVERFLOW: message = "Value too large"; break;
    default: message = "Unknown error"; break;
  }
  return (char *)message;
}

char *strdup(const char *text) {
  const size_t size = strlen(text) + 1;
  char *copy = malloc(size);
  if (copy) memcpy(copy, text, size);
  return copy;
}
