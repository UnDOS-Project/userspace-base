#include <undosaudio/audio.h>
#include <undosaudio/ring.h>
#include <undoscrt/ipc.h>

#include <string.h>

/* AUDIOEN answers within one mix period; this only bounds a hung engine. */
#define AUDIO_CALL_TIMEOUT_MS 2000u

static int status_of(uint32_t status) {
  return (int)status;
}

static void prepare_request(UndosPortMessage *message, const void *payload, uint32_t size) {
  memset(message, 0, sizeof *message);
  message->header.type = PortMessageTypeV1_Request;
  message->header.payloadSize = size;
  memcpy(message->payload, payload, size);
}

static void close_handle(HANDLE handle) {
  (void)UD_SYS_CloseV1(handle);
}

static int call_control(const UndosAudioSession *session, uint32_t op, uint32_t value) {
  if (!session || !session->ring) return status_of(SyscallReturnCode_INVALID_ARGUMENT);
  const AudioControlRequest request = {op, session->id, value};
  UndosPortMessage message;
  UndosPortMessage reply;
  prepare_request(&message, &request, sizeof request);
  const int status = UndosCallPort(session->connection, &message, AUDIO_CALL_TIMEOUT_MS, &reply);
  if (status != SyscallReturnCode_OKAY) return status;
  return status_of(reply.header.status);
}

int UndosAudioConnect(HANDLE *connection, AudioFormat *deviceFormat) {
  if (!connection) return status_of(SyscallReturnCode_INVALID_ARGUMENT);
  *connection = 0;
  const AudioConnectRequest request = {AUDIO_PROTOCOL_VERSION};
  UndosPortMessage reply;
  HANDLE opened = 0;
  const int status = UndosConnectPort(AUDIO_PORT_NAME, &request, sizeof request,
                                      AUDIO_CALL_TIMEOUT_MS, &opened, &reply);
  if (status != SyscallReturnCode_OKAY) return status;
  /* A rejected request also returns OK; the reject status is in the header. */
  if (reply.header.status != SyscallReturnCode_OKAY) return status_of(reply.header.status);
  AudioConnectReply accepted;
  if (reply.header.payloadSize != sizeof accepted) {
    close_handle(opened);
    return status_of(SyscallReturnCode_INVALID_SIZE);
  }
  memcpy(&accepted, reply.payload, sizeof accepted);
  if (accepted.version != AUDIO_PROTOCOL_VERSION) {
    close_handle(opened);
    return status_of(SyscallReturnCode_UNSUPPORTED);
  }
  if (deviceFormat) *deviceFormat = accepted.deviceFormat;
  *connection = opened;
  return status_of(SyscallReturnCode_OKAY);
}

int UndosAudioDisconnect(HANDLE connection) {
  return status_of(UD_SYS_CloseV1(connection));
}

/* The ring that AUDIOEN shares must match its reply before the client
 * writes into it. */
static int validate_ring(const AudioCreateSessionReply *created, const void *base,
                         uint32_t mappedSize) {
  if (!AudioRingIsPowerOfTwo(created->capacityBytes) ||
      created->capacityBytes > AUDIO_MAX_RING_BYTES ||
      created->ringOffset < sizeof(AudioRingHeader) ||
      created->ringOffset > mappedSize ||
      created->capacityBytes > mappedSize - created->ringOffset ||
      created->frameBytes == 0 || created->capacityBytes % created->frameBytes) {
    return 0;
  }
  const AudioRingHeader *ring = (const AudioRingHeader *)base;
  return ring->magic == AUDIO_RING_MAGIC && ring->version == AUDIO_PROTOCOL_VERSION &&
         ring->frameBytes == created->frameBytes &&
         ring->capacityBytes == created->capacityBytes;
}

