#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef uint32_t tcflag_t;
typedef uint32_t speed_t;
typedef uint8_t cc_t;

#define BRKINT 0x0002u
#define ICRNL  0x0100u
#define IGNBRK 0x0001u
#define IGNCR  0x0080u
#define IGNPAR 0x0004u
#define INLCR  0x0040u
#define INPCK  0x0010u
#define ISTRIP 0x0020u
#define IXANY  0x0800u
#define IXOFF  0x1000u
#define IXON   0x0400u
#define PARMRK 0x0008u

#define OPOST 0x0001u
#define ONLCR 0x0004u

#define CS5     0x0000u
#define CS6     0x0010u
#define CS7     0x0020u
#define CS8     0x0030u
#define CSIZE   0x0030u
#define CSTOPB  0x0040u
#define CREAD   0x0080u
#define PARENB  0x0100u
#define PARODD  0x0200u

#define ISIG    0x0001u
#define ICANON  0x0002u
#define ECHO    0x0008u
#define ECHOE   0x0010u
#define ECHOK   0x0020u
#define ECHONL  0x0040u
#define ECHOCTL 0x0200u
#define IEXTEN  0x8000u

#define B0       0u
#define B50      1u
#define B75      2u
#define B110     3u
#define B134     4u
#define B150     5u
#define B200     6u
#define B300     7u
#define B600     8u
#define B1200    9u
#define B1800   10u
#define B2400   11u
#define B4800   12u
#define B9600   13u
#define B19200  14u
#define B38400  15u
#define B57600  16u
#define B115200 17u

#define VEOF   0
#define VEOL   1
#define VERASE 2
#define VKILL  3
#define VINTR  4
#define VQUIT  5
#define VSTART 6
#define VSTOP  7
#define VMIN   8
#define VTIME  9
#define NCCS   10

#define TCSANOW   0
#define TCSADRAIN 1
#define TCSAFLUSH 2

#define TCIFLUSH  0
#define TCOFLUSH  1
#define TCIOFLUSH 2

struct termios {
  tcflag_t c_iflag;
  tcflag_t c_oflag;
  tcflag_t c_cflag;
  tcflag_t c_lflag;
  cc_t c_line;
  cc_t c_cc[NCCS];
  speed_t c_ispeed;
  speed_t c_ospeed;
};

speed_t cfgetispeed(const struct termios *termios);
speed_t cfgetospeed(const struct termios *termios);
int cfsetispeed(struct termios *termios, speed_t speed);
int cfsetospeed(struct termios *termios, speed_t speed);
int tcgetattr(int fd, struct termios *termios);
int tcsetattr(int fd, int optionalActions, const struct termios *termios);
void cfmakeraw(struct termios *termios);
int isatty(int fd);
int tcdrain(int fd);
int tcflush(int fd, int queueSelector);

#ifdef __cplusplus
}
#endif
