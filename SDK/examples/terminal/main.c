#include <stdio.h>
#include <string.h>
#include <userspace.h>
#include <undoscrt/stdio.h>

int main(int argc, char **argv) {
  HANDLE input, output, error, child;
  if (crt_get_std_handle(StdHandleSelector_Stdin, &input) != 0 ||
      crt_get_std_handle(StdHandleSelector_Stdout, &output) != 0 ||
      crt_get_std_handle(StdHandleSelector_Stderr, &error) != 0)
    return 1;
  const uint32_t invalid[] = {UINT32_MAX};
  if (UD_SYS_CreateProcessV1(argv[0], "", 1, invalid, 1, &child) !=
          SyscallReturnCode_INVALID_ARGUMENT ||
      UD_SYS_CreateProcessV1(argv[0], "", 0, invalid, 1, &child) ==
          SyscallReturnCode_OKAY) return 2;
  if (puts("Child stdout ready") == EOF ||
      fprintf(stderr, "Child stderr ready\n") < 0) return 3;
  (void) UD_SYS_PrintV1("Terminal probe: waiting for input");
  char line[80];
  if (argc == 2 && (!strcmp(argv[1], "--eof") || !strcmp(argv[1], "--close"))) {
    if (fgets(line, sizeof(line), stdin) || !feof(stdin) || ferror(stdin)) return 4;
    if (!strcmp(argv[1], "--close")) {
      (void) UD_SYS_PrintV1("Terminal probe: close PASS");
      return 0;
    }
    if (puts("Child EOF received") == EOF) return 5;
    (void) UD_SYS_PrintV1("Terminal probe: EOF PASS");
    return 0;
  }
  if (!fgets(line, sizeof(line), stdin) || strcmp(line, "hello child\n")) return 6;
  if (printf("Child received: %s", line) < 0) return 7;
  (void) UD_SYS_PrintV1("Terminal probe: streams PASS");
  return 73;
}
