#include <windows.h>
#include <undoscrt/string.h>

#include "private/backend.h"
#include "private/ui_internal.h"

#define XON 0x11
#define XOFF 0x13

/* Passed to the driver as they are. */
_Static_assert(sizeof(COMMTIMEOUTS) == 20, "COMMTIMEOUTS");

static BOOL invalid(void) {
  ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_PARAMETER);
  return FALSE;
}

static BOOL control(HANDLE file, uint32_t code, const void *input, uint32_t input_size,
                    void *output, uint32_t output_size) {
  uint32_t length = output_size;
  const uint32_t status = ui_backend_device_control((uint32_t)file, code, input, input_size,
                                                    output, &length);
  if (status != UI_STATUS_OK) {
    ui_core_failure(status, ui_core_error_from_status(status));
    return FALSE;
  }
  if (length == output_size) return TRUE;
  ui_core_failure(UI_STATUS_INVALID_SIZE, ERROR_GEN_FAILURE);
  return FALSE;
}

BOOL GetCommState(HANDLE file, LPDCB dcb) {
  UiSerialConfig config = {0};
  UiSerialStatus status = {0};
  if (!dcb) return invalid();
  if (!control(file, UI_SERIAL_GET_CONFIG, NULL, 0, &config, sizeof(config)) ||
      !control(file, UI_SERIAL_GET_STATUS, NULL, 0, &status, sizeof(status))) return FALSE;
  memset(dcb, 0, sizeof(*dcb));
  dcb->DCBlength = sizeof(*dcb);
  dcb->BaudRate = config.baud;
  dcb->fBinary = TRUE;
  dcb->fParity = config.parity != 0;
  dcb->fOutxCtsFlow = status.flow == UI_SERIAL_FLOW_RTS_CTS;
  dcb->fOutX = dcb->fInX = status.flow == UI_SERIAL_FLOW_XON_XOFF;
  dcb->fDtrControl = status.dtr ? DTR_CONTROL_ENABLE : DTR_CONTROL_DISABLE;
  dcb->fRtsControl = dcb->fOutxCtsFlow ? RTS_CONTROL_HANDSHAKE
                                       : status.rts ? RTS_CONTROL_ENABLE : RTS_CONTROL_DISABLE;
  dcb->XonLim = (WORD)(status.rx_capacity / 4);
  dcb->XoffLim = (WORD)(status.rx_capacity / 4);
  dcb->ByteSize = config.data_bits;
  dcb->Parity = config.parity;
  dcb->StopBits = config.stop_bits == 2 ? TWOSTOPBITS : ONESTOPBIT;
  dcb->XonChar = XON;
  dcb->XoffChar = XOFF;
  return TRUE;
}

BOOL SetCommState(HANDLE file, LPDCB dcb) {
  if (!dcb || dcb->DCBlength != sizeof(*dcb) || !dcb->fBinary) return invalid();
  const BOOL hardware = dcb->fRtsControl == RTS_CONTROL_HANDSHAKE;
  if (dcb->Parity > EVENPARITY || (dcb->StopBits != ONESTOPBIT && dcb->StopBits != TWOSTOPBITS) ||
      dcb->fOutxDsrFlow || dcb->fDsrSensitivity || dcb->fDtrControl > DTR_CONTROL_ENABLE ||
      dcb->fRtsControl == RTS_CONTROL_TOGGLE || dcb->fOutX != dcb->fInX ||
      (dcb->fOutxCtsFlow != 0) != hardware || (hardware && dcb->fInX) ||
      (dcb->fInX && (dcb->XonChar != XON || dcb->XoffChar != XOFF))) return invalid();
  const UiSerialConfig config = {.baud = dcb->BaudRate, .data_bits = dcb->ByteSize,
                                 .stop_bits = dcb->StopBits == TWOSTOPBITS ? 2 : 1,
                                 .parity = dcb->Parity};
  const uint32_t flow = hardware ? UI_SERIAL_FLOW_RTS_CTS
                                 : dcb->fInX ? UI_SERIAL_FLOW_XON_XOFF : UI_SERIAL_FLOW_NONE;
  const UiSerialLines lines = {.dtr = dcb->fDtrControl != DTR_CONTROL_DISABLE,
                               .rts = dcb->fRtsControl != RTS_CONTROL_DISABLE};
  /* Only the first call depends on the values, so a refusal changes nothing. */
  return control(file, UI_SERIAL_CONFIGURE, &config, sizeof(config), NULL, 0) &&
         control(file, UI_SERIAL_SET_FLOW, &flow, sizeof(flow), NULL, 0) &&
         control(file, UI_SERIAL_SET_LINES, &lines, sizeof(lines), NULL, 0);
}

