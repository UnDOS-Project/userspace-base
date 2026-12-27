#include <strings.h>
#include <ctype.h>
#include <stdint.h>

int strncasecmp(const char *a, const char *b, size_t count) {
  while (count--) {
    const unsigned char left = (unsigned char)*a++;
    const unsigned char right = (unsigned char)*b++;
    const int difference = tolower(left) - tolower(right);
    if (difference || !left) return difference;
  }
  return 0;
}

int strcasecmp(const char *a, const char *b) {
  return strncasecmp(a, b, SIZE_MAX);
}
