// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "f3d_tmem.h"
#include <cstddef>
#include <cstdint>
#include <list>
#include <optional>

// Texture names Fast3D would throw away when the game rewrites the memory a texture was imported from, kept by what
// they hold. Fast3D caches a texture by its RDRAM address and checks its bytes once per task (fast3d_tmem.cmake). The
// game's resource cache hands the same memory to one 3D model after another: Character Select on Random loads a new
// preview character every tick into memory the last one left, so every tick found each of those addresses holding new
// bytes, dropped the entry, freed its name and decoded and uploaded the new picture into a name again. Here the name
// and its picture stay, keyed by the texture's content (the cache key without its addresses, and the hash and length of
// its source bytes). When a picture comes back, at the same address or another one, its name is reused with no decode
// and no upload. Live entries are never in the pool, so a name has one owner. The oldest names leave first.
namespace N64c {

// The sampler state Fast3D records with a cache entry (TextureCacheValue cms, cmt, linear_filter): what the texture
// name was last set to, which travels with the name.
struct RecycledSampler {
    uint8_t cms = 0, cmt = 0;
    bool linear_filter = false;
};

struct RecycledTexture {
    uint32_t texture_id = 0;
    RecycledSampler sampler;
};

// The cache key of a texture without where it lies: its format, sizes, tile and TLUT content. Equal content keys with
// equal source hashes decode to the same picture.
template <class Key> Key TextureContentKey(Key key)
{
    key.texture_addr = nullptr;
    key.palette_addrs[0] = nullptr;
    key.palette_addrs[1] = nullptr;
    return key;
}

template <class Key> class TextureRecyclePool {
  public:
    // Up to 512 kept pictures: every preview character's textures on a character select screen.
    static constexpr size_t kDefaultCapacity = 512;

    explicit TextureRecyclePool(size_t capacity = kDefaultCapacity) : capacity_(capacity) {}

    // Keeps texture, holding the picture of content key with source hash and len. Returns the name of the oldest kept
    // picture when that leaves the pool to make room, for the caller to free.
    std::optional<uint32_t> Retire(const Key& key, TextureContentHash hash, size_t len, RecycledTexture texture)
    {
        if (capacity_ == 0)
            return texture.texture_id;
        entries_.push_back({key, hash, len, texture});
        if (entries_.size() <= capacity_)
            return std::nullopt;
        const uint32_t oldest = entries_.front().texture.texture_id;
        entries_.pop_front();
        return oldest;
    }

    // Takes the kept name holding exactly this picture, or nothing.
    std::optional<RecycledTexture> Take(const Key& key, TextureContentHash hash, size_t len)
    {
        for (auto it = entries_.end(); it != entries_.begin();) {
            --it;
            if (it->hash == hash && it->len == len && it->key == key) {
                const RecycledTexture texture = it->texture;
                entries_.erase(it);
                return texture;
            }
        }
        return std::nullopt;
    }

    // Empties the pool, handing every kept name to free_name.
    template <class Free> void Clear(Free&& free_name)
    {
        for (const auto& entry : entries_)
            free_name(entry.texture.texture_id);
        entries_.clear();
    }

    size_t Size() const { return entries_.size(); }

  private:
    struct Entry {
        Key key;
        TextureContentHash hash;
        size_t len;
        RecycledTexture texture;
    };
    std::list<Entry> entries_;
    size_t capacity_;
};

// Folds one texture a task drew into the running record of the textures it drew so far: its source hash when the
// cache tracks its bytes, else its address, with its format, size and TLUT. Two tasks that drew the same pictures in
// the same order have equal records whatever addresses their pictures came from.
template <class Key> uint64_t FoldTextureUse(uint64_t record, const Key& key, bool hashed, TextureContentHash hash)
{
    const auto fold = [&record](uint64_t word) { record = (record ^ word) * 0x100000001b3ull + 0x9e3779b97f4a7c15ull; };
    fold(hashed ? hash.lo ^ (hash.hi * 0x9e3779b97f4a7c15ull) : (uint64_t)(uintptr_t)key.texture_addr);
    fold(((uint64_t)key.fmt << 48) | ((uint64_t)key.siz << 40) | ((uint64_t)key.palette_index << 32) | key.size_bytes);
    fold(key.tlut_hash_lo ^ (key.tlut_hash_hi * 0x9e3779b97f4a7c15ull));
    return record;
}
} // namespace N64c