BOOL GetCommTimeouts(HANDLE file, LPCOMMTIMEOUTS timeouts) {
  if (!timeouts) return invalid();
  return control(file, UI_SERIAL_GET_TIMEOUTS, NULL, 0, timeouts, sizeof(*timeouts));
}

BOOL SetCommTimeouts(HANDLE file, LPCOMMTIMEOUTS timeouts) {
  if (!timeouts) return invalid();
  return control(file, UI_SERIAL_SET_TIMEOUTS, timeouts, sizeof(*timeouts), NULL, 0);
}

BOOL EscapeCommFunction(HANDLE file, DWORD function) {
  if (function == SETBREAK || function == CLRBREAK) {
    const uint32_t on = function == SETBREAK;
    return control(file, UI_SERIAL_SET_BREAK, &on, sizeof(on), NULL, 0);
  }
  if (function < SETRTS || function > CLRDTR) {
    ui_core_failure(UI_STATUS_UNSUPPORTED, ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
  }
  UiSerialStatus status = {0};
  if (!control(file, UI_SERIAL_GET_STATUS, NULL, 0, &status, sizeof(status))) return FALSE;
  UiSerialLines lines = {.dtr = status.dtr, .rts = status.rts};
  if (function == SETRTS || function == CLRRTS) {
    if (status.flow == UI_SERIAL_FLOW_RTS_CTS) return invalid();
    lines.rts = function == SETRTS;
  } else lines.dtr = function == SETDTR;
  return control(file, UI_SERIAL_SET_LINES, &lines, sizeof(lines), NULL, 0);
}

BOOL SetCommBreak(HANDLE file) { return EscapeCommFunction(file, SETBREAK); }
BOOL ClearCommBreak(HANDLE file) { return EscapeCommFunction(file, CLRBREAK); }

BOOL GetCommModemStatus(HANDLE file, LPDWORD status) {
  UiSerialModem modem = {0};
  if (!status) return invalid();
  if (!control(file, UI_SERIAL_GET_MODEM, NULL, 0, &modem, sizeof(modem))) return FALSE;
  *status = (modem.cts ? MS_CTS_ON : 0u) | (modem.dsr ? MS_DSR_ON : 0u) |
            (modem.ri ? MS_RING_ON : 0u) | (modem.dcd ? MS_RLSD_ON : 0u);
  return TRUE;
}

BOOL PurgeComm(HANDLE file, DWORD flags) {
  if (!flags || (flags & ~(DWORD)(PURGE_TXABORT | PURGE_RXABORT | PURGE_TXCLEAR | PURGE_RXCLEAR)))
    return invalid();
  const UiSerialPurge purge = {.rx = (flags & PURGE_RXCLEAR) != 0,
                               .tx = (flags & (PURGE_TXCLEAR | PURGE_TXABORT)) != 0};
  return control(file, UI_SERIAL_PURGE, &purge, sizeof(purge), NULL, 0);
}

BOOL ClearCommError(HANDLE file, LPDWORD errors, LPCOMSTAT status) {
  UiSerialStatus state = {0};
  const uint32_t clear = ~0u;
  if (!control(file, UI_SERIAL_GET_STATUS, &clear, sizeof(clear), &state, sizeof(state))) return FALSE;
  /* SerialErrorFlags uses the CE_* bit order. */
  if (errors) *errors = state.errors;
  if (status) {
    memset(status, 0, sizeof(*status));
    status->fCtsHold = state.tx_held && state.flow == UI_SERIAL_FLOW_RTS_CTS;
    status->fXoffHold = state.tx_held && state.flow == UI_SERIAL_FLOW_XON_XOFF;
    status->cbInQue = state.rx_queued;
  }
  return TRUE;
}

BOOL SetupComm(HANDLE file, DWORD inputQueue, DWORD outputQueue) {
  (void)inputQueue;
  (void)outputQueue;
  UiSerialModem modem = {0};
  return control(file, UI_SERIAL_GET_MODEM, NULL, 0, &modem, sizeof(modem));
}
