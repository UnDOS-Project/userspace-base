#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 0xFF / 0xFFFFFFFF mean "unknown". */
typedef struct UndosSystemPowerStatus {
  uint8_t acLineStatus;        /* 0 offline, 1 online, 0xFF unknown */
  uint8_t batteryPresent;      /* number of batteries reporting a pack */
  uint8_t charging;            /* 1 if any battery is charging */
  uint8_t critical;            /* 1 if any battery is critical */
  uint8_t batteryLifePercent;  /* average over present batteries, 0xFF unknown */
  uint32_t batteryLifeMinutes; /* sum over discharging batteries, 0xFFFFFFFF unknown */
} UndosSystemPowerStatus;

/* Convenience call: opens \Device\AcPower and \Device\Battery<N> and combines
 * their BatteryQueryStatus results. Returns 0, or an errno value when no
 * power device exists (no APM). */
int GetSystemPowerStatus(UndosSystemPowerStatus *status);

#ifdef __cplusplus
}
#endif
