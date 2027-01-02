extern "C" {
__attribute__((visibility("hidden"))) void *__dso_handle = &__dso_handle;
void __cxa_finalize(void *);
int __cxa_atexit(void (*)(void *), void *, void *);

// Ties callbacks to this library, so that they run before it is unloaded. The
// one of the program would keep them until exit.
__attribute__((visibility("hidden"))) int atexit(void (*function)()) {
  return __cxa_atexit(reinterpret_cast<void (*)(void *)>(function), nullptr, __dso_handle);
}
}

__attribute__((destructor)) static void finalize_dso() {
  __cxa_finalize(__dso_handle);
}
