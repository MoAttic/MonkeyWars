// SPDX-License-Identifier: GPL-3.0-or-later
// A running hash of what a world range asked of the renderer, so a range that asks the same thing twice can be told
// from one that does not. FNV-1a over the bytes of every value mixed in, in order.
#pragma once
#include <cstddef>
#include <cstdint>

namespace N64c {
inline constexpr uint64_t kF3dHashSeed = 1469598103934665603ull;

inline uint64_t F3dHashBytes(const void* data, size_t bytes, uint64_t hash)
{
    const auto* p = static_cast<const unsigned char*>(data);
    for (size_t i = 0; i < bytes; ++i) {
        hash ^= p[i];
        hash *= 1099511628211ull;
    }
    return hash;
}

class F3dRangeHash {
  public:
    void Reset() { value = kF3dHashSeed; }
    template <class T> void Mix(const T& v) { value = F3dHashBytes(&v, sizeof v, value); }
    void MixBytes(const void* data, size_t bytes) { value = F3dHashBytes(data, bytes, value); }
    uint64_t Value() const { return value; }

  private:
    uint64_t value = kF3dHashSeed;
};
} // namespace N64c
