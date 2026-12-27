#include <undoscrt/ipc.h>

static int invalid_argument(void) {
  return (int)SyscallReturnCode_INVALID_ARGUMENT;
}

static int invalid_size(void) {
  return (int)SyscallReturnCode_INVALID_SIZE;
}

static int validate_payload(const void *payload, uint32_t size) {
  if (size > UNDOS_PORT_PAYLOAD_SIZE) return invalid_size();
  if (size != 0 && !payload) return invalid_argument();
  return (int)SyscallReturnCode_OKAY;
}

static int validate_message(const UndosPortMessage *message) {
  if (!message) return invalid_argument();
  return validate_payload(message->payload, message->header.payloadSize);
}

static int copy_received_message(uint32_t status, uint32_t payloadSize,
                                 const UndosPortMessage *received,
                                 UndosPortMessage *message) {
  if (status != SyscallReturnCode_OKAY) return (int)status;
  if (payloadSize > UNDOS_PORT_PAYLOAD_SIZE ||
      received->header.payloadSize != payloadSize) {
    return invalid_size();
  }
  *message = *received;
  return (int)SyscallReturnCode_OKAY;
}

int UndosCreateEvent(int manualReset, int initialState, HANDLE *out) {
  if (!out) return invalid_argument();
  *out = 0;
  HANDLE handle = 0;
  enum EventFlags flags = (enum EventFlags)0;
  if (manualReset) flags = (enum EventFlags)(flags | EventFlags_ManualReset);
  if (initialState) flags = (enum EventFlags)(flags | EventFlags_InitialState);
  const uint32_t status = UD_SYS_CreateEventV1(flags, &handle);
  if (status == SyscallReturnCode_OKAY) *out = handle;
  return (int)status;
}

int UndosSetEvent(HANDLE handle) {
  return (int)UD_SYS_SetEventV1(handle);
}

int UndosResetEvent(HANDLE handle) {
  return (int)UD_SYS_ResetEventV1(handle);
}

int UndosWaitForObject(HANDLE handle, uint32_t timeoutMs) {
  return (int)UD_SYS_WaitForObjectV1(handle, timeoutMs);
}

int UndosCreateSection(const char *name, uint32_t size, uint32_t access, HANDLE *out) {
  if (!out) return invalid_argument();
  *out = 0;
  HANDLE handle = 0;
  const uint32_t status = UD_SYS_CreateSectionV1(
      name, size, (enum HandleAccess)access, &handle);
  if (status == SyscallReturnCode_OKAY) *out = handle;
  return (int)status;
}

int UndosOpenSection(const char *name, uint32_t access, HANDLE *out) {
  if (!name || !out) return invalid_argument();
  *out = 0;
  HANDLE handle = 0;
  const uint32_t status = UD_SYS_OpenSectionV1(
      name, (enum HandleAccess)access, &handle);
  if (status == SyscallReturnCode_OKAY) *out = handle;
  return (int)status;
}

int UndosMapSection(HANDLE handle, uint32_t protect, void **base, uint32_t *size) {
  if (!base || !size) return invalid_argument();
  *base = 0;
  *size = 0;
  uintptr_t address = 0;
  uint32_t mappedSize = 0;
  const uint32_t status = UD_SYS_MapSectionV1(
      handle, (enum MemoryProtectFlags)protect, &address, &mappedSize);
  if (status == SyscallReturnCode_OKAY) {
    *base = (void *)address;
    *size = mappedSize;
  }
  return (int)status;
}

int UndosUnmapSection(void *base) {
  if (!base) return invalid_argument();
  return (int)UD_SYS_UnmapSectionV1((uintptr_t)base);
}

int UndosCreatePort(const char *name, HANDLE *out) {
  if (!name || !out) return invalid_argument();
  *out = 0;
  HANDLE handle = 0;
  const uint32_t status = UD_SYS_CreatePortV1(name, &handle);
  if (status == SyscallReturnCode_OKAY) *out = handle;
  return (int)status;
}

