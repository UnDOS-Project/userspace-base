#include <stdint.h>
#include <undoscrt/stdio.h>
#include <undos/syscalls.h>

static uint32_t read_result;
static uint32_t read_count;
static uint32_t reads;

uint32_t UD_SYS_ReadV1(HANDLE handle, uint8_t *data, uint32_t *length) {
  (void)handle;
  ++reads;
  *length = read_count;
  *data = 'A';
  return read_result;
}

uint32_t UD_SYS_WriteV1(HANDLE handle, const uint8_t *data, uint32_t length, uint32_t *written) {
  (void)handle;
  (void)data;
  *written = length;
  return SyscallReturnCode_OKAY;
}

int main(void) {
  HANDLE handle;
  const uint32_t handles[] = {0, 7, 8};
  if (crt_initialize_stdio(handles, 1) != -1 ||
      crt_get_std_handle(StdHandleSelector_Stdin, &handle) || handle != 0 ||
      crt_get_std_handle(StdHandleSelector_Stdout, &handle) != -1) return 1;
  if (crt_initialize_stdio(handles, 3) ||
      crt_get_std_handle(StdHandleSelector_Stderr, &handle) || handle != 8) return 2;
  read_result = SyscallReturnCode_OKAY;
  read_count = 1;
  if (crt_getchar() != 'A') return 3;
  read_count = 0;
  if (crt_getchar() != -1 || reads != 2) return 4;
  return 0;
}
