#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>
#include <limits.h>
#include <errno.h>
#include <setjmp.h>
#include <ctype.h>
#include <strings.h>
#include <dirent.h>
#include <sys/stat.h>
#include <time.h>
#include "../../CRT/libc/backend.h"

void test_io(int error, int present, size_t limit);
const char *test_output(void);
void test_clear_output(void);
void test_fail_after(size_t count);
void test_input(const char *text);
void test_tell_position(uint64_t value);
void test_tell_native(void);
unsigned test_last_open_mode(void);
uint64_t test_last_end(void);
int test_end_calls(void);
int test_libc_cpp(void);
void test_fs_reset(void);
void test_fs_errors(int operation, int close_error);
void test_fs_move_error(int error);
int test_fs_closes(void);
int test_fs_moves(void);
int test_fs_replace(void);
unsigned test_fs_mode(void);
const char *test_fs_name(void);
static jmp_buf exit_jump;
static int exit_code;
int test_threads(void);
void test_uptime(uint32_t milliseconds);
_Noreturn void test_terminate(int code) {
  exit_code = code;
  longjmp(exit_jump, 1);
}
int undos_test_app_main(int argc, char **argv) { (void)argc; (void)argv; return 0; }
static void output_at_exit(void) { fputs("callback", stdout); }

#define CHECK(expression) do { if (!(expression)) return __LINE__; } while (0)

static int format_args(char *buffer, size_t size, const char *format, ...) {
  va_list args;
  va_start(args, format);
  int result = vsnprintf(buffer, size, format, args);
  va_end(args);
  return result;
}