int UndosAudioCreateSession(HANDLE connection, const AudioFormat *format,
                            uint32_t bufferFrames, UndosAudioSession *session) {
  if (!format || !session) return status_of(SyscallReturnCode_INVALID_ARGUMENT);
  memset(session, 0, sizeof *session);
  const AudioCreateSessionRequest request = {
      AudioOp_CreateSession, AUDIO_PROTOCOL_VERSION, *format, bufferFrames};
  UndosPortMessage message;
  UndosPortMessage reply;
  prepare_request(&message, &request, sizeof request);
  int status = UndosCallPort(connection, &message, AUDIO_CALL_TIMEOUT_MS, &reply);
  if (status != SyscallReturnCode_OKAY) return status;

  const uint32_t handleCount = reply.header.handleCount;
  const HANDLE section = handleCount > 0 ? (HANDLE)reply.header.handles[0] : 0;
  const HANDLE spaceEvent = handleCount > 1 ? (HANDLE)reply.header.handles[1] : 0;
  AudioCreateSessionReply created;
  memset(&created, 0, sizeof created);
  if (reply.header.payloadSize == sizeof created) memcpy(&created, reply.payload, sizeof created);

  void *base = 0;
  uint32_t mappedSize = 0;
  status = status_of(reply.header.status);
  if (status == SyscallReturnCode_OKAY &&
      (handleCount != 2 || reply.header.payloadSize != sizeof created)) {
    status = status_of(SyscallReturnCode_INVALID_SIZE);
  }
  if (status == SyscallReturnCode_OKAY)
    status = UndosMapSection(section, UNDOS_READ_WRITE, &base, &mappedSize);
  if (status == SyscallReturnCode_OKAY && !validate_ring(&created, base, mappedSize))
    status = status_of(SyscallReturnCode_INVALID_ARGUMENT);

  if (status != SyscallReturnCode_OKAY) {
    if (base) (void)UndosUnmapSection(base);
    for (uint32_t i = 0; i < handleCount && i < 4; ++i)
      close_handle((HANDLE)reply.header.handles[i]);
    if (reply.header.status == SyscallReturnCode_OKAY) {
      /* AUDIOEN made the session; do not leave it behind. */
      const AudioControlRequest closeRequest = {AudioOp_CloseSession, created.sessionId, 0};
      prepare_request(&message, &closeRequest, sizeof closeRequest);
      (void)UndosCallPort(connection, &message, AUDIO_CALL_TIMEOUT_MS, &reply);
    }
    return status;
  }

  session->id = created.sessionId;
  session->connection = connection;
  session->section = section;
  session->spaceEvent = spaceEvent;
  session->ring = (AudioRingHeader *)base;
  session->data = (uint8_t *)base + created.ringOffset;
  session->capacityBytes = created.capacityBytes;
  session->frameBytes = created.frameBytes;
  return status_of(SyscallReturnCode_OKAY);
}

int UndosAudioWrite(UndosAudioSession *session, const void *pcm, uint32_t bytes,
                    uint32_t timeoutMs, uint32_t *written) {
  if (written) *written = 0;
  if (!session || !session->ring || (bytes && !pcm))
    return status_of(SyscallReturnCode_INVALID_ARGUMENT);
  if (bytes % session->frameBytes) return status_of(SyscallReturnCode_INVALID_SIZE);

  const uint8_t *source = (const uint8_t *)pcm;
  uint32_t done = 0;
  int status = status_of(SyscallReturnCode_OKAY);
  while (done < bytes) {
    if (session->ring->state == AudioRingState_Closed) {
      status = status_of(SyscallReturnCode_NOT_FOUND);
      break;
    }
    const uint32_t writeIndex = session->ring->writeIndex;
    const uint32_t readIndex = session->ring->readIndex;
    if (!AudioRingIsConsistent(session->capacityBytes, writeIndex, readIndex)) {
      status = status_of(SyscallReturnCode_INVALID_ARGUMENT);
      break;
    }
    uint32_t chunk = AudioRingFree(session->capacityBytes, writeIndex, readIndex);
    if (chunk > bytes - done) chunk = bytes - done;
    chunk -= chunk % session->frameBytes;
    if (chunk == 0) {
      status = UndosWaitForObject(session->spaceEvent, timeoutMs);
      if (status != SyscallReturnCode_OKAY) break;
      continue;
    }
    AudioRingCopyIn(session->data, session->capacityBytes, writeIndex, source + done, chunk);
    AUDIO_RING_BARRIER();
    session->ring->writeIndex = writeIndex + chunk;
    done += chunk;
  }
  if (written) *written = done;
  return status;
}

uint32_t UndosAudioQueuedBytes(const UndosAudioSession *session) {
  if (!session || !session->ring) return 0;
  return AudioRingUsed(session->capacityBytes, session->ring->writeIndex,
                       session->ring->readIndex);
}

int UndosAudioStart(UndosAudioSession *session) {
  return call_control(session, AudioOp_Start, 0);
}

int UndosAudioStop(UndosAudioSession *session) {
  return call_control(session, AudioOp_Stop, 0);
}

int UndosAudioSetVolume(UndosAudioSession *session, uint16_t volume) {
  return call_control(session, AudioOp_SetVolume, volume);
}

int UndosAudioCloseSession(UndosAudioSession *session) {
  if (!session || !session->ring) return status_of(SyscallReturnCode_INVALID_ARGUMENT);
  const int status = call_control(session, AudioOp_CloseSession, 0);
  (void)UndosUnmapSection(session->ring);
  close_handle(session->section);
  close_handle(session->spaceEvent);
  memset(session, 0, sizeof *session);
  return status;
}
