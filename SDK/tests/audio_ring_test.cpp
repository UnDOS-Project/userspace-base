#include <catch2/catch_test_macros.hpp>
#include <undosaudio/ring.h>

#include <array>
#include <cstdint>
#include <vector>

namespace {

std::vector<uint8_t> Sequence(uint32_t bytes, uint8_t first) {
  std::vector<uint8_t> values(bytes);
  for (uint32_t i = 0; i < bytes; ++i) values[i] = static_cast<uint8_t>(first + i);
  return values;
}

}// namespace

TEST_CASE("Audio ring capacity is a clamped power of two", "[audio][ring]") {
  CHECK(AudioRingCapacityFor(4, 1024) == 4096);
  CHECK(AudioRingCapacityFor(4, 1025) == 8192);
  CHECK(AudioRingCapacityFor(2, 1) == AUDIO_MIN_RING_BYTES);
  CHECK(AudioRingCapacityFor(4, 0) == AUDIO_MIN_RING_BYTES);
  CHECK(AudioRingCapacityFor(4, 0xFFFFFFFFu) == AUDIO_MAX_RING_BYTES);
  CHECK(AudioRingCapacityFor(0, 1024) == 0);
  CHECK(AudioRingCapacityFor(3, 1024) == 0);
  CHECK(AudioRingIsPowerOfTwo(AudioRingCapacityFor(1, 3000)));
}

TEST_CASE("Audio ring free and used space", "[audio][ring]") {
  constexpr uint32_t capacity = 1024;
  CHECK(AudioRingUsed(capacity, 0, 0) == 0);
  CHECK(AudioRingFree(capacity, 0, 0) == capacity);
  CHECK(AudioRingUsed(capacity, 300, 100) == 200);
  CHECK(AudioRingFree(capacity, 300, 100) == capacity - 200);

  SECTION("a full ring has no free space") {
    CHECK(AudioRingIsConsistent(capacity, capacity, 0));
    CHECK(AudioRingFree(capacity, capacity, 0) == 0);
    CHECK(AudioRingUsed(capacity, capacity, 0) == capacity);
  }

  SECTION("free-running indices survive the 32-bit wrap") {
    const uint32_t read = 0xFFFFFF00u;
    const uint32_t write = read + 512;// wraps past zero
    CHECK(write < read);
    CHECK(AudioRingIsConsistent(capacity, write, read));
    CHECK(AudioRingUsed(capacity, write, read) == 512);
    CHECK(AudioRingFree(capacity, write, read) == 512);
  }
}

TEST_CASE("Audio ring rejects a corrupt write index", "[audio][ring]") {
  constexpr uint32_t capacity = 1024;
  // The producer is more than one capacity ahead.
  CHECK_FALSE(AudioRingIsConsistent(capacity, capacity + 4, 0));
  CHECK(AudioRingUsed(capacity, capacity + 4, 0) == 0);
  CHECK(AudioRingFree(capacity, capacity + 4, 0) == 0);
  // The producer is behind the consumer.
  CHECK_FALSE(AudioRingIsConsistent(capacity, 100, 200));
  CHECK(AudioRingUsed(capacity, 100, 200) == 0);
  CHECK(AudioRingFree(capacity, 100, 200) == 0);
}

TEST_CASE("Audio ring copies split at the wrap", "[audio][ring]") {
  constexpr uint32_t capacity = 1024;
  std::array<uint8_t, capacity> data{};
  const auto input = Sequence(200, 7);

  // Start 100 bytes before the end of the buffer, on a wrapped index.
  const uint32_t index = 3 * capacity + capacity - 100;
  AudioRingCopyIn(data.data(), capacity, index, input.data(), static_cast<uint32_t>(input.size()));
  for (uint32_t i = 0; i < 100; ++i) CHECK(data[capacity - 100 + i] == input[i]);
  for (uint32_t i = 0; i < 100; ++i) CHECK(data[i] == input[100 + i]);

  std::vector<uint8_t> output(input.size());
  AudioRingCopyOut(data.data(), capacity, index, output.data(), static_cast<uint32_t>(output.size()));
  CHECK(output == input);
}

TEST_CASE("Audio ring producer and consumer stream through many wraps", "[audio][ring]") {
  constexpr uint32_t capacity = 1024;
  std::array<uint8_t, capacity> data{};
  uint32_t writeIndex = 0xFFFFF000u;// near the 32-bit wrap
  uint32_t readIndex = writeIndex;
  uint8_t produced = 0;
  uint8_t consumed = 0;

  for (int round = 0; round < 64; ++round) {
    // The producer writes 300 bytes or what fits.
    uint32_t chunk = AudioRingFree(capacity, writeIndex, readIndex);
    if (chunk > 300) chunk = 300;
    const auto block = Sequence(chunk, produced);
    AudioRingCopyIn(data.data(), capacity, writeIndex, block.data(), chunk);
    writeIndex += chunk;
    produced = static_cast<uint8_t>(produced + chunk);
    REQUIRE(AudioRingIsConsistent(capacity, writeIndex, readIndex));

    // The consumer reads 256 bytes or what is queued.
    uint32_t take = AudioRingUsed(capacity, writeIndex, readIndex);
    if (take > 256) take = 256;
    std::vector<uint8_t> out(take);
    AudioRingCopyOut(data.data(), capacity, readIndex, out.data(), take);
    for (const auto value: out) {
      REQUIRE(value == consumed);
      consumed = static_cast<uint8_t>(consumed + 1);
    }
    readIndex += take;
  }
  CHECK(AudioRingUsed(capacity, writeIndex, readIndex) <= capacity);
}

TEST_CASE("Audio ring header initialization", "[audio][ring]") {
  AudioRingHeader header{};
  header.writeIndex = 5;
  header.underruns = 9;
  AudioRingInitialize(&header, 4, 4096);
  CHECK(header.magic == AUDIO_RING_MAGIC);
  CHECK(header.version == AUDIO_PROTOCOL_VERSION);
  CHECK(header.frameBytes == 4);
  CHECK(header.capacityBytes == 4096);
  CHECK(header.writeIndex == 0);
  CHECK(header.readIndex == 0);
  CHECK(header.state == AudioRingState_Stopped);
  CHECK(header.underruns == 0);
}
