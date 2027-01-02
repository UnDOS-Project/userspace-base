#include <time.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include "backend.h"

static const char days[7][10] = {"Sunday", "Monday", "Tuesday", "Wednesday",
                                 "Thursday", "Friday", "Saturday"};
static const char months[12][10] = {"January", "February", "March", "April", "May", "June",
                                    "July", "August", "September", "October", "November",
                                    "December"};

static bool leap(long long year) { return !(year % 4) && (year % 100 || !(year % 400)); }

// Days from 1970-01-01 to the first day of `month` (0-11) in `year`.
static long long days_before(long long year, int month) {
  static const short offsets[12] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
  const long long y = year - 1;
  const long long leaps = (y >= 0 ? y / 4 - y / 100 + y / 400
                                  : -((3 - y) / 4) + (99 - y) / 100 - (399 - y) / 400);
  return 365 * (year - 1970) + leaps - 477 + offsets[month] + (month > 1 && leap(year));
}

time_t time(time_t *result) {
  const time_t now = (time_t)(undos_libc_uptime_ms() / 1000);
  if (result) *result = now;
  return now;
}
clock_t clock(void) { return (clock_t)undos_libc_uptime_ms(); }
double difftime(time_t end, time_t start) { return (double)end - (double)start; }

struct tm *gmtime(const time_t *value) {
  static struct tm result;
  if (!value) return NULL;
  long long day = *value / 86400;
  int second = (int)(*value % 86400);
  if (second < 0) { second += 86400; --day; }
  long long year = 1970 + day / 366;
  if (day < 0) year = 1970 + day / 365 - 1;
  while (days_before(year + 1, 0) <= day) ++year;
  int month = 0;
  while (month < 11 && days_before(year, month + 1) <= day) ++month;
  result.tm_sec = second % 60;
  result.tm_min = second / 60 % 60;
  result.tm_hour = second / 3600;
  result.tm_mday = (int)(day - days_before(year, month)) + 1;
  result.tm_mon = month;
  result.tm_year = (int)(year - 1900);
  result.tm_wday = (int)(((day + 4) % 7 + 7) % 7);
  result.tm_yday = (int)(day - days_before(year, 0));
  result.tm_isdst = 0;
  return &result;
}
struct tm *localtime(const time_t *value) { return gmtime(value); }

time_t mktime(struct tm *value) {
  if (!value) return -1;
  long long year = 1900LL + value->tm_year + value->tm_mon / 12;
  int month = value->tm_mon % 12;
  if (month < 0) { month += 12; --year; }
  const long long seconds = (days_before(year, month) + value->tm_mday - 1) * 86400LL +
      value->tm_hour * 3600LL + value->tm_min * 60LL + value->tm_sec;
  if (seconds > LONG_MAX || seconds < LONG_MIN) return -1;
  const time_t result = (time_t)seconds;
  *value = *gmtime(&result);
  return result;
}

static const char *name(const char table[][10], int index, int count) {
  return index >= 0 && index < count ? table[index] : "?";
}
char *asctime(const struct tm *value) {
  static char text[64];
  if (!value) return NULL;
  (void)snprintf(text, sizeof(text), "%.3s %.3s%3d %.2d:%.2d:%.2d %d\n",
                 name(days, value->tm_wday, 7), name(months, value->tm_mon, 12),
                 value->tm_mday, value->tm_hour, value->tm_min, value->tm_sec,
                 1900 + value->tm_year);
  return text;
}
char *ctime(const time_t *value) { return asctime(localtime(value)); }

size_t strftime(char *buffer, size_t size, const char *format, const struct tm *value) {
  if (!buffer || !size || !format || !value) return 0;
  size_t used = 0;
  const int hour = value->tm_hour % 12 ? value->tm_hour % 12 : 12;
  for (; *format; ++format) {
    char piece[64];
    const char *expansion = NULL;
    int number = 0, digits = 2;
    if (*format != '%') {
      if (used + 1 >= size) return 0;
      buffer[used++] = *format;
      continue;
    }
    switch (*++format) {
      case 'a': case 'A': expansion = name(days, value->tm_wday, 7); break;
      case 'b': case 'B': case 'h': expansion = name(months, value->tm_mon, 12); break;
      case 'c':
        if (!strftime(piece, sizeof(piece), "%a %b %d %H:%M:%S %Y", value)) return 0;
        expansion = piece;
        break;
      case 'x': case 'D':
        if (!strftime(piece, sizeof(piece), "%m/%d/%y", value)) return 0;
        expansion = piece;
        break;
      case 'X': case 'T':
        if (!strftime(piece, sizeof(piece), "%H:%M:%S", value)) return 0;
        expansion = piece;
        break;
      case 'F':
        if (!strftime(piece, sizeof(piece), "%Y-%m-%d", value)) return 0;
        expansion = piece;
        break;
      case 'd': number = value->tm_mday; break;
      case 'H': number = value->tm_hour; break;
      case 'I': number = hour; break;
      case 'j': number = value->tm_yday + 1; digits = 3; break;
      case 'm': number = value->tm_mon + 1; break;
      case 'M': number = value->tm_min; break;
      case 'p': expansion = value->tm_hour < 12 ? "AM" : "PM"; break;
      case 'S': number = value->tm_sec; break;
      case 'U': number = (value->tm_yday + 7 - value->tm_wday) / 7; break;
      case 'W': number = (value->tm_yday + 7 - (value->tm_wday + 6) % 7) / 7; break;
      case 'w': number = value->tm_wday; digits = 1; break;
      case 'y': number = ((value->tm_year % 100) + 100) % 100; break;
      case 'Y': number = 1900 + value->tm_year; digits = 1; break;
      case 'Z': expansion = ""; break;
      case '%': expansion = "%"; break;
      default: return 0;
    }
    if (!expansion) {
      (void)snprintf(piece, sizeof(piece), "%.*d", digits, number);
      expansion = piece;
    }
    const bool abbreviated = *format == 'a' || *format == 'b' || *format == 'h';
    for (int i = 0; expansion[i] && (!abbreviated || i < 3); ++i) {
      if (used + 1 >= size) return 0;
      buffer[used++] = expansion[i];
    }
  }
  buffer[used] = '\0';
  return used;
}
