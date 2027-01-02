#pragma once

#include <stdint.h>

// Recursive lock for code that may block while it holds the lock. The SDK
// targets a plain 386, so only atomic exchange (xchg) is available.
typedef struct {
  volatile int guard;
  uint32_t owner;
  unsigned depth;
} UndosLock;

void undos_libc_lock(UndosLock *lock);
void undos_libc_unlock(UndosLock *lock);
