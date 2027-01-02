#include <stdio.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stdint.h>

typedef enum { Normal, HH, H, L, LL, Z, T, J } Length;

static bool space(char c) { return isspace((unsigned char)c) != 0; }

static unsigned digit(char c) {
  if (c >= '0' && c <= '9') return (unsigned)(c - '0');
  if (c >= 'a' && c <= 'f') return (unsigned)(c - 'a') + 10;
  if (c >= 'A' && c <= 'F') return (unsigned)(c - 'A') + 10;
  return 16;
}

static void store(void *target, Length length, uint64_t value) {
  switch (length) {
    case HH: *(unsigned char *)target = (unsigned char)value; break;
    case H: *(unsigned short *)target = (unsigned short)value; break;
    case L: *(unsigned long *)target = (unsigned long)value; break;
    case LL: *(unsigned long long *)target = value; break;
    case Z: *(size_t *)target = (size_t)value; break;
    case T: *(ptrdiff_t *)target = (ptrdiff_t)value; break;
    case J: *(uintmax_t *)target = value; break;
    default: *(unsigned *)target = (unsigned)value; break;
  }
}

// Reads an integer of at most `width` characters. Overflow saturates.
static bool scan_integer(const char **input, int width, unsigned base, uint64_t *value) {
  const char *text = *input;
  bool negative = false, overflow = false;
  if (width && (*text == '+' || *text == '-')) { negative = *text++ == '-'; --width; }
  if ((!base || base == 16) && width > 2 && text[0] == '0' &&
      (text[1] == 'x' || text[1] == 'X') && digit(text[2]) < 16) {
    text += 2;
    width -= 2;
    base = 16;
  }
  if (!base) base = *text == '0' ? 8 : 10;
  const char *start = text;
  uint64_t result = 0;
  while (width > 0 && digit(*text) < base) {
    const unsigned d = digit(*text++);
    --width;
    if (result > (UINT64_MAX - d) / base) overflow = true;
    else result = result * base + d;
  }
  if (text == start) return false;
  *input = text;
  *value = overflow ? UINT64_MAX : negative ? 0 - result : result;
  return true;
}

// `set` points after '['. Returns whether `c` is accepted, and the end of the set.
static bool in_set(const char *set, char c, const char **end) {
  const bool inverted = *set == '^';
  bool found = false;
  if (inverted) ++set;
  const char *first = set;
  while (*set && (*set != ']' || set == first)) {
    if (set[1] == '-' && set[2] && set[2] != ']') {
      if ((unsigned char)c >= (unsigned char)set[0] && (unsigned char)c <= (unsigned char)set[2])
        found = true;
      set += 3;
    } else if (*set++ == c) found = true;
  }
  *end = *set ? set + 1 : set;
  return found != inverted;
}

int vsscanf(const char *text, const char *format, va_list args) {
  if (!text || !format) { errno = EINVAL; return EOF; }
  const char *input = text;
  int assigned = 0;
  bool converted = false;
  while (*format) {
    if (space(*format)) {
      while (space(*format)) ++format;
      while (space(*input)) ++input;
      continue;
    }
    if (*format != '%') {
      if (*input != *format) return !*input && !converted ? EOF : assigned;
      ++input;
      ++format;
      continue;
    }
    ++format;
    const bool suppress = *format == '*';
    if (suppress) ++format;
    int width = 0;
    while (isdigit((unsigned char)*format)) {
      const int d = *format++ - '0';
      width = width > (INT_MAX - d) / 10 ? INT_MAX : width * 10 + d;
    }
    Length length = Normal;
    if (*format == 'h') { length = *++format == 'h' ? (++format, HH) : H; }
    else if (*format == 'l') { length = *++format == 'l' ? (++format, LL) : L; }
    else if (*format == 'z') { ++format; length = Z; }
    else if (*format == 't') { ++format; length = T; }
    else if (*format == 'j') { ++format; length = J; }
    const char spec = *format;
    if (spec) ++format;
    if (spec == 'n') {
      if (!suppress) store(va_arg(args, void *), length, (uint64_t)(input - text));
      continue;
    }
    if (spec != 'c' && spec != '[') while (space(*input)) ++input;
    if (spec == '%') {
      if (*input != '%') return !*input && !converted ? EOF : assigned;
      ++input;
      continue;
    }
    if (!*input) return converted ? assigned : EOF;
    switch (spec) {
      case 'd': case 'u': case 'i': case 'o': case 'x': case 'X': case 'p': {
        const unsigned base = spec == 'i' ? 0 : spec == 'o' ? 8
            : spec == 'd' || spec == 'u' ? 10 : 16;
        uint64_t value = 0;
        if (!scan_integer(&input, width ? width : INT_MAX, base, &value)) return assigned;
        if (!suppress) store(va_arg(args, void *), spec == 'p' ? Z : length, value);
        break;
      }
      case 'c': case 's': case '[': {
        if (length != Normal) { errno = ENOSYS; return assigned; }
        const char *set = format;
        if (spec == '[') (void)in_set(set, 0, &format);
        char *out = suppress ? NULL : va_arg(args, char *);
        int left = width ? width : spec == 'c' ? 1 : INT_MAX;
        const char *start = input, *end;
        while (left && *input && (spec == 'c' || (spec == 's' ? !space(*input) : in_set(set, *input, &end)))) {
          if (out) *out++ = *input;
          ++input;
          --left;
        }
        if (input == start || (spec == 'c' && left)) return assigned;
        if (out && spec != 'c') *out = '\0';
        break;
      }
      default:
        errno = ENOSYS;
        return assigned;
    }
    converted = true;
    if (!suppress) ++assigned;
  }
  return assigned;
}
int sscanf(const char *text, const char *format, ...) {
  va_list args;
  va_start(args, format);
  const int result = vsscanf(text, format, args);
  va_end(args);
  return result;
}
