// SPDX-License-Identifier: GPL-3.0-or-later
// The texture recycle pool (fast3d/f3d_texture_recycle.h) and the per task texture use record, driven the way the
// patched Fast3D texture cache drives them on Character Select's Random preview: pictures leave their address when
// the game reloads the memory and come back at the same address or another one.
#include "../fast3d/f3d_texture_recycle.h"
#include <cstdint>
#include <cstdio>
#include <vector>

namespace {
int failures = 0;
void check(bool ok, const char* what)
{
    if (!ok) {
        std::printf("FAIL %s\n", what);
        failures++;
    }
}

// The fields of Fast3D's TextureCacheKey (interpreter.h plus fast3d_tmem.cmake) the pool and the record read.
struct Key {
    const uint8_t* texture_addr = nullptr;
    const uint8_t* palette_addrs[2] = {nullptr, nullptr};
    uint8_t fmt = 0, siz = 2, palette_index = 0;
    uint32_t size_bytes = 128;
    uint64_t tlut_hash_lo = 0, tlut_hash_hi = 0;
    bool operator==(const Key&) const = default;
};

N64c::TextureContentHash hash_of(const std::vector<uint8_t>& bytes)
{
    return N64c::HashTextureBytes(bytes.data(), bytes.size());
}
} // namespace

