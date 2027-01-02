#pragma once

// Freestanding process-lifetime helpers for userland applications.

#ifdef __cplusplus
extern "C" {
#endif
// The program and its shared libraries, as the loader mapped them; see
// undos/abi.h.
struct UnDOSModuleTableV1;
const struct UnDOSModuleTableV1 *crt_module_table(void);
// Releases the calling thread's CRT state (errno). ExitThread calls it; code
// that ends a thread with the raw syscall must call it first.
void crt_thread_exit(void);

/** Terminates the current process with `exitCode`; never returns. */
#ifdef __cplusplus
#define UNDOS_CRT_NORETURN [[noreturn]]
#else
#define UNDOS_CRT_NORETURN _Noreturn
#endif
UNDOS_CRT_NORETURN void crt_exit(int exitCode);
UNDOS_CRT_NORETURN void crt_immediate_exit(int exitCode);
UNDOS_CRT_NORETURN void exit(int exitCode);
UNDOS_CRT_NORETURN void _Exit(int exitCode);
int atexit(void (*function)(void));
extern char **environ;
#undef UNDOS_CRT_NORETURN

#ifdef __cplusplus
}
#endif
