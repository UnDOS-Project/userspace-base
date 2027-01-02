#pragma once

/* ebx, esi, edi, ebp, esp, eip. The signal mask and x87 state are not saved. */
typedef unsigned long jmp_buf[6];

#ifdef __cplusplus
extern "C" {
#endif
int setjmp(jmp_buf environment) __attribute__((returns_twice));
#ifdef __cplusplus
[[noreturn]]
#else
_Noreturn
#endif
void longjmp(jmp_buf environment, int value);
#ifdef __cplusplus
}
#endif
#define setjmp(environment) setjmp(environment)
