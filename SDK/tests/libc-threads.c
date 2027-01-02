#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <undoscrt/process.h>
#include "../../CRT/libc/backend.h"

void test_io(int error, int present, size_t limit);
const char *test_output(void);
void test_clear_output(void);

enum { THREADS = 8, LINES = 60 };
#define CHECK(expression) do { if (!(expression)) return __LINE__; } while (0)

static char failed;
static void *worker(void *argument) {
  const int id = (int)(size_t)argument;
  void *result = NULL;
  for (int i = 0; i < LINES; ++i) {
    errno = id + 1;
    unsigned char *memory = malloc(64);
    if (!memory) { result = &failed; break; }
    memset(memory, id, 64);
    fprintf(stderr, "<%d:%s>\n", id, "abcdefgh");
    for (int j = 0; j < 64; ++j) if (memory[j] != id) result = &failed;
    free(memory);
    if (errno != id + 1) result = &failed;
  }
  crt_thread_exit();
  return result;
}

// Lines from different threads must not mix, although the mocked device
// accepts only two bytes for each write. More threads than errno slots run.
int test_threads(void) {
  errno = 77;
  test_clear_output();
  test_io(0, 1, 2);
  for (int round = 0; round < 6; ++round) {
    pthread_t threads[THREADS];
    test_clear_output();
    for (int i = 0; i < THREADS; ++i)
      CHECK(!pthread_create(&threads[i], NULL, worker, (void *)(size_t)i));
    for (int i = 0; i < THREADS; ++i) {
      void *result = NULL;
      CHECK(!pthread_join(threads[i], &result) && !result);
    }
    int lines = 0;
    for (const char *text = test_output(); *text; ++lines) {
      char id = text[1];
      CHECK(text[0] == '<' && id >= '0' && id < '0' + THREADS && !strncmp(text + 2, ":abcdefgh>\n", 11));
      text += 13;
    }
    CHECK(lines == THREADS * LINES);
  }
  CHECK(errno == 77);
  test_clear_output();
  return 0;
}
