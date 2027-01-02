#pragma once

#include <stddef.h>

namespace undos::crt {
class ExitCallbacks {
  struct Entry {
    void (*function)(void *){};
    void *argument{};
    void *dso{};
    void (*plain)(){};
  };
  static constexpr size_t CAPACITY = 128;
  Entry entries[CAPACITY]{};
  size_t count{};

public:
  int add(void (*function)(void *), void *argument, void *dso) {
    if (!function || count == CAPACITY) return -1;
    entries[count++] = {.function = function, .argument = argument, .dso = dso, .plain = nullptr};
    return 0;
  }

  int add(void (*function)()) {
    if (!function || count == CAPACITY) return -1;
    entries[count++] = {.function = nullptr, .argument = nullptr, .dso = nullptr, .plain = function};
    return 0;
  }

  void finalize(void *dso = nullptr) {
    // Restart after each callback: callbacks may register more callbacks.
    for (size_t i = count; i > 0;) {
      auto &entry = entries[--i];
      if (dso && entry.dso != dso) continue;
      const Entry call = entry;
      // Close the gap: libraries can come and go many times before exit.
      for (--count; i < count; ++i) entries[i] = entries[i + 1];
      if (call.plain) call.plain();
      else call.function(call.argument);
      i = count;
    }
  }
};
}
