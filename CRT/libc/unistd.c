#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <termios.h>
#include <userspace.h>
#include "backend.h"

int fsync(int fd) {
  if (fd < 0) { errno = EBADF; return -1; }
  const int error = undos_libc_sync((HANDLE)fd);
  if (error) { errno = error; return -1; }
  return 0;
}

void sync(void) {
  const int error = undos_libc_sync_all();
  if (error) errno = error;
}

speed_t cfgetispeed(const struct termios *termios) {
  return termios ? termios->c_ispeed : B0;
}

speed_t cfgetospeed(const struct termios *termios) {
  return termios ? termios->c_ospeed : B0;
}

int cfsetispeed(struct termios *termios, speed_t speed) {
  if (!termios || speed > B115200) { errno = EINVAL; return -1; }
  termios->c_ispeed = speed;
  return 0;
}

int cfsetospeed(struct termios *termios, speed_t speed) {
  if (!termios || speed > B115200) { errno = EINVAL; return -1; }
  termios->c_ospeed = speed;
  return 0;
}

int tcgetattr(int fd, struct termios *termios) {
  if (fd < 0 || !termios) { errno = EINVAL; return -1; }
  memset(termios, 0, sizeof(*termios));
  uint16_t rows = 0, cols = 0;
  if (UD_SYS_GetConfigV1(
          (HANDLE)fd, &termios->c_iflag, &termios->c_oflag,
          &termios->c_cflag, &termios->c_lflag, &termios->c_ispeed,
          &termios->c_ospeed, &rows, &cols,
          &termios->c_cc[VEOF], &termios->c_cc[VEOL],
          &termios->c_cc[VERASE], &termios->c_cc[VKILL],
          &termios->c_cc[VINTR], &termios->c_cc[VQUIT],
          &termios->c_cc[VSTART], &termios->c_cc[VSTOP],
          &termios->c_cc[VMIN], &termios->c_cc[VTIME]) !=
      SyscallReturnCode_OKAY) {
    errno = EIO;
    return -1;
  }
  return 0;
}

int tcsetattr(int fd, int optionalActions, const struct termios *termios) {
  if (fd < 0 || !termios ||
      optionalActions < TCSANOW || optionalActions > TCSAFLUSH) {
    errno = EINVAL;
    return -1;
  }
  struct termios current;
  uint16_t rows = 25, cols = 80;
  if (tcgetattr(fd, &current)) return -1;
  struct {
    uint32_t i, o, c, l, is, os;
    uint16_t rows, cols;
    uint8_t eof, eol, erase, kill, intr, quit, start, stop, min, time;
  } ignored = {0};
  if (UD_SYS_GetConfigV1(
          (HANDLE)fd, &ignored.i, &ignored.o, &ignored.c, &ignored.l,
          &ignored.is, &ignored.os, &rows, &cols, &ignored.eof,
          &ignored.eol, &ignored.erase, &ignored.kill, &ignored.intr,
          &ignored.quit, &ignored.start, &ignored.stop, &ignored.min,
          &ignored.time) != SyscallReturnCode_OKAY) {
    errno = EIO;
    return -1;
  }
  if (UD_SYS_SetConfigV1(
          (HANDLE)fd, (enum TtySetAction)optionalActions,
          termios->c_iflag, termios->c_oflag, termios->c_cflag,
          termios->c_lflag, termios->c_ispeed, termios->c_ospeed, rows, cols,
          termios->c_cc[VEOF], termios->c_cc[VEOL], termios->c_cc[VERASE],
          termios->c_cc[VKILL], termios->c_cc[VINTR], termios->c_cc[VQUIT],
          termios->c_cc[VSTART], termios->c_cc[VSTOP], termios->c_cc[VMIN],
          termios->c_cc[VTIME]) != SyscallReturnCode_OKAY) {
    errno = EIO;
    return -1;
  }
  return 0;
}

void cfmakeraw(struct termios *termios) {
  if (!termios) return;
  termios->c_iflag = 0;
  termios->c_oflag = 0;
  termios->c_cflag &= ~(CSIZE | CSTOPB | PARENB);
  termios->c_cflag |= CS8 | CREAD;
  termios->c_lflag = 0;
  termios->c_cc[VMIN] = 1;
  termios->c_cc[VTIME] = 0;
}

int isatty(int fd) {
  struct termios termios;
  const int result = tcgetattr(fd, &termios);
  if (result) errno = ENOTTY;
  return result == 0;
}

int tcdrain(int fd) {
  struct termios termios;
  return tcgetattr(fd, &termios) ? -1 : tcsetattr(fd, TCSANOW, &termios);
}

int tcflush(int fd, int queueSelector) {
  if (queueSelector < TCIFLUSH || queueSelector > TCIOFLUSH) {
    errno = EINVAL;
    return -1;
  }
  struct termios termios;
  return tcgetattr(fd, &termios) ? -1 :
         tcsetattr(fd, TCSAFLUSH, &termios);
}