int UndosConnectPort(const char *name, const void *payload, uint32_t size,
                     uint32_t timeoutMs, HANDLE *connection, UndosPortMessage *reply) {
  const int payloadStatus = validate_payload(payload, size);
  if (payloadStatus != SyscallReturnCode_OKAY) return payloadStatus;
  if (!name || !connection || !reply) return invalid_argument();
  *connection = 0;
  *reply = (UndosPortMessage){0};
  UndosPortMessage received = {0};
  uint32_t receivedSize = sizeof received.payload;
  const uint32_t status = UD_SYS_ConnectPortV1(
      name, size ? (const uint8_t *)payload : 0, size, timeoutMs,
      &received.header, received.payload, &receivedSize);
  const int result = copy_received_message(status, receivedSize, &received, reply);
  if (result == SyscallReturnCode_OKAY) {
    *connection = (HANDLE)reply->header.connectionHandle;
  }
  return result;
}

int UndosAcceptPortConnection(HANDLE port, uint32_t requestId,
                              const UndosPortMessage *reply, HANDLE *connection) {
  const int messageStatus = validate_message(reply);
  if (messageStatus != SyscallReturnCode_OKAY) return messageStatus;
  if (!connection) return invalid_argument();
  *connection = 0;
  HANDLE acceptedConnection = 0;
  const uint32_t status = UD_SYS_AcceptPortConnectionV1(
      port, requestId, &reply->header,
      reply->header.payloadSize ? reply->payload : 0, reply->header.payloadSize,
      &acceptedConnection);
  if (status == SyscallReturnCode_OKAY) *connection = acceptedConnection;
  return (int)status;
}

int UndosRejectPortConnection(HANDLE port, uint32_t requestId, uint32_t status,
                              const void *payload, uint32_t size) {
  const int payloadStatus = validate_payload(payload, size);
  if (payloadStatus != SyscallReturnCode_OKAY) return payloadStatus;
  return (int)UD_SYS_RejectPortConnectionV1(
      port, requestId, status, size ? (const uint8_t *)payload : 0, size);
}

int UndosSendPortMessage(HANDLE connection, const UndosPortMessage *message) {
  const int messageStatus = validate_message(message);
  if (messageStatus != SyscallReturnCode_OKAY) return messageStatus;
  return (int)UD_SYS_SendPortMessageV1(
      connection, &message->header,
      message->header.payloadSize ? message->payload : 0, message->header.payloadSize);
}

int UndosReceivePortMessage(HANDLE portOrConnection, uint32_t timeoutMs,
                            UndosPortMessage *message) {
  if (!message) return invalid_argument();
  *message = (UndosPortMessage){0};
  UndosPortMessage received = {0};
  uint32_t receivedSize = sizeof received.payload;
  const uint32_t status = UD_SYS_ReceivePortMessageV1(
      portOrConnection, timeoutMs, &received.header, received.payload, &receivedSize);
  return copy_received_message(status, receivedSize, &received, message);
}

int UndosCallPort(HANDLE connection, const UndosPortMessage *request,
                  uint32_t timeoutMs, UndosPortMessage *reply) {
  const int messageStatus = validate_message(request);
  if (messageStatus != SyscallReturnCode_OKAY) return messageStatus;
  if (!reply) return invalid_argument();
  *reply = (UndosPortMessage){0};
  UndosPortMessage received = {0};
  uint32_t receivedSize = sizeof received.payload;
  const uint32_t status = UD_SYS_CallPortV1(
      connection, &request->header,
      request->header.payloadSize ? request->payload : 0, request->header.payloadSize,
      timeoutMs, &received.header, received.payload, &receivedSize);
  return copy_received_message(status, receivedSize, &received, reply);
}

int UndosReplyPort(HANDLE connection, uint32_t messageId,
                   const UndosPortMessage *reply) {
  const int messageStatus = validate_message(reply);
  if (messageStatus != SyscallReturnCode_OKAY) return messageStatus;
  return (int)UD_SYS_ReplyPortV1(
      connection, messageId, &reply->header,
      reply->header.payloadSize ? reply->payload : 0, reply->header.payloadSize);
}