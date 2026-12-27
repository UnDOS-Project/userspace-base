#pragma once

/* UnDOS::Audio: client library for AUDIOEN.ELF shared-mode sessions.
 * Functions return SyscallReturnCode values (0 = OK). See Docs/Audio.md.
 *
 * Handles are kernel HANDLE values (uintptr_t). This header does not
 * include the generated syscall headers, so C11 callers can use it. */

#include <stdint.h>

#include "protocol.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct UndosAudioSession {
  uint32_t id;
  uintptr_t connection;
  uintptr_t section;
  uintptr_t spaceEvent;
  AudioRingHeader *ring;
  uint8_t *data;
  uint32_t capacityBytes;
  uint32_t frameBytes;
} UndosAudioSession;

/* Connects to \Ports\Audio. NOT_FOUND when AUDIOEN does not run. The
 * optional deviceFormat receives the format AUDIOEN mixes into. */
int UndosAudioConnect(uintptr_t *connection, AudioFormat *deviceFormat);
/* Closes a connection; AUDIOEN ends all sessions that it still owns. */
int UndosAudioDisconnect(uintptr_t connection);

/* Creates a stopped session and maps its ring read-write. */
int UndosAudioCreateSession(uintptr_t connection, const AudioFormat *format,
                            uint32_t bufferFrames, UndosAudioSession *session);
/* Copies whole frames into the ring. Waits on the space event while the
 * ring is full, up to timeoutMs for each wait. *written receives the bytes
 * copied, also when the result is TIMEOUT. */
int UndosAudioWrite(UndosAudioSession *session, const void *pcm, uint32_t bytes,
                    uint32_t timeoutMs, uint32_t *written);
/* Bytes queued in the ring that AUDIOEN has not read yet. */
uint32_t UndosAudioQueuedBytes(const UndosAudioSession *session);
int UndosAudioStart(UndosAudioSession *session);
int UndosAudioStop(UndosAudioSession *session);
/* 0 = silent, 65535 = unity gain. */
int UndosAudioSetVolume(UndosAudioSession *session, uint16_t volume);
/* Ends the session in AUDIOEN, unmaps the ring and closes its handles.
 * The connection stays open. */
int UndosAudioCloseSession(UndosAudioSession *session);

#ifdef __cplusplus
}
#endif