static int compare_ints(const void *a, const void *b) {
  const int left = *(const int *)a, right = *(const int *)b;
  return (left > right) - (left < right);
}
static int string_format_tests(void) {
  char text[64], word[16];
  CHECK(sprintf(text, "%05d|%-4s|%#x", -42, "ab", 255) == 15 && !strcmp(text, "-0042|ab  |0xff"));
  int a = 0, b = 0, n = 0;
  unsigned u = 0;
  short h = 0;
  long long wide = 0;
  CHECK(sscanf(" 12 -7 ff", "%d%d%x", &a, &b, &u) == 3 && a == 12 && b == -7 && u == 255);
  CHECK(sscanf("0x1F 010 9", "%i %i %i", &a, &b, &n) == 3 && a == 31 && b == 8 && n == 9);
  CHECK(sscanf("12345", "%2d%*1d%hd%n", &a, &h, &n) == 2 && a == 12 && h == 45 && n == 5);
  CHECK(sscanf("-9223372036854775807", "%lld", &wide) == 1 && wide == -9223372036854775807ll);
  CHECK(sscanf("key = value]x", "%15[a-z] = %[^]]", word, text) == 2 &&
        !strcmp(word, "key") && !strcmp(text, "value"));
  CHECK(sscanf("abcdef", "%3s%2c", word, text) == 2 && !strcmp(word, "abc") && !memcmp(text, "de", 2));
  CHECK(sscanf("50%", "%d%%", &a) == 1 && a == 50);
  CHECK(sscanf("", "%d", &a) == EOF && sscanf("x", "%d", &a) == 0);
  CHECK(sscanf("7 x", "%d %d", &a, &b) == 1 && sscanf("7", "%d %d", &a, &b) == 1);
  CHECK(sscanf("abc", "abd%d", &a) == 0);
  errno = 0;
  CHECK(sscanf("1.5", "%f", (float *)NULL) == 0 && errno == ENOSYS);
  return 0;
}
static int c89_tests(void) {
  for (int ch = -1; ch < 256; ++ch) {
    CHECK(!!isalnum(ch) == (isalpha(ch) || isdigit(ch)) && !!isalpha(ch) == (isupper(ch) || islower(ch)));
    CHECK(!!isgraph(ch) == (isalnum(ch) || ispunct(ch)) && !(iscntrl(ch) && isprint(ch)));
  }
  CHECK(iscntrl(127) && iscntrl(0) && !iscntrl(EOF) && isxdigit('F') && !isxdigit('g') && ispunct('_'));
  char text[8];
  CHECK(strxfrm(text, "abcdefghij", sizeof(text)) == 10 && !strcmp(text, "abcdefg") && strcoll("a", "b") < 0);
  CHECK(div(-7, 2).quot == -3 && div(-7, 2).rem == -1 && ldiv(9l, 4l).rem == 1);
  srand(5);
  const int first = rand();
  srand(5);
  CHECK(rand() == first && first >= 0 && first <= RAND_MAX);
  for (int count = 0; count < 40; ++count) {
    int values[40], sum = 0;
    for (int i = 0; i < count; ++i) sum += values[i] = rand() % 20;
    qsort(values, (size_t)count, sizeof(int), compare_ints);
    for (int i = 0; i < count; ++i) {
      CHECK(!i || values[i - 1] <= values[i]);
      const int *found = bsearch(&values[i], values, (size_t)count, sizeof(int), compare_ints);
      CHECK(found && *found == values[i]);
      sum -= values[i];
    }
    const int missing = 99;
    CHECK(!sum && !bsearch(&missing, values, (size_t)count, sizeof(int), compare_ints));
  }
  return 0;
}
static int time_tests(void) {
  char text[64];
  test_uptime(61999);
  time_t now = 0;
  CHECK(time(&now) == 61 && now == 61 && clock() == 61999 && difftime(61, 1) == 60.0);
  CHECK(!strcmp(ctime(&now), "Thu Jan  1 00:01:01 1970\n"));
  const time_t leap_day = 951827696; /* 2000-02-29 12:34:56 */
  struct tm value = *gmtime(&leap_day);
  CHECK(value.tm_year == 100 && value.tm_mon == 1 && value.tm_mday == 29 && value.tm_wday == 2 && value.tm_yday == 59);
  CHECK(strftime(text, sizeof(text), "%Y-%m-%d %H:%M:%S %a %B %I%p %j %U %W %y%%", &value) &&
        !strcmp(text, "2000-02-29 12:34:56 Tue February 12PM 060 09 09 00%"));
  CHECK(strftime(text, 4, "%Y", &value) == 0 && strftime(text, 5, "%Y", &value) == 4);
  CHECK(mktime(&value) == leap_day);
  value.tm_mon = 14; value.tm_mday = 0; value.tm_hour = -1; /* 2001-02-28 minus one hour */
  CHECK(mktime(&value) != -1 && value.tm_year == 101 && value.tm_mon == 1 && value.tm_mday == 27 && value.tm_hour == 23);
  for (long long at = INT32_MIN; at <= INT32_MAX; at += 86399 * 37ll) {
    const time_t stamp = (time_t)at;
    value = *localtime(&stamp);
    CHECK(mktime(&value) == stamp);
  }
  const time_t before = -1;
  CHECK(!strcmp(ctime(&before), "Wed Dec 31 23:59:59 1969\n"));
  return 0;
}
static int filesystem_tests(void) {
  struct stat info;
  test_fs_reset();
  CHECK(!stat("/VOL/FILE", &info) && S_ISREG(info.st_mode) && (info.st_mode & 0222));
  CHECK(info.st_size == 1234 && !strcmp(ctime(&info.st_mtime), "Thu Jan  1 12:34:30 2026\n"));
  CHECK(!stat("/VOL/RO", &info) && S_ISREG(info.st_mode) && !(info.st_mode & 0222));
  CHECK(!stat("//VOL/./DIR/", &info) && S_ISDIR(info.st_mode) && (info.st_mode & 0111));
  errno = 0;
  CHECK(stat("VOL/FILE", &info) == -1 && errno == EINVAL);
  CHECK(stat("/VOL/../FILE", &info) == -1 && errno == EINVAL);
  CHECK(stat("/VOL/MISSING", &info) == -1 && errno == ENOENT);
  char long_path[257];
  memset(long_path, 'a', 256);
  long_path[0] = '/'; long_path[256] = 0;
  CHECK(stat(long_path, &info) == -1 && errno == ENAMETOOLONG);
  long_path[255] = 0;
  CHECK(rename(long_path, "/NEW") == -1 && errno == ENOENT);
  test_fs_reset();
  CHECK(!mkdir("/VOL/NEW", 0) && test_fs_mode() == 8 && test_fs_closes() == 1);
  CHECK(mkdir("/VOL/DIR", 0777) == -1 && errno == EEXIST);
  CHECK(!remove("/VOL/FILE") && test_fs_mode() == 4);
  test_fs_reset();
  DIR *directory = opendir("/VOL");
  CHECK(directory && test_fs_mode() == 1);
  struct dirent *entry = readdir(directory);
  CHECK(entry && !entry->d_ino && !strcmp(entry->d_name, "DIR"));
  entry = readdir(directory);
  CHECK(entry && !strcmp(entry->d_name, "FILE"));
  errno = EBUSY;
  CHECK(!readdir(directory) && errno == EBUSY);
  test_fs_errors(EIO, 0);
  CHECK(!readdir(directory) && errno == EIO);
  test_fs_errors(0, 0);
  CHECK(!closedir(directory) && test_fs_closes() == 1);
  CHECK(!opendir("/VOL/FILE") && errno == ENOTDIR);
  CHECK(test_fs_closes() == 2);
  test_fs_reset();
  CHECK(!rename("/VOL/FILE", "/VOL/NEW") && test_fs_moves() == 1 &&
        !test_fs_replace() && !strcmp(test_fs_name(), "NEW"));
  test_fs_reset();
  CHECK(!rename("/VOL/FILE", "/VOL/DEST") && test_fs_moves() == 1 &&
        test_fs_replace() && !strcmp(test_fs_name(), "DEST") && test_fs_closes() == 3);
  test_fs_reset();
  test_fs_move_error(ENOSYS);
  CHECK(rename("/VOL/FILE", "/VOL/DEST") == -1 && errno == ENOSYS &&
        test_fs_moves() == 1 && test_fs_replace() && test_fs_closes() == 3);
  test_fs_reset();
  CHECK(rename("/VOL/FILE", "/VOL/DIR") == -1 && errno == EISDIR && !test_fs_moves());
  CHECK(rename("/VOL/DIR", "/VOL/OTHER") == -1 && errno == EEXIST && !test_fs_moves());
  CHECK(rename("/VOL/DIR", "/VOL/OTHER/NEW") == -1 && errno == ENOSYS && !test_fs_moves());
  CHECK(!rename("/VOL/DIR", "/VOL/NEW") && test_fs_moves() == 1 && !test_fs_replace());
  test_fs_reset();
  test_fs_errors(EIO, EBUSY);
  CHECK(stat("/VOL/FILE", &info) == -1 && errno == EIO && test_fs_closes() == 1);
  CHECK(remove("/VOL/FILE") == -1 && errno == EIO && test_fs_closes() == 2);
  test_fs_errors(0, EBUSY);
  CHECK(mkdir("/VOL/NEW", 0) == -1 && errno == EBUSY);
  return 0;
}

