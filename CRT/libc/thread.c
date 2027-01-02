#include <errno.h>
#include <stddef.h>
#include <stdbool.h>
#include <undoscrt/process.h>
#include "backend.h"
#include "lock.h"

static void guard_enter(volatile int *guard) {
  while (__atomic_exchange_n(guard, 1, __ATOMIC_ACQUIRE)) undos_libc_pause();
}
static void guard_leave(volatile int *guard) { __atomic_store_n(guard, 0, __ATOMIC_RELEASE); }

void undos_libc_lock(UndosLock *lock) {
  const uint32_t self = undos_libc_thread_id();
  for (;;) {
    guard_enter(&lock->guard);
    const bool mine = !lock->depth || lock->owner == self;
    if (mine) {
      lock->owner = self;
      ++lock->depth;
    }
    guard_leave(&lock->guard);
    if (mine) return;
    undos_libc_pause();
  }
}
void undos_libc_unlock(UndosLock *lock) {
  guard_enter(&lock->guard);
  --lock->depth;
  guard_leave(&lock->guard);
}

// ABI v1 has no thread-local storage. Each thread that touches errno gets a
// slot, released by ExitThread. The table covers the 32-thread process limit.
#define ERRNO_SLOTS 32
static struct {
  uint32_t thread;
  int value;
  bool used;
} errno_slots[ERRNO_SLOTS];
static int errno_overflow;
static volatile int errno_guard;

int *__undos_errno(void) {
  const uint32_t self = undos_libc_thread_id();
  int *result = NULL;
  size_t available = ERRNO_SLOTS;
  guard_enter(&errno_guard);
  for (size_t i = 0; i < ERRNO_SLOTS && !result; ++i) {
    if (!errno_slots[i].used) {
      if (available == ERRNO_SLOTS) available = i;
    } else if (errno_slots[i].thread == self) result = &errno_slots[i].value;
  }
  if (!result && available < ERRNO_SLOTS) {
    errno_slots[available].used = true;
    errno_slots[available].thread = self;
    errno_slots[available].value = 0;
    result = &errno_slots[available].value;
  }
  guard_leave(&errno_guard);
  return result ? result : &errno_overflow;
}

void crt_thread_exit(void) {
  const uint32_t self = undos_libc_thread_id();
  guard_enter(&errno_guard);
  for (size_t i = 0; i < ERRNO_SLOTS; ++i)
    if (errno_slots[i].used && errno_slots[i].thread == self) errno_slots[i].used = false;
  guard_leave(&errno_guard);
}
