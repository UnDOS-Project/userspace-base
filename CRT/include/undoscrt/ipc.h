#pragma once

#include <stdint.h>
#include <userspace.h>

#define UNDOS_PORT_PAYLOAD_SIZE 256u

#define UNDOS_HANDLE_READ ((uint32_t)HandleAccess_Read)
#define UNDOS_HANDLE_WRITE ((uint32_t)HandleAccess_Write)
#define UNDOS_HANDLE_EXECUTE ((uint32_t)HandleAccess_Execute)
#define UNDOS_HANDLE_DUPLICATE ((uint32_t)HandleAccess_Duplicate)
#define UNDOS_HANDLE_CLOSE ((uint32_t)HandleAccess_Close)

#define UNDOS_READ_ONLY ((uint32_t)MemoryProtectFlags_Read)
#define UNDOS_READ_WRITE ((uint32_t)(MemoryProtectFlags_Read | MemoryProtectFlags_Write))

#ifdef __cplusplus
extern "C" {
#endif

typedef struct PortMessageHeaderV1 PortMessageHeaderV1;

typedef struct UndosPortMessage {
  PortMessageHeaderV1 header;
  uint8_t payload[UNDOS_PORT_PAYLOAD_SIZE];
} UndosPortMessage;

int UndosCreateEvent(int manualReset, int initialState, HANDLE *out);
int UndosSetEvent(HANDLE handle);
int UndosResetEvent(HANDLE handle);
int UndosWaitForObject(HANDLE handle, uint32_t timeoutMs);

int UndosCreateSection(const char *name, uint32_t size, uint32_t access, HANDLE *out);
int UndosOpenSection(const char *name, uint32_t access, HANDLE *out);
int UndosMapSection(HANDLE handle, uint32_t protect, void **base, uint32_t *size);
int UndosUnmapSection(void *base);

int UndosCreatePort(const char *name, HANDLE *out);
int UndosConnectPort(const char *name, const void *payload, uint32_t size,
                     uint32_t timeoutMs, HANDLE *connection, UndosPortMessage *reply);
int UndosAcceptPortConnection(HANDLE port, uint32_t requestId,
                              const UndosPortMessage *reply, HANDLE *connection);
int UndosRejectPortConnection(HANDLE port, uint32_t requestId, uint32_t status,
                              const void *payload, uint32_t size);
int UndosSendPortMessage(HANDLE connection, const UndosPortMessage *message);
int UndosReceivePortMessage(HANDLE portOrConnection, uint32_t timeoutMs,
                            UndosPortMessage *message);
int UndosCallPort(HANDLE connection, const UndosPortMessage *request,
                  uint32_t timeoutMs, UndosPortMessage *reply);
int UndosReplyPort(HANDLE connection, uint32_t messageId,
                   const UndosPortMessage *reply);

#ifdef __cplusplus
}
#endif