int main(void) {
  for (int (*const *test)(void) = (int (*const[])(void)) {string_format_tests, c89_tests, time_tests, NULL}; *test; ++test) {
    const int line = (*test)();
    if (line) return line;
  }
  char text[256];
  int fs_result = filesystem_tests();
  if (fs_result) return fs_result;
  CHECK(isdigit('0') && isdigit('9') && !isdigit('/') && !isdigit(':'));
  CHECK(isprint(' ') && isprint('~') && !isprint('\x1f') && !isprint('\x7f'));
  CHECK(isspace(' ') && isspace('\t') && isspace('\n') && isspace('\v') &&
        isspace('\f') && isspace('\r') && !isspace('\b') && !isspace('A'));
  CHECK(tolower('A') == 'a' && tolower('Z') == 'z' && tolower('a') == 'a');
  CHECK(toupper('a') == 'A' && toupper('z') == 'Z' && toupper('A') == 'A');
  CHECK(tolower('@') == '@' && tolower('[') == '[' &&
        toupper('`') == '`' && toupper('{') == '{');
  CHECK(!isdigit(EOF) && !isprint(EOF) && !isspace(EOF));
  CHECK(tolower(EOF) == EOF && toupper(EOF) == EOF);
  for (int c = 128; c <= UCHAR_MAX; ++c) {
    CHECK(!isdigit(c) && !isprint(c) && !isspace(c));
    CHECK(tolower(c) == c && toupper(c) == c);
  }
  CHECK(!strcasecmp("AbC", "aBc") && strcasecmp("abc", "ABCD") < 0);
  CHECK(strcasecmp("ABCD", "abc") > 0 && !strcasecmp("", ""));
  CHECK(!strncasecmp("AbC", "aBd", 2) && strncasecmp("AbC", "aBd", 3) < 0);
  CHECK(!strncasecmp("", "x", 0) && strncasecmp("", "x", 1) < 0);
  CHECK(strcasecmp("\x80", "\x7f") > 0 && strncasecmp("\xff", "\x80", 1) > 0);
  char original[] = "Duplicate";
  char *duplicate = strdup(original);
  CHECK(duplicate && duplicate != original && !strcmp(duplicate, original));
  original[0] = 'X';
  CHECK(duplicate[0] == 'D');
  free(duplicate);
  duplicate = strdup("");
  CHECK(duplicate && !*duplicate);
  free(duplicate);
  static char too_large[128 * 1024 + 1];
  memset(too_large, 'a', sizeof(too_large) - 1);
  errno = 0;
  CHECK(!strdup(too_large) && errno == ENOMEM);
  CHECK(test_libc_cpp());
  CHECK(snprintf(text, sizeof(text), "%s %c %d %u %x %X %o %%", "hi", '!', INT_MIN,
                 UINT_MAX, 0xab, 0xab, 9u) > 0);
  CHECK(strstr(text, "hi ! -2147483648 4294967295 ab AB 11 %") == text);
  CHECK(snprintf(text, 4, "abcdef") == 6 && !strcmp(text, "abc"));
  CHECK(snprintf(text, 1, "x") == 1 && text[0] == '\0');
  CHECK(snprintf(NULL, 1, "x") == -1 && errno == EINVAL);
  CHECK(snprintf(NULL, 0, "%s", "count") == 5);
  CHECK(snprintf(NULL, 0, "%0600d", 73) == 600);
  CHECK(snprintf(text, sizeof(text), "%+08d|%-5s|%#x|%#.0o|%.0u|%.3s",
                 -42, "x", 42u, 0u, 0u, "abcdef") == 26);
  CHECK(!strcmp(text, "-0000042|x    |0x2a|0||abc"));
  CHECK(format_args(text, sizeof(text), "%lld %llu", LLONG_MIN, ULLONG_MAX) == 41);
  CHECK(!strcmp(text, "-9223372036854775808 18446744073709551615"));
  CHECK(snprintf(text, sizeof(text), "%*.*d", -7, 3, 4) == 7 && !strcmp(text, "004    "));
  CHECK(snprintf(text, sizeof(text), "%hhd %hhu %zu", 255, 257, (size_t)17) == 7);
  CHECK(!strcmp(text, "-1 1 17"));
  CHECK(snprintf(text, sizeof(text), "%f", 1.0) < 0 && errno == ENOSYS);
  CHECK(snprintf(text, sizeof(text), "%n", (int *)0) < 0 && errno == ENOSYS);
  CHECK(snprintf(text, sizeof(text), "%") < 0 && errno == EINVAL);
  CHECK(snprintf(text, sizeof(text), "%99999999999d", 1) < 0 && errno == EOVERFLOW);

  CHECK(malloc(0) == NULL && calloc(0, 4) == NULL);
  char *memory = malloc(17);
  CHECK(memory && (uintptr_t)memory % 16 == 0);
  strcpy(memory, "retained");
  CHECK(realloc(memory, SIZE_MAX) == NULL && errno == ENOMEM && !strcmp(memory, "retained"));
  char *grown = realloc(memory, 200);
  CHECK(grown && !strcmp(grown, "retained"));
  CHECK(realloc(grown, 0) == NULL);
  CHECK(calloc(SIZE_MAX, 2) == NULL && errno == ENOMEM);
  memory = calloc(7, 3);
  CHECK(memory);
  for (int i = 0; i < 21; ++i) CHECK(memory[i] == 0);
  free(memory);
  CHECK(malloc(1024 * 1024) == NULL && errno == ENOMEM);
  char *end;
  CHECK(strtol(" -0x20tail", &end, 0) == -32 && !strcmp(end, "tail"));
  CHECK(strtol("0x", &end, 0) == 0 && *end == 'x');
  CHECK(strtol("n/a", &end, 10) == 0 && *end == 'n');
  CHECK(strtol("9", &end, 1) == 0 && errno == EINVAL);
  CHECK(strtol("99999999999999999999999999", &end, 10) == LONG_MAX && errno == ERANGE);
  CHECK(strtol("-99999999999999999999999999", &end, 10) == LONG_MIN && errno == ERANGE);
  CHECK(strtoul("-1", &end, 10) == ULONG_MAX);
  snprintf(text, sizeof(text), "-%lu", ULONG_MAX);
  CHECK(strtoul(text, &end, 10) == 1);
  CHECK(atoi(" -73") == -73 && abs(-7) == 7);
  CHECK(!getenv("PATH") && system(NULL) == 0 && system("x") == -1 && errno == ENOSYS);
  strcpy(text, "abc");
  CHECK(!strcmp(strncat(text, "defg", 2), "abcde"));
  CHECK(memchr(text, 'c', 5) == text + 2);
  CHECK(strspn("abc1", "abc") == 3 && strcspn("abc1", "1") == 3);
  CHECK(strpbrk("abc1", "1")[0] == '1');
  strcpy(text, ",one::two");
  CHECK(!strcmp(strtok(text, ",:"), "one") && !strcmp(strtok(NULL, ",:"), "two"));
  CHECK(strtok(NULL, ",:") == NULL);
  CHECK(!strcmp(strerror(ENOSYS), "Operation not supported"));

  CHECK(setvbuf(stdout, NULL, _IOLBF, BUFSIZ) == 0);
  CHECK(fputs("buffered", stdout) >= 0 && !strcmp(test_output(), ""));
  CHECK(puts(" hello") >= 0 && !strcmp(test_output(), "buffered hello\n"));
  test_clear_output();
  CHECK(printf("%s %d", "value", 73) == 8 && !strcmp(test_output(), ""));
  CHECK(fflush(NULL) == 0 && !strcmp(test_output(), "value 73"));
  test_io(EIO, 1, 2);
  CHECK(fputs("pending", stdout) >= 0 && fflush(stdout) == EOF && ferror(stdout));
  test_io(0, 1, 2);
  clearerr(stdout);
  CHECK(fflush(stdout) == 0 && !ferror(stdout));
  test_clear_output();
  test_fail_after(3);
  CHECK(fputs("partial", stdout) >= 0 && fflush(stdout) == EOF && ferror(stdout));
  CHECK(!strcmp(test_output(), "par"));
  test_fail_after(SIZE_MAX);
  CHECK(fflush(stdout) == 0 && !strcmp(test_output(), "partial"));
  CHECK(ferror(stdout)); // Successful I/O does not clear the sticky error indicator.
  CHECK(fprintf(stdout, "%d", 7) == 1);
  clearerr(stdout);
  CHECK(setvbuf(stdout, NULL, _IONBF, 0) != 0 && errno == EINVAL);
  test_io(0, 0, 2);
  CHECK(puts("unavailable") == EOF && ferror(stdout) && errno == EBADF);
  clearerr(stdout);
  CHECK(!ferror(stdout));
  test_io(0, 1, 2);
  CHECK(fwrite("abc", SIZE_MAX, 2, stdout) == 0 && errno == EINVAL);
  clearerr(stdout);
  CHECK(fread(text, 1, 0, stdin) == 0);
  CHECK(fgets(text, sizeof(text), stdin) == text && !strcmp(text, "ab\n"));
  CHECK(getchar() == 'Z' && getchar() == EOF && feof(stdin) && !ferror(stdin));
  CHECK(ungetc('Q', stdin) == 'Q' && !feof(stdin) && getchar() == 'Q');
  CHECK(ungetc(EOF, stdin) == EOF);
  test_io(EIO, 1, 2);
  clearerr(stdin);
  CHECK(getchar() == EOF && ferror(stdin) && !feof(stdin));
  test_io(0, 1, 2);
  FILE *file = fopen("/input", "rb");
  CHECK(file && fread(text, 2, 3, file) == 2 && feof(file));
  CHECK(fseek(file, 0, SEEK_SET) == 0 && ftell(file) == 0 && !feof(file));
  CHECK(fgetc(file) == 'a' && ftell(file) == 1);
  CHECK(ungetc('Q', file) == 'Q' && ftell(file) == 0);
  CHECK(fseek(file, 0, SEEK_CUR) == 0 && fgetc(file) == 'a');
  CHECK(fseek(file, -1, SEEK_END) == 0 && fgetc(file) == 'Z');
  CHECK(fseek(file, 2, SEEK_CUR) == 0 && ftell(file) == 6);
  CHECK(fseek(file, -8, SEEK_CUR) == -1 && errno == EOVERFLOW);
  CHECK(fseek(file, 0, 9) == -1 && errno == EINVAL);
  test_tell_position((uint64_t)LONG_MAX + 1);
  CHECK(ftell(file) == -1 && errno == EOVERFLOW);
  test_tell_position((uint64_t)LONG_MAX);
  CHECK(ftell(file) == LONG_MAX);
  test_tell_native();
  CHECK(fclose(file) == 0);
  file = fopen("/input", "w");
  CHECK(file && test_last_open_mode() ==
      (UNDOS_LIBC_OPEN_WRITE | UNDOS_LIBC_OPEN_CREATE));
  CHECK(test_end_calls() == 1 && test_last_end() == 0);
  CHECK(fread(text, 1, 1, file) == 0 && errno == EBADF);
  clearerr(file);
  CHECK(fwrite("out", 1, 3, file) == 3 && ftell(file) == 3);
  CHECK(fclose(file) == 0);
  file = fopen("/input", "wb+");
  CHECK(file && test_last_open_mode() ==
      (UNDOS_LIBC_OPEN_READ | UNDOS_LIBC_OPEN_WRITE | UNDOS_LIBC_OPEN_CREATE));
  CHECK(test_end_calls() == 1 && test_last_end() == 0);
  CHECK(fread(text, 1, 1, file) == 0 && feof(file));
  CHECK(fwrite("x", 1, 1, file) == 1);
  CHECK(fclose(file) == 0);
  file = fopen("/input", "a");
  CHECK(file && test_last_open_mode() ==
      (UNDOS_LIBC_OPEN_WRITE | UNDOS_LIBC_OPEN_CREATE));
  CHECK(test_end_calls() == 1 && test_last_end() == 4 && ftell(file) == 4);
  CHECK(fread(text, 1, 1, file) == 0 && errno == EBADF);
  clearerr(file);
  CHECK(fseek(file, 0, SEEK_SET) == 0 && fwrite("x", 1, 1, file) == 1 &&
        ftell(file) == 5);
  CHECK(fclose(file) == 0);
  file = fopen("/input", "ab+");
  CHECK(file && test_last_open_mode() ==
      (UNDOS_LIBC_OPEN_READ | UNDOS_LIBC_OPEN_WRITE | UNDOS_LIBC_OPEN_CREATE));
  CHECK(ftell(file) == 0 && test_last_end() == 4);
  CHECK(fclose(file) == 0);
  file = fopen("/input", "r+");
  CHECK(file && test_last_open_mode() ==
      (UNDOS_LIBC_OPEN_READ | UNDOS_LIBC_OPEN_WRITE) && test_end_calls() == 0);
  CHECK(fgetc(file) == 'a');
  CHECK(fclose(file) == 0);
  CHECK(fopen("/input", "rw") == NULL && errno == EINVAL);
  CHECK(fopen("/input", "x") == NULL && errno == EINVAL);
  CHECK(fopen("/missing", "r") == NULL && errno == EIO);
  FILE *files[FOPEN_MAX - 3];
  for (int i = 0; i < FOPEN_MAX - 3; ++i) CHECK((files[i] = fopen("/input", "r")) != NULL);
  CHECK(fopen("/input", "r") == NULL && errno == EMFILE);
  for (int i = 0; i < FOPEN_MAX - 3; ++i) CHECK(fclose(files[i]) == 0);
  CHECK(fputs("wrong direction", stdin) == EOF && errno == EBADF);
  clearerr(stdin);
  CHECK(setvbuf(stderr, NULL, _IONBF, 0) == 0);
  test_io(0, 1, 0);
  CHECK(fputc('x', stderr) == EOF && errno == EIO && ferror(stderr));
  test_io(0, 1, 2);
  clearerr(stderr);
  CHECK(fprintf(stderr, "done %d", 73) == 7);
  CHECK(fflush(stdout) == 0);
  char bulk[5001], copied[5001];
  memset(bulk, 'B', sizeof(bulk) - 1);
  bulk[sizeof(bulk) - 1] = '\0';
  test_clear_output();
  test_io(0, 1, SIZE_MAX);
  CHECK(fwrite(bulk, 1, 5000, stderr) == 5000 && !strcmp(test_output(), bulk));
  test_input(bulk);
  clearerr(stdin);
  CHECK(fread(copied, 1, sizeof(copied), stdin) == 5000 && feof(stdin));
  copied[5000] = '\0';
  CHECK(!strcmp(copied, bulk));
  const int thread_line = test_threads();
  if (thread_line) return thread_line;
  test_clear_output();
  CHECK(fputs("buffered", stdout) >= 0);
  CHECK(atexit(output_at_exit) == 0);
  if (!setjmp(exit_jump)) exit(73);
  CHECK(exit_code == 73 && !strcmp(test_output(), "bufferedcallback"));
  test_clear_output();
  CHECK(fputs("do not flush", stdout) >= 0);
  if (!setjmp(exit_jump)) _Exit(91);
  CHECK(exit_code == 91 && !strcmp(test_output(), ""));
  return 0;
}