int main()
{
    std::vector<uint8_t> ram(0x1000, 0);
    const std::vector<uint8_t> green(128, 0x11), blue(128, 0x22);
    Key at_a, at_b;
    at_a.texture_addr = ram.data() + 0x100;
    at_b.texture_addr = ram.data() + 0x800;

    // A picture retired at one address is taken back by its content at another.
    {
        N64c::TextureRecyclePool<Key> pool;
        check(!pool.Retire(N64c::TextureContentKey(at_a), hash_of(green), 128, {7, {2, 2, true}}),
              "retiring into a pool with room frees nothing");
        check(!pool.Take(N64c::TextureContentKey(at_b), hash_of(blue), 128), "a picture never kept is not taken");
        const auto kept = pool.Take(N64c::TextureContentKey(at_b), hash_of(green), 128);
        check(kept && kept->texture_id == 7, "the kept name comes back for the same picture at another address");
        check(kept && kept->sampler.cms == 2 && kept->sampler.cmt == 2 && kept->sampler.linear_filter,
              "the kept name brings the sampler state it was last set to");
        check(pool.Size() == 0 && !pool.Take(N64c::TextureContentKey(at_b), hash_of(green), 128),
              "a taken name leaves the pool, so a name has one owner");
    }
    // Format, size, TLUT and length are part of the picture.
    {
        N64c::TextureRecyclePool<Key> pool;
        pool.Retire(N64c::TextureContentKey(at_a), hash_of(green), 128, {3, {}});
        Key other_tlut = at_a;
        other_tlut.tlut_hash_lo = 99;
        Key other_size = at_a;
        other_size.size_bytes = 64;
        check(!pool.Take(N64c::TextureContentKey(other_tlut), hash_of(green), 128), "another TLUT is another picture");
        check(!pool.Take(N64c::TextureContentKey(other_size), hash_of(green), 128), "another size is another picture");
        check(!pool.Take(N64c::TextureContentKey(at_a), hash_of(green), 64), "another source length is another picture");
        check(pool.Take(N64c::TextureContentKey(at_a), hash_of(green), 128).has_value(), "the same picture is taken");
    }
    // The pool keeps the newest pictures and hands back the oldest name to free when full.
    {
        N64c::TextureRecyclePool<Key> pool(2);
        const std::vector<uint8_t> red(128, 0x33);
        pool.Retire(N64c::TextureContentKey(at_a), hash_of(green), 128, {1, {}});
        pool.Retire(N64c::TextureContentKey(at_a), hash_of(blue), 128, {2, {}});
        const auto freed = pool.Retire(N64c::TextureContentKey(at_a), hash_of(red), 128, {3, {}});
        check(freed && *freed == 1, "a full pool frees its oldest name");
        check(!pool.Take(N64c::TextureContentKey(at_a), hash_of(green), 128), "the freed picture is gone");
        std::vector<uint32_t> cleared;
        pool.Clear([&](uint32_t id) { cleared.push_back(id); });
        check(cleared.size() == 2 && pool.Size() == 0, "clearing hands every kept name back");
        N64c::TextureRecyclePool<Key> none(0);
        const auto at_once = none.Retire(N64c::TextureContentKey(at_a), hash_of(green), 128, {9, {}});
        check(at_once && *at_once == 9, "a pool with no room frees the name at once");
    }
    // Random on Character Select: 17 characters of 20 textures each load, one character a tick, into the memory the
    // last one left. Uploads happen only the first time a picture is seen.
    {
        constexpr int kCharacters = 17, kTextures = 20, kSlots = 1, kTicks = 600;
        N64c::TextureRecyclePool<Key> pool;
        std::vector<N64c::TextureContentHash> slot_content(kSlots * kTextures);
        std::vector<bool> slot_filled(kSlots * kTextures, false);
        uint32_t next_name = 1, uploads = 0, first_sight = 0;
        std::vector<bool> seen(kCharacters * kTextures, false);
        std::vector<uint32_t> slot_name(kSlots * kTextures, 0);
        uint32_t rng = 12345;
        for (int tick = 0; tick < kTicks; ++tick) {
            rng = rng * 1103515245u + 12345u;
            const int character = (int)((rng >> 16) % kCharacters);
            const int slot = tick % kSlots;
            for (int t = 0; t < kTextures; ++t) {
                const int s = slot * kTextures + t;
                std::vector<uint8_t> bytes(128, (uint8_t)(character * kTextures + t));
                bytes[0] = (uint8_t)character;
                const auto h = hash_of(bytes);
                Key key;
                key.texture_addr = ram.data() + s * 128;
                if (slot_filled[s] && slot_content[s] == h)
                    continue;
                if (!seen[character * kTextures + t]) {
                    seen[character * kTextures + t] = true;
                    ++first_sight;
                }
                if (slot_filled[s])
                    pool.Retire(N64c::TextureContentKey(key), slot_content[s], 128, {slot_name[s], {}});
                if (const auto kept = pool.Take(N64c::TextureContentKey(key), h, 128)) {
                    slot_name[s] = kept->texture_id;
                } else {
                    slot_name[s] = next_name++;
                    ++uploads;
                }
                slot_content[s] = h;
                slot_filled[s] = true;
            }
        }
        std::printf("texture_recycle: Random churn %d ticks: uploads=%u first sightings=%u\n", kTicks, uploads,
                    first_sight);
        check(uploads == first_sight, "Random preview churn uploads each picture once, the first time it is seen");
    }
    // The use record follows content and order, not addresses.
    {
        const auto record = [&](const Key& first, const Key& second) {
            uint64_t r = 0;
            r = N64c::FoldTextureUse(r, first, true, hash_of(green));
            r = N64c::FoldTextureUse(r, second, true, hash_of(blue));
            return r;
        };
        check(record(at_a, at_b) == record(at_b, at_a), "the same pictures from other addresses make the same record");
        Key tlut = at_b;
        tlut.tlut_hash_hi = 5;
        check(record(at_a, at_b) != record(at_a, tlut), "a TLUT change changes the record");
        uint64_t swapped = 0;
        swapped = N64c::FoldTextureUse(swapped, at_a, true, hash_of(blue));
        swapped = N64c::FoldTextureUse(swapped, at_b, true, hash_of(green));
        check(record(at_a, at_b) != swapped, "the record follows the order of the draws");
        check(N64c::FoldTextureUse(0, at_a, false, {}) != N64c::FoldTextureUse(0, at_b, false, {}),
              "an untracked texture is recorded by its address");
    }
    std::printf("texture_recycle: %s\n", failures ? "FAILED" : "ok");
    return failures ? 1 : 0;
}
