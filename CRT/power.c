#include <undoscrt/power.h>
#include <errno.h>
#include <userspace.h>

/* Bits of IDL BatteryStatusFlags. */
enum {
  kAcOnline = 1u << 0,
  kCharging = 1u << 1,
  kDischarging = 1u << 2,
  kCritical = 1u << 3,
  kNoBattery = 1u << 5,
};

static int query(const char *path, struct IoctlBatteryStatus *out) {
  HANDLE handle = 0;
  if (UD_SYS_OpenV1(path, FileOpenMode_Read, &handle) != SyscallReturnCode_OKAY) return ENOENT;
  uint32_t length = sizeof *out;
  const uint32_t rc = UD_SYS_ControlV1(handle, IoControlCode_BatteryQueryStatus, NULL, 0, (uint8_t *)out, &length);
  UD_SYS_CloseV1(handle);
  return (rc == SyscallReturnCode_OKAY && length >= sizeof *out) ? 0 : EIO;
}

int GetSystemPowerStatus(UndosSystemPowerStatus *status) {
  if (!status) return EINVAL;
  status->acLineStatus = 0xFF;
  status->batteryPresent = 0;
  status->charging = 0;
  status->critical = 0;
  status->batteryLifePercent = 0xFF;
  status->batteryLifeMinutes = 0xFFFFFFFFu;

  struct IoctlBatteryStatus s;
  int found = 0;
  if (query("\\Device\\AcPower", &s) == 0) {
    status->acLineStatus = (s.flags & kAcOnline) ? 1 : 0;
    found = 1;
  }

  char path[] = "\\Device\\Battery0";
  uint32_t percentSum = 0, percentCount = 0, minutes = 0;
  int minutesKnown = 0;
  for (char i = 0; i < 8; ++i) {
    path[sizeof path - 2] = (char)('0' + i);
    if (query(path, &s) != 0) break;
    found = 1;
    if (s.flags & kNoBattery) continue;
    ++status->batteryPresent;
    if (s.flags & kCharging) status->charging = 1;
    if (s.flags & kCritical) status->critical = 1;
    if (s.percent <= 100) {
      percentSum += s.percent;
      ++percentCount;
    }
    if ((s.flags & kDischarging) && s.minutesRemaining != 0xFFFFFFFFu) {
      minutes += s.minutesRemaining;
      minutesKnown = 1;
    }
  }
  if (percentCount) status->batteryLifePercent = (uint8_t)(percentSum / percentCount);
  if (minutesKnown) status->batteryLifeMinutes = minutes;
  return found ? 0 : ENOENT;
}
