#pragma once

#include <stddef.h>

typedef long time_t;
typedef long clock_t;
#define CLOCKS_PER_SEC 1000L

struct tm {
  int tm_sec;
  int tm_min;
  int tm_hour;
  int tm_mday;
  int tm_mon;
  int tm_year;
  int tm_wday;
  int tm_yday;
  int tm_isdst;
};

#ifdef __cplusplus
extern "C" {
#endif
/* UnDOS does not read a hardware clock: time() counts from
   1970-01-01 00:00:00 at boot, so differences are right but dates are not. */
time_t time(time_t *result);
clock_t clock(void);
double difftime(time_t end, time_t start);
struct tm *gmtime(const time_t *value);
struct tm *localtime(const time_t *value);
time_t mktime(struct tm *value);
char *asctime(const struct tm *value);
char *ctime(const time_t *value);
size_t strftime(char *buffer, size_t size, const char *format, const struct tm *value);
#ifdef __cplusplus
}
#endif
