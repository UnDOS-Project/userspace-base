#pragma once

/* Single-producer/single-consumer ring rules shared by UnDOS::Audio and
 * AUDIOEN.ELF. HAL-free and syscall-free so hosted tests can include it.
 *
 * Indices are free-running uint32_t byte counters; capacity is a power of
 * two, so unsigned wrap keeps (write - read) correct. One CPU and x86 TSO:
 * a compiler barrier orders the data copy and the index store. SMP memory
 * ordering is un-verified. */

#include <stdint.h>
#include <string.h>

#include "protocol.h"

#define AUDIO_RING_BARRIER() __asm__ __volatile__("" ::: "memory")

#ifdef __cplusplus
extern "C" {
#endif

static inline int AudioRingIsPowerOfTwo(uint32_t value) {
  return value != 0 && (value & (value - 1)) == 0;
}

/* Ring capacity for a request: bufferFrames * frameBytes rounded up to a
 * power of two and clamped to [AUDIO_MIN_RING_BYTES, AUDIO_MAX_RING_BYTES].
 * Returns 0 for an invalid frame size. */
static inline uint32_t AudioRingCapacityFor(uint32_t frameBytes, uint32_t bufferFrames) {
  if (frameBytes == 0 || !AudioRingIsPowerOfTwo(frameBytes) || frameBytes > AUDIO_MIN_RING_BYTES)
    return 0;
  uint64_t wanted = (uint64_t)frameBytes * bufferFrames;
  if (wanted > AUDIO_MAX_RING_BYTES) wanted = AUDIO_MAX_RING_BYTES;
  uint32_t capacity = AUDIO_MIN_RING_BYTES;
  while (capacity < wanted) capacity <<= 1;
  return capacity;
}

/* A ring is consistent when the producer is at most one capacity ahead.
 * AUDIOEN resets a session whose client breaks this rule. */
static inline int AudioRingIsConsistent(uint32_t capacity, uint32_t writeIndex, uint32_t readIndex) {
  return (uint32_t)(writeIndex - readIndex) <= capacity;
}

/* Bytes the consumer can read; 0 for an inconsistent ring. */
static inline uint32_t AudioRingUsed(uint32_t capacity, uint32_t writeIndex, uint32_t readIndex) {
  const uint32_t used = writeIndex - readIndex;
  return used <= capacity ? used : 0;
}

/* Bytes the producer can write; 0 for an inconsistent ring. */
static inline uint32_t AudioRingFree(uint32_t capacity, uint32_t writeIndex, uint32_t readIndex) {
  const uint32_t used = writeIndex - readIndex;
  return used <= capacity ? capacity - used : 0;
}

/* Copies bytes into the ring at index, split at the wrap. The caller checks
 * free space first and publishes index + bytes after a barrier. */
static inline void AudioRingCopyIn(uint8_t *data, uint32_t capacity, uint32_t index,
                                   const void *source, uint32_t bytes) {
  const uint32_t offset = index & (capacity - 1);
  const uint32_t first = bytes < capacity - offset ? bytes : capacity - offset;
  memcpy(data + offset, source, first);
  if (bytes > first) memcpy(data, (const uint8_t *)source + first, bytes - first);
}

/* Copies bytes out of the ring at index, split at the wrap. */
static inline void AudioRingCopyOut(const uint8_t *data, uint32_t capacity, uint32_t index,
                                    void *destination, uint32_t bytes) {
  const uint32_t offset = index & (capacity - 1);
  const uint32_t first = bytes < capacity - offset ? bytes : capacity - offset;
  memcpy(destination, data + offset, first);
  if (bytes > first) memcpy((uint8_t *)destination + first, data, bytes - first);
}

/* Fills the header of a new ring. AUDIOEN calls it before it shares the
 * section. */
static inline void AudioRingInitialize(AudioRingHeader *header, uint32_t frameBytes,
                                       uint32_t capacity) {
  header->magic = AUDIO_RING_MAGIC;
  header->version = AUDIO_PROTOCOL_VERSION;
  header->frameBytes = frameBytes;
  header->capacityBytes = capacity;
  header->writeIndex = 0;
  header->readIndex = 0;
  header->state = AudioRingState_Stopped;
  header->underruns = 0;
}

#ifdef __cplusplus
}
#endif
