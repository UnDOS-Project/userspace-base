#pragma once

/* Wire protocol between UnDOS::Audio clients and AUDIOEN.ELF (\Ports\Audio).
 * Shared by both sides; plain C, no syscall dependency. See Docs/Audio.md.
 *
 * Connection: ConnectPort(AUDIO_PORT_NAME) with an AudioConnectRequest.
 * AUDIOEN accepts with an AudioConnectReply or rejects with
 * INVALID_ARGUMENT (wrong version) in the reply header status.
 *
 * Requests (CallPort): the payload starts with a uint32_t AudioOp. The
 * reply header status is the result (0 = OK).
 *   AudioOp_CreateSession: AudioCreateSessionRequest -> AudioCreateSessionReply,
 *     handles[0] = ring section (Read|Write), handles[1] = space event (Read).
 *   AudioOp_Start/Stop/CloseSession: AudioControlRequest -> no payload.
 *   AudioOp_SetVolume: AudioControlRequest (value = 0..65535) -> no payload.
 * Status codes are SyscallReturnCode values. A full session table returns
 * OUT_OF_MEMORY (the ABI has no resource-limit code). */

#include <stdint.h>

#define AUDIO_PORT_NAME "Audio"

enum { AUDIO_PROTOCOL_VERSION = 1 };

/* Named limits, enforced by AUDIOEN. */
enum {
  AUDIO_MAX_SESSIONS = 8,
  AUDIO_MAX_RING_BYTES = 65536,
  AUDIO_MIN_RING_BYTES = 1024,
  AUDIO_MIN_RATE = 5000,
  AUDIO_MAX_RATE = 48000,
};

enum AudioOp {
  AudioOp_CreateSession = 1,
  AudioOp_Start = 2,
  AudioOp_Stop = 3,
  AudioOp_SetVolume = 4,
  AudioOp_CloseSession = 5,
};

/* Interleaved little-endian PCM. 8-bit samples are unsigned, 16-bit signed. */
typedef struct AudioFormat {
  uint16_t channels; /* 1 or 2 */
  uint16_t bits;     /* 8 or 16 */
  uint32_t sampleRate;
} AudioFormat;

typedef struct AudioConnectRequest {
  uint32_t version;
} AudioConnectRequest;

typedef struct AudioConnectReply {
  uint32_t version;
  AudioFormat deviceFormat; /* the format AUDIOEN mixes into */
  uint32_t maxSessions;
} AudioConnectReply;

typedef struct AudioCreateSessionRequest {
  uint32_t op; /* AudioOp_CreateSession */
  uint32_t version;
  AudioFormat format;
  uint32_t bufferFrames; /* requested ring size; AUDIOEN rounds it */
} AudioCreateSessionRequest;

typedef struct AudioCreateSessionReply {
  uint32_t sessionId;
  uint32_t ringOffset;    /* byte offset of the ring data in the section */
  uint32_t capacityBytes; /* power of two */
  uint32_t frameBytes;
} AudioCreateSessionReply;

typedef struct AudioControlRequest {
  uint32_t op;
  uint32_t sessionId;
  uint32_t value;
} AudioControlRequest;

#define AUDIO_RING_MAGIC 0x52445541u /* "AUDR" */
#define AUDIO_RING_DATA_OFFSET 64u

enum AudioRingState {
  AudioRingState_Stopped = 0,
  AudioRingState_Started = 1,
  AudioRingState_Closed = 2,
};

/* Start of the ring section. The client writes only writeIndex. AUDIOEN
 * writes only readIndex, state and underruns. Indices are free-running byte
 * counters; the data offset is index & (capacityBytes - 1). */
typedef struct AudioRingHeader {
  uint32_t magic;
  uint32_t version;
  uint32_t frameBytes;
  uint32_t capacityBytes;
  volatile uint32_t writeIndex;
  volatile uint32_t readIndex;
  volatile uint32_t state;
  volatile uint32_t underruns;
} AudioRingHeader;

#if defined(__cplusplus)
static_assert(sizeof(AudioRingHeader) <= AUDIO_RING_DATA_OFFSET, "ring header size");
static_assert(sizeof(AudioCreateSessionRequest) == 20, "request layout");
#else
_Static_assert(sizeof(AudioRingHeader) <= AUDIO_RING_DATA_OFFSET, "ring header size");
_Static_assert(sizeof(AudioCreateSessionRequest) == 20, "request layout");
#endif
