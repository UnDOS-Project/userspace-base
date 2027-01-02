#include <stddef.h>
#include <stdlib.h>

#include "backend.h"

// The SDK builds C++ without exceptions, so a failed plain `new` cannot throw.
// It ends the process; use the nothrow form to handle the failure.
namespace std {
struct nothrow_t;
}

namespace {
void *allocate(size_t size) { return malloc(size ? size : 1); }
void *allocate_or_abort(size_t size) {
  void *result = allocate(size);
  if (!result) abort();
  return result;
}
volatile int guard_lock;
void lock_guards() {
  while (__atomic_exchange_n(&guard_lock, 1, __ATOMIC_ACQUIRE)) undos_libc_pause();
}
void unlock_guards() { __atomic_store_n(&guard_lock, 0, __ATOMIC_RELEASE); }
}

void *operator new(size_t size) { return allocate_or_abort(size); }
void *operator new[](size_t size) { return allocate_or_abort(size); }
void *operator new(size_t size, const std::nothrow_t &) noexcept { return allocate(size); }
void *operator new[](size_t size, const std::nothrow_t &) noexcept { return allocate(size); }
void operator delete(void *memory) noexcept { free(memory); }
void operator delete[](void *memory) noexcept { free(memory); }
void operator delete(void *memory, size_t) noexcept { free(memory); }
void operator delete[](void *memory, size_t) noexcept { free(memory); }
void operator delete(void *memory, const std::nothrow_t &) noexcept { free(memory); }
void operator delete[](void *memory, const std::nothrow_t &) noexcept { free(memory); }

extern "C" {
[[noreturn]] void __cxa_pure_virtual() { abort(); }

// Function-local statics. Byte 0 of the guard is the compiler's "initialized"
// flag; byte 1 marks an initialization in progress.
int __cxa_guard_acquire(char *guard) {
  for (;;) {
    lock_guards();
    const bool initialized = guard[0];
    const bool claimed = !initialized && !guard[1];
    if (claimed) guard[1] = 1;
    unlock_guards();
    if (initialized) return 0;
    if (claimed) return 1;
    undos_libc_pause();
  }
}
void __cxa_guard_release(char *guard) {
  lock_guards();
  __atomic_store_n(&guard[0], 1, __ATOMIC_RELEASE);
  guard[1] = 0;
  unlock_guards();
}
void __cxa_guard_abort(char *guard) {
  lock_guards();
  guard[1] = 0;
  unlock_guards();
}
}
