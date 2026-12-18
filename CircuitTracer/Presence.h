#pragma once
#include <stdint.h>
#include <stddef.h>

namespace tracer {
constexpr uint32_t kExpiryMs = 525;
constexpr uint32_t kHeartbeatMinMs = 150;
constexpr uint32_t kHeartbeatMaxMs = 150;
static_assert(3 * kHeartbeatMaxMs < kExpiryMs, "Allow two missed heartbeats");
constexpr size_t kPacketSize = 10;
constexpr uint8_t kTag[] = {'C', 'T', 'R', 1};
constexpr uint64_t kIdMask = 0xffffffffffffULL;

inline void encode(uint64_t id, uint8_t (&out)[kPacketSize]) {
  for (size_t i = 0; i < 4; ++i) out[i] = kTag[i];
  for (size_t i = 0; i < 6; ++i) out[4+i] = static_cast<uint8_t>(id >> (8*i));
}

inline uint64_t decode(const uint8_t* data, size_t len) {
  if (!data || len != kPacketSize) return 0;
  for (size_t i = 0; i < 4; ++i) if (data[i] != kTag[i]) return 0;
  uint64_t id = 0;
  for (size_t i = 0; i < 6; ++i) id |= uint64_t{data[4+i]} << (8*i);
  return id;
}

class Presence {
 public:
  void observe(uint64_t remote, uint64_t local, uint32_t now) {
    if (!remote || remote == local) return;
    Entry* slot = nullptr;
    for (auto& entry : entries_) {
      if (remote == entry.id) { entry.last = now; return; }
      if (!slot && !isFresh(entry, now)) slot = &entry;
    }
    if (slot) { slot->id = remote; slot->last = now; }
  }
  size_t peers(uint32_t now) {
    size_t n = 0;
    for (auto& entry : entries_) {
      if (isFresh(entry, now)) ++n;
      else entry.id = 0;
    }
    return n;
  }
 private:
  struct Entry {
    uint64_t id = 0;
    uint32_t last = 0;
  };
  static bool isFresh(const Entry& e, uint32_t now) {
    return e.id != 0 && (now - e.last) < kExpiryMs;
  }
  Entry entries_[12]{};
};
}  // namespace tracer
