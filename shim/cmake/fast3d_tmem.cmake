# SPDX-License-Identifier: GPL-3.0-or-later
# TMEM reads Fast3D's texture import gets wrong (fast3d/f3d_tmem.h), patched into the pinned interpreter by
# fast3d_patch (fast3d.cmake), each anchor once in the pinned source.
fast3d_header_patch(fast_interpreter_header [=[    bool operator==(const TextureCacheKey&) const noexcept = default;]=] [=[    uint32_t source_pitch = 0;
    uint32_t tile_line = 0;
    uint32_t loaded_line = 0;
    uint32_t loaded_bytes = 0;
    uint32_t tile_width = 0;
    uint32_t tile_height = 0;
    uint8_t clamp_axes = 0;
    bool ia_tlut = false;
    uint16_t tlut_bytes_len = 0;
    uint64_t tlut_hash_lo = 0;
    uint64_t tlut_hash_hi = 0;

    bool operator==(const TextureCacheKey&) const noexcept = default;]=])

# Once-per-task content hash validation on referenced texture cache entries, replacing full-cache memcmp per task.
fast3d_header_patch(fast_interpreter_header [=[    std::list<struct TextureCacheMapIter>::iterator lru_location;
};]=] [=[    std::list<struct TextureCacheMapIter>::iterator lru_location;
    uint64_t n64c_validated_task = 0;
    uint64_t n64c_hash_lo = 0;
    uint64_t n64c_hash_hi = 0;
    size_t n64c_source_len = 0;
    bool n64c_has_hash = false;
};]=])
# Pictures whose memory the game rewrote keep their texture names by content (fast3d/f3d_texture_recycle.h), and each
# task records the content of the textures it draws in order (mN64cTexUseRecord, read by the menu cover).
fast3d_header_patch(fast_interpreter_header "#include \"fast/lus_gbi.h\""
    "#include \"fast/lus_gbi.h\"\n#include \"${fast3d_dir}/f3d_texture_recycle.h\"")
fast3d_header_patch(fast_interpreter_header [=[    GfxTextureCache mTextureCache{};]=] [=[    GfxTextureCache mTextureCache{};
    uint64_t mN64cTexTaskSerial = 0;
    uint64_t mN64cTexEpoch = 0;
    uint64_t mN64cTexUseRecord = 0;
    N64c::TextureRecyclePool<TextureCacheKey> mN64cTexPool{};
    const uint8_t* mN64cTexMemLo = nullptr;
    const uint8_t* mN64cTexMemHi = nullptr;]=])
fast3d_patch([=[    TextureCacheNode** n = &mRenderingState.mTextures[i];

    if (it != mTextureCache.map.end()) {
        mRapi->SelectTexture(i, it->second.texture_id);
        *n = &*it;
        mTextureCache.lru.splice(mTextureCache.lru.end(), mTextureCache.lru,
                                 it->second.lru_location); // move to back
        return true;
    }]=] [=[    TextureCacheNode** n = &mRenderingState.mTextures[i];

    if (it != mTextureCache.map.end() && mN64cTexTaskSerial != 0 &&
        it->second.n64c_validated_task != mN64cTexTaskSerial) {
        size_t src_len = 0;
        const bool tracked = N64c::TextureSourceInBounds(
            it->first.texture_addr, mN64cTexMemLo, mN64cTexMemHi, it->first.size_bytes,
            it->first.loaded_bytes, it->first.loaded_line, it->first.source_pitch, src_len);
        bool valid = true;
        N64c::TextureContentHash hash{};
        if (tracked) {
            hash = N64c::HashTextureBytes(it->first.texture_addr, src_len);
            valid = it->second.n64c_has_hash && it->second.n64c_source_len == src_len &&
                    it->second.n64c_hash_lo == hash.lo && it->second.n64c_hash_hi == hash.hi;
        } else if (it->second.n64c_has_hash) {
            valid = false;
        }
        if (valid) {
            it->second.n64c_validated_task = mN64cTexTaskSerial;
        } else {
            for (int j = 0; j < SHADER_MAX_TEXTURES; j++) {
                if (mRenderingState.mTextures[j] == &*it)
                    mRenderingState.mTextures[j] = nullptr;
            }
            // The game rewrote this texture's memory: the entry takes the name already holding the new picture
            // when one is kept, and the old picture keeps its name in the pool.
            const auto content = N64c::TextureContentKey(it->first);
            const auto kept = tracked ? mN64cTexPool.Take(content, hash, src_len) : std::nullopt;
            const N64c::RecycledTexture old{it->second.texture_id,
                                            {it->second.cms, it->second.cmt, it->second.linear_filter}};
            const auto spare = it->second.n64c_has_hash
                                   ? mN64cTexPool.Retire(content, {it->second.n64c_hash_lo, it->second.n64c_hash_hi},
                                                         it->second.n64c_source_len, old)
                                   : std::optional<uint32_t>(old.texture_id);
            if (spare)
                mTextureCache.free_texture_ids.push_back(*spare);
            ++mN64cTexEpoch;
            if (kept) {
                it->second.texture_id = kept->texture_id;
                it->second.cms = kept->sampler.cms;
                it->second.cmt = kept->sampler.cmt;
                it->second.linear_filter = kept->sampler.linear_filter;
                it->second.n64c_hash_lo = hash.lo;
                it->second.n64c_hash_hi = hash.hi;
                it->second.n64c_source_len = src_len;
                it->second.n64c_has_hash = true;
                it->second.n64c_validated_task = mN64cTexTaskSerial;
            } else {
                mTextureCache.lru.erase(it->second.lru_location);
                mTextureCache.map.erase(it);
                it = mTextureCache.map.end();
            }
        }
    }

    if (it != mTextureCache.map.end()) {
        mN64cTexUseRecord = N64c::FoldTextureUse(mN64cTexUseRecord, it->first, it->second.n64c_has_hash,
                                                 {it->second.n64c_hash_lo, it->second.n64c_hash_hi});
        // The draw under way goes out only when this slot selects another GL texture. A tile set again to the texture
        // it holds draws on in the same batch.
        if (mN64cSelectedTexture[i] != it->second.texture_id) {
            if (N64c::g_opcode_timing && i == 0 && mBufVboLen > 0)
                N64c::CountTextureSwitch(it->second.texture_id, it->second.n64c_has_hash, it->second.n64c_hash_lo,
                                         it->second.n64c_hash_hi);
            N64c::g_flush_cause = N64c::FlushTextureImport;
            Flush();
            mRapi->SelectTexture(i, it->second.texture_id);
            mN64cSelectedTexture[i] = it->second.texture_id;
        }
        *n = &*it;
        mTextureCache.lru.splice(mTextureCache.lru.end(), mTextureCache.lru,
                                 it->second.lru_location); // move to back
        return true;
    }]=])
fast3d_patch([=[    it = mTextureCache.map.insert(std::make_pair(key, TextureCacheValue())).first;
    TextureCacheNode* node = &*it;
    node->second.texture_id = texture_id;
    node->second.lru_location = mTextureCache.lru.insert(mTextureCache.lru.end(), { it });]=] [=[    it = mTextureCache.map.insert(std::make_pair(key, TextureCacheValue())).first;
    TextureCacheNode* node = &*it;
    node->second.texture_id = texture_id;
    node->second.lru_location = mTextureCache.lru.insert(mTextureCache.lru.end(), { it });
    bool n64c_kept = false;
    if (mN64cTexTaskSerial != 0) {
        size_t src_len = 0;
        if (N64c::TextureSourceInBounds(key.texture_addr, mN64cTexMemLo, mN64cTexMemHi, key.size_bytes,
                                        key.loaded_bytes, key.loaded_line, key.source_pitch, src_len)) {
            const auto hash = N64c::HashTextureBytes(key.texture_addr, src_len);
            node->second.n64c_hash_lo = hash.lo;
            node->second.n64c_hash_hi = hash.hi;
            node->second.n64c_source_len = src_len;
            node->second.n64c_has_hash = true;
            ++mN64cTexEpoch;
            // A picture seen before (another preview model's texture back in memory) draws from its kept name with
            // no decode and no upload. The sampler state below is set on that name as on a new one.
            if (const auto kept = mN64cTexPool.Take(N64c::TextureContentKey(key), hash, src_len)) {
                mTextureCache.free_texture_ids.push_back(texture_id);
                texture_id = kept->texture_id;
                node->second.texture_id = texture_id;
                n64c_kept = true;
            }
        }
        node->second.n64c_validated_task = mN64cTexTaskSerial;
    }
    mN64cTexUseRecord = N64c::FoldTextureUse(mN64cTexUseRecord, key, node->second.n64c_has_hash,
                                             {node->second.n64c_hash_lo, node->second.n64c_hash_hi});]=])
fast3d_patch([=[    mRapi->SetSamplerParameters(i, false, 0, 0);
    *n = node;
    return false;
}]=] [=[    mRapi->SetSamplerParameters(i, false, 0, 0);
    *n = node;
    return n64c_kept;
}]=])
fast3d_patch([=[void Interpreter::TextureCacheClear() {
]=] [=[void Interpreter::TextureCacheClear() {
    mN64cTexPool.Clear([this](uint32_t id) { mTextureCache.free_texture_ids.push_back(id); });
]=])

# A line 0 tile imports its one row, under a cache key of that row's bytes, instead of an entry with no upload.
fast3d_patch([=[    if (TextureCacheLookup(i, key)) {
        return;
    }

    // Guard against zero-sized textures that would cause divide-by-zero
    // or GPU API errors in UploadTexture.
    if (mRdp->texture_tile[tile].line_size_bytes == 0 || mRdp->loaded_texture[tmemIdex].size_bytes == 0 ||
        origAddr == nullptr) {
        return;
    }
]=] [=[    const uint32_t n64c_row =
        N64c::RowRepeatBytes(mRdp->texture_tile[tile].line_size_bytes, siz, mRdp->texture_tile[tile].uls,
                             mRdp->texture_tile[tile].lrs, mRdp->loaded_texture[tmemIdex].size_bytes);
    const auto& draw_tile = mRdp->texture_tile[tile];
    const auto& load = mRdp->loaded_texture[tmemIdex];
    const auto extent = N64c::TileExtent(draw_tile);
    key.source_pitch = load.full_image_line_size_bytes;
    key.tile_line = draw_tile.line_size_bytes;
    key.loaded_line = load.line_size_bytes;
    key.loaded_bytes = load.size_bytes;
    key.tile_width = extent.width;
    key.tile_height = extent.height;
    key.clamp_axes = (draw_tile.cms & G_TX_CLAMP) | ((draw_tile.cmt & G_TX_CLAMP) << 1) |
                     ((mRdp->n64c_mip_levels != 0) << 2);
    if (fmt == G_IM_FMT_CI && siz <= G_IM_SIZ_8b) {
        key.ia_tlut = (mRdp->other_mode_h & (3U << G_MDSFT_TEXTLUT)) == G_TT_IA16;
        if (siz == G_IM_SIZ_4b) {
            const auto* half = mRdp->palettes[paletteIndex / 8];
            if (!half) return;
            const auto* entries = half + (paletteIndex % 8) * 32;
            const auto th = N64c::HashTextureBytes(entries, 32);
            key.tlut_bytes_len = 32;
            key.tlut_hash_lo = th.lo;
            key.tlut_hash_hi = th.hi;
        } else {
            if (!mRdp->palettes[0] || !mRdp->palettes[1]) return;
            uint8_t tlut_buf[512];
            std::memcpy(tlut_buf, mRdp->palettes[0], 256);
            std::memcpy(tlut_buf + 256, mRdp->palettes[1], 256);
            const auto th = N64c::HashTextureBytes(tlut_buf, sizeof tlut_buf);
            key.tlut_bytes_len = 512;
            key.tlut_hash_lo = th.lo;
            key.tlut_hash_hi = th.hi;
        }
    }
    if (n64c_row != 0) {
        key.size_bytes = n64c_row;
        key.palette_index = N64c::RowRepeatPaletteKey(key.palette_index);
    }
    // Guard against zero-sized textures that would cause divide-by-zero
    // or GPU API errors in UploadTexture.
    if ((mRdp->texture_tile[tile].line_size_bytes == 0 && n64c_row == 0) ||
        load.size_bytes == 0 || origAddr == nullptr) {
        return;
    }
    if (TextureCacheLookup(i, key)) {
        return;
    }
    N64c::RowRepeatLoad n64c_row_load(mRdp->loaded_texture[tmemIdex], n64c_row);
]=])

# A TLUT load and a change of TLUT interpretation can affect an already selected texture.
fast3d_patch([=[    SUPPORT_CHECK(mRdp->texture_to_load.siz == G_IM_SIZ_16b);

    uint16_t tmem = mRdp->texture_tile[tile].tmem;]=] [=[    SUPPORT_CHECK(mRdp->texture_to_load.siz == G_IM_SIZ_16b);
    mRdp->textures_changed[0] = mRdp->textures_changed[1] = true;

    uint16_t tmem = mRdp->texture_tile[tile].tmem;]=])
fast3d_patch([=[    mRdp->other_mode_h = (uint32_t)(om >> 32);]=] [=[    GfxDpSetOtherMode((uint32_t)(om >> 32), (uint32_t)om);]=])
fast3d_patch([=[void Interpreter::GfxDpSetOtherMode(uint32_t h, uint32_t l) {
    mRdp->other_mode_h = h;]=] [=[void Interpreter::GfxDpSetOtherMode(uint32_t h, uint32_t l) {
    if ((mRdp->other_mode_h ^ h) & (3U << G_MDSFT_TEXTLUT))
        mRdp->textures_changed[0] = mRdp->textures_changed[1] = true;
    mRdp->other_mode_h = h;]=])
# Preserve the source stride when a padded RGBA upload crops its output width.
fast3d_patch([=[    uint32_t widthBytes = GetEffectiveLineSize(line_size_bytes, fullImageLineSizeBytes, sizeBytes,
                                               mRdp->texture_tile[tile].line_size_bytes);
    uint32_t width = widthBytes / 2;
    uint32_t height = widthBytes > 0 ? sizeBytes / widthBytes : 0;

    // Clamp to the rendered region only when the loaded buffer is ~1.33x of it (mipmap
    // pyramid signature). Window-scrolling tiles have loaded ≈ rendered or loaded >> rendered;
    // skip both. CLAMP wrap mode always opts in.
    uint32_t tile_w = (uint32_t)((mRdp->texture_tile[tile].lrs - mRdp->texture_tile[tile].uls + 4) / 4);
    uint32_t tile_h = (uint32_t)((mRdp->texture_tile[tile].lrt - mRdp->texture_tile[tile].ult + 4) / 4);
    uint32_t loadedPixels = width * height;
    uint32_t renderedPixels = tile_w * tile_h;
    bool pyramidLike =
        renderedPixels > 0 && loadedPixels > renderedPixels && loadedPixels * 8 < renderedPixels * 13; // < 1.625x
    bool clampS = (mRdp->texture_tile[tile].cms & G_TX_CLAMP) != 0;
    bool clampT = (mRdp->texture_tile[tile].cmt & G_TX_CLAMP) != 0;
    if ((pyramidLike || clampS) && tile_w > 0 && tile_w < width) {
        width = tile_w;
    }
    if ((pyramidLike || clampT) && tile_h > 0 && tile_h < height) {
        height = tile_h;
    }

    // A single line of pixels should not equal the entire image (height == 1 non-withstanding)
    if (fullImageLineSizeBytes == sizeBytes) {
        fullImageLineSizeBytes = width * 2;
    }]=] [=[    uint32_t widthBytes = GetEffectiveLineSize(line_size_bytes, fullImageLineSizeBytes, sizeBytes,
                                               mRdp->texture_tile[tile].line_size_bytes);
    uint32_t width = widthBytes / 2;
    uint32_t height = widthBytes > 0 ? sizeBytes / widthBytes : 0;
    const auto extent = N64c::CropTexture({width, height}, N64c::TileExtent(mRdp->texture_tile[tile]),
                                          mRdp->texture_tile[tile].cms & G_TX_CLAMP,
                                          mRdp->texture_tile[tile].cmt & G_TX_CLAMP, mRdp->n64c_mip_levels);
    width = extent.width;
    height = extent.height;
    fullImageLineSizeBytes = N64c::TextureSourcePitch(fullImageLineSizeBytes, sizeBytes, widthBytes);]=])
fast3d_patch([=[    uint32_t widthBytes = GetEffectiveLineSize(line_size_bytes, full_image_line_size_bytes, size_bytes,
                                               mRdp->texture_tile[tile].line_size_bytes * 2);
    uint32_t width = widthBytes / 4;
    uint32_t height = widthBytes > 0 ? size_bytes / widthBytes : 0;

    // Clamp to the rendered region only when the loaded buffer is ~1.33x of it (mipmap
    // pyramid signature). Window-scrolling tiles have loaded ≈ rendered or loaded >> rendered;
    // skip both. CLAMP wrap mode always opts in.
    uint32_t tile_w = (uint32_t)((mRdp->texture_tile[tile].lrs - mRdp->texture_tile[tile].uls + 4) / 4);
    uint32_t tile_h = (uint32_t)((mRdp->texture_tile[tile].lrt - mRdp->texture_tile[tile].ult + 4) / 4);
    uint32_t loadedPixels = width * height;
    uint32_t renderedPixels = tile_w * tile_h;
    bool pyramidLike = renderedPixels > 0 && loadedPixels > renderedPixels && loadedPixels * 8 < renderedPixels * 13;
    bool clampS = (mRdp->texture_tile[tile].cms & G_TX_CLAMP) != 0;
    bool clampT = (mRdp->texture_tile[tile].cmt & G_TX_CLAMP) != 0;
    if ((pyramidLike || clampS) && tile_w > 0 && tile_w < width) {
        width = tile_w;
    }
    if ((pyramidLike || clampT) && tile_h > 0 && tile_h < height) {
        height = tile_h;
    }

    if (full_image_line_size_bytes == size_bytes) {
        full_image_line_size_bytes = width * 4;
    }]=] [=[    uint32_t widthBytes = GetEffectiveLineSize(line_size_bytes, full_image_line_size_bytes, size_bytes,
                                               mRdp->texture_tile[tile].line_size_bytes * 2);
    uint32_t width = widthBytes / 4;
    uint32_t height = widthBytes > 0 ? size_bytes / widthBytes : 0;
    const auto extent = N64c::CropTexture({width, height}, N64c::TileExtent(mRdp->texture_tile[tile]),
                                          mRdp->texture_tile[tile].cms & G_TX_CLAMP,
                                          mRdp->texture_tile[tile].cmt & G_TX_CLAMP, mRdp->n64c_mip_levels);
    width = extent.width;
    height = extent.height;
    full_image_line_size_bytes = N64c::TextureSourcePitch(full_image_line_size_bytes, size_bytes, widthBytes);]=])

# Decode the IA4, IA8, IA16, I4, I8, CI4 and CI8 windows directly into the tightly packed upload, cropping to the
# base tile on mip pyramids or clamped axes while preserving the pre-crop source pitch.
fast3d_patch([=[    uint32_t widthBytes = GetEffectiveLineSize(lineSizeBytes, fullImageLineSizeBytes, sizeBytes,
                                               mRdp->texture_tile[tile].line_size_bytes);
    uint32_t width = widthBytes * 2;
    uint32_t height = widthBytes > 0 ? sizeBytes / widthBytes : 0;

    if (fullImageLineSizeBytes == sizeBytes) {
        fullImageLineSizeBytes = widthBytes;
    }

    uint32_t i = 0;
    for (uint32_t y = 0; y < height; y++) {
        for (uint32_t x = 0; x < width; x++) {
            uint32_t srcPixelIdx = y * (fullImageLineSizeBytes * 2) + x;
            uint8_t byte = addr[srcPixelIdx / 2];
            uint8_t part = (byte >> (4 - (srcPixelIdx % 2) * 4)) & 0xf;
            uint8_t intensity = part >> 1;
            uint8_t alpha = part & 1;
            mTexUploadBuffer[4 * i + 0] = SCALE_3_8(intensity);
            mTexUploadBuffer[4 * i + 1] = SCALE_3_8(intensity);
            mTexUploadBuffer[4 * i + 2] = SCALE_3_8(intensity);
            mTexUploadBuffer[4 * i + 3] = alpha ? 255 : 0;
            i++;
        }
    }
]=] [=[    const uint32_t widthBytes = GetEffectiveLineSize(lineSizeBytes, fullImageLineSizeBytes, sizeBytes,
                                                     mRdp->texture_tile[tile].line_size_bytes);
    const uint32_t pitch = N64c::TextureSourcePitch(fullImageLineSizeBytes, sizeBytes, widthBytes);
    const auto extent = N64c::CropTexture({widthBytes * 2, widthBytes > 0 ? sizeBytes / widthBytes : 0},
                                          N64c::TileExtent(mRdp->texture_tile[tile]),
                                          mRdp->texture_tile[tile].cms & G_TX_CLAMP,
                                          mRdp->texture_tile[tile].cmt & G_TX_CLAMP, mRdp->n64c_mip_levels);
    const auto [width, height] = extent;
    N64c::DecodeIa4(addr, pitch, extent, mTexUploadBuffer.Span((size_t)width * (size_t)height * 4));
]=])
fast3d_patch([=[    uint32_t width = GetEffectiveLineSize(lineSizeBytes, fullImageLineSizeBytes, sizeBytes,
                                          mRdp->texture_tile[tile].line_size_bytes);
    uint32_t height = width > 0 ? sizeBytes / width : 0;

    if (fullImageLineSizeBytes == sizeBytes) {
        fullImageLineSizeBytes = width;
    }

    uint32_t i = 0;
    for (uint32_t y = 0; y < height; y++) {
        for (uint32_t x = 0; x < width; x++) {
            uint32_t srcIdx = y * fullImageLineSizeBytes + x;
            uint8_t intensity = addr[srcIdx] >> 4;
            uint8_t alpha = addr[srcIdx] & 0xf;
            mTexUploadBuffer[4 * i + 0] = SCALE_4_8(intensity);
            mTexUploadBuffer[4 * i + 1] = SCALE_4_8(intensity);
            mTexUploadBuffer[4 * i + 2] = SCALE_4_8(intensity);
            mTexUploadBuffer[4 * i + 3] = SCALE_4_8(alpha);
            i++;
        }
    }
]=] [=[    const uint32_t widthBytes = GetEffectiveLineSize(lineSizeBytes, fullImageLineSizeBytes, sizeBytes,
                                                     mRdp->texture_tile[tile].line_size_bytes);
    const uint32_t pitch = N64c::TextureSourcePitch(fullImageLineSizeBytes, sizeBytes, widthBytes);
    const auto extent = N64c::CropTexture({widthBytes, widthBytes > 0 ? sizeBytes / widthBytes : 0},
                                          N64c::TileExtent(mRdp->texture_tile[tile]),
                                          mRdp->texture_tile[tile].cms & G_TX_CLAMP,
                                          mRdp->texture_tile[tile].cmt & G_TX_CLAMP, mRdp->n64c_mip_levels);
    const auto [width, height] = extent;
    N64c::DecodeIa8(addr, pitch, extent, mTexUploadBuffer.Span((size_t)width * (size_t)height * 4));
]=])
fast3d_patch([=[    uint32_t widthBytes = GetEffectiveLineSize(line_size_bytes, full_image_line_size_bytes, size_bytes,
                                               mRdp->texture_tile[tile].line_size_bytes);
    uint32_t width = widthBytes / 2;
    uint32_t height = widthBytes > 0 ? size_bytes / widthBytes : 0;

    // A single line of pixels should not equal the entire image (height == 1 non-withstanding)
    if (full_image_line_size_bytes == size_bytes) {
        full_image_line_size_bytes = width * 2;
    }

    uint32_t i = 0;

    for (uint32_t y = 0; y < height; y++) {
        for (uint32_t x = 0; x < width; x++) {
            uint32_t clrIdx = (y * (full_image_line_size_bytes / 2)) + (x);

            uint8_t intensity = addr[2 * clrIdx];
            uint8_t alpha = addr[2 * clrIdx + 1];
            uint8_t r = intensity;
            uint8_t g = intensity;
            uint8_t b = intensity;
            mTexUploadBuffer[4 * i + 0] = r;
            mTexUploadBuffer[4 * i + 1] = g;
            mTexUploadBuffer[4 * i + 2] = b;
            mTexUploadBuffer[4 * i + 3] = alpha;

            i++;
        }
    }
]=] [=[    const uint32_t widthBytes = GetEffectiveLineSize(line_size_bytes, full_image_line_size_bytes, size_bytes,
                                                     mRdp->texture_tile[tile].line_size_bytes);
    const uint32_t pitch = N64c::TextureSourcePitch(full_image_line_size_bytes, size_bytes, widthBytes);
    const auto extent = N64c::CropTexture({widthBytes / 2, widthBytes > 0 ? size_bytes / widthBytes : 0},
                                          N64c::TileExtent(mRdp->texture_tile[tile]),
                                          mRdp->texture_tile[tile].cms & G_TX_CLAMP,
                                          mRdp->texture_tile[tile].cmt & G_TX_CLAMP, mRdp->n64c_mip_levels);
    const auto [width, height] = extent;
    N64c::DecodeIa16(addr, pitch, extent, mTexUploadBuffer.Span((size_t)width * (size_t)height * 4));
]=])
fast3d_patch([=[    uint32_t widthBytes = GetEffectiveLineSize(lineSizeBytes, fullImageLineSizeBytes, sizeBytes,
                                               mRdp->texture_tile[tile].line_size_bytes);
    uint32_t width = widthBytes * 2;
    uint32_t height = widthBytes > 0 ? sizeBytes / widthBytes : 0;

    // A single line of pixels should not equal the entire image (height == 1 non-withstanding)
    if (fullImageLineSizeBytes == sizeBytes) {
        fullImageLineSizeBytes = width / 2;
    }

    uint32_t i = 0;

    for (uint32_t y = 0; y < height; y++) {
        for (uint32_t x = 0; x < width; x++) {
            uint32_t clrIdx = (y * (fullImageLineSizeBytes * 2)) + (x);

            uint8_t byte = addr[clrIdx / 2];
            uint8_t part = (byte >> (4 - (clrIdx % 2) * 4)) & 0xf;
            uint8_t intensity = part;
            uint8_t r = intensity;
            uint8_t g = intensity;
            uint8_t b = intensity;
            uint8_t a = intensity;
            mTexUploadBuffer[4 * i + 0] = SCALE_4_8(r);
            mTexUploadBuffer[4 * i + 1] = SCALE_4_8(g);
            mTexUploadBuffer[4 * i + 2] = SCALE_4_8(b);
            mTexUploadBuffer[4 * i + 3] = SCALE_4_8(a);

            i++;
        }
    }
]=] [=[    const uint32_t widthBytes = GetEffectiveLineSize(lineSizeBytes, fullImageLineSizeBytes, sizeBytes,
                                                     mRdp->texture_tile[tile].line_size_bytes);
    const uint32_t pitch = N64c::TextureSourcePitch(fullImageLineSizeBytes, sizeBytes, widthBytes);
    const auto extent = N64c::CropTexture({widthBytes * 2, widthBytes > 0 ? sizeBytes / widthBytes : 0},
                                          N64c::TileExtent(mRdp->texture_tile[tile]),
                                          mRdp->texture_tile[tile].cms & G_TX_CLAMP,
                                          mRdp->texture_tile[tile].cmt & G_TX_CLAMP, mRdp->n64c_mip_levels);
    const auto [width, height] = extent;
    N64c::DecodeI4(addr, pitch, extent, mTexUploadBuffer.Span((size_t)width * (size_t)height * 4));
]=])
fast3d_patch([=[    uint32_t width = GetEffectiveLineSize(lineSizeBytes, fullImageLineSizeBytes, sizeBytes,
                                          mRdp->texture_tile[tile].line_size_bytes);
    uint32_t height = width > 0 ? sizeBytes / width : 0;

    if (fullImageLineSizeBytes == sizeBytes) {
        fullImageLineSizeBytes = width;
    }

    uint32_t i = 0;
    for (uint32_t y = 0; y < height; y++) {
        for (uint32_t x = 0; x < width; x++) {
            uint8_t intensity = addr[y * fullImageLineSizeBytes + x];
            mTexUploadBuffer[4 * i + 0] = intensity;
            mTexUploadBuffer[4 * i + 1] = intensity;
            mTexUploadBuffer[4 * i + 2] = intensity;
            mTexUploadBuffer[4 * i + 3] = intensity;
            i++;
        }
    }
]=] [=[    const uint32_t widthBytes = GetEffectiveLineSize(lineSizeBytes, fullImageLineSizeBytes, sizeBytes,
                                                     mRdp->texture_tile[tile].line_size_bytes);
    const uint32_t pitch = N64c::TextureSourcePitch(fullImageLineSizeBytes, sizeBytes, widthBytes);
    const auto extent = N64c::CropTexture({widthBytes, widthBytes > 0 ? sizeBytes / widthBytes : 0},
                                          N64c::TileExtent(mRdp->texture_tile[tile]),
                                          mRdp->texture_tile[tile].cms & G_TX_CLAMP,
                                          mRdp->texture_tile[tile].cmt & G_TX_CLAMP, mRdp->n64c_mip_levels);
    const auto [width, height] = extent;
    N64c::DecodeI8(addr, pitch, extent, mTexUploadBuffer.Span((size_t)width * (size_t)height * 4));
]=])
fast3d_patch([=[    uint32_t baseLineSizeBytes = GetEffectiveLineSize(lineSizeBytes, fullImageLineSizeBytes, sizeBytes,
                                                      mRdp->texture_tile[tile].line_size_bytes);
    uint32_t resultLineSizeBytes = baseLineSizeBytes;

    if (metadata->h_byte_scale != 1) {
        resultLineSizeBytes *= metadata->h_byte_scale;
    }

    // CI4: 2 pixels per byte
    uint32_t width = resultLineSizeBytes * 2;
    uint32_t height = resultLineSizeBytes > 0 ? sizeBytes / resultLineSizeBytes : 0;

    // Clamp to the rendered region only when the loaded buffer is ~1.33x of it (mipmap
    // pyramid signature). Window-scrolling tiles have loaded ≈ rendered or loaded >> rendered;
    // skip both. CLAMP wrap mode always opts in.
    uint32_t tile_w = (uint32_t)((mRdp->texture_tile[tile].lrs - mRdp->texture_tile[tile].uls + 4) / 4);
    uint32_t tile_h = (uint32_t)((mRdp->texture_tile[tile].lrt - mRdp->texture_tile[tile].ult + 4) / 4);
    uint32_t loadedPixels = width * height;
    uint32_t renderedPixels = tile_w * tile_h;
    bool pyramidLike = renderedPixels > 0 && loadedPixels > renderedPixels && loadedPixels * 8 < renderedPixels * 13;
    bool clampS = (mRdp->texture_tile[tile].cms & G_TX_CLAMP) != 0;
    bool clampT = (mRdp->texture_tile[tile].cmt & G_TX_CLAMP) != 0;
    if ((pyramidLike || clampS) && tile_w > 0 && tile_w < width) {
        width = tile_w;
    }
    if ((pyramidLike || clampT) && tile_h > 0 && tile_h < height) {
        height = tile_h;
    }

    if (fullImageLineSizeBytes == sizeBytes) {
        fullImageLineSizeBytes = resultLineSizeBytes;
    }

    uint32_t i = 0;
    for (uint32_t y = 0; y < height; y++) {
        for (uint32_t x = 0; x < width; x++) {
            uint32_t srcPixelIdx = y * (fullImageLineSizeBytes * 2) + x;
            uint8_t byte = addr[srcPixelIdx / 2];
            uint8_t idx = (byte >> (4 - (srcPixelIdx % 2) * 4)) & 0xf;
            uint16_t col16 = (palette[idx * 2] << 8) | palette[idx * 2 + 1]; // Big endian load
            uint8_t a = col16 & 1;
            uint8_t r = col16 >> 11;
            uint8_t g = (col16 >> 6) & 0x1f;
            uint8_t b = (col16 >> 1) & 0x1f;
            mTexUploadBuffer[4 * i + 0] = SCALE_5_8(r);
            mTexUploadBuffer[4 * i + 1] = SCALE_5_8(g);
            mTexUploadBuffer[4 * i + 2] = SCALE_5_8(b);
            mTexUploadBuffer[4 * i + 3] = a ? 255 : 0;
            i++;
        }
    }
]=] [=[    const uint32_t baseLineSizeBytes = GetEffectiveLineSize(lineSizeBytes, fullImageLineSizeBytes, sizeBytes,
                                                            mRdp->texture_tile[tile].line_size_bytes);
    const uint32_t rowBytes = baseLineSizeBytes * metadata->h_byte_scale;
    const uint32_t pitch = N64c::TextureSourcePitch(fullImageLineSizeBytes, sizeBytes, rowBytes);
    const auto extent = N64c::CropTexture({rowBytes * 2, rowBytes > 0 ? sizeBytes / rowBytes : 0},
                                          N64c::TileExtent(mRdp->texture_tile[tile]),
                                          mRdp->texture_tile[tile].cms & G_TX_CLAMP,
                                          mRdp->texture_tile[tile].cmt & G_TX_CLAMP, mRdp->n64c_mip_levels);
    const auto [width, height] = extent;
    const bool ia = (mRdp->other_mode_h & (3U << G_MDSFT_TEXTLUT)) == G_TT_IA16;
    N64c::DecodeCi4(addr, pitch, extent, palette, ia,
                    mTexUploadBuffer.Span((size_t)width * (size_t)height * 4));
]=])
fast3d_patch([=[    for (uint32_t i = 0, j = 0; i < sizeBytes; j += fullImageLineSizeBytes - lineSizeBytes) {
        for (uint32_t k = 0; k < lineSizeBytes; i++, k++, j++) {
            uint8_t idx = addr[j];
            uint16_t col16 = (mRdp->palettes[idx / 128][(idx % 128) * 2] << 8) |
                             mRdp->palettes[idx / 128][(idx % 128) * 2 + 1]; // Big endian load
            uint8_t a = col16 & 1;
            uint8_t r = col16 >> 11;
            uint8_t g = (col16 >> 6) & 0x1f;
            uint8_t b = (col16 >> 1) & 0x1f;
            mTexUploadBuffer[4 * i + 0] = SCALE_5_8(r);
            mTexUploadBuffer[4 * i + 1] = SCALE_5_8(g);
            mTexUploadBuffer[4 * i + 2] = SCALE_5_8(b);
            mTexUploadBuffer[4 * i + 3] = a ? 255 : 0;
        }
    }

    uint32_t baseLineSizeBytes = GetEffectiveLineSize(lineSizeBytes, fullImageLineSizeBytes, sizeBytes,
                                                      mRdp->texture_tile[tile].line_size_bytes);
    uint32_t resultLineSizeBytes = baseLineSizeBytes;
    if (metadata->h_byte_scale != 1) {
        resultLineSizeBytes *= metadata->h_byte_scale;
    }

    uint32_t width = resultLineSizeBytes;
    uint32_t height = resultLineSizeBytes > 0 ? sizeBytes / resultLineSizeBytes : 0;

    // Clamp to the rendered region only when the loaded buffer is ~1.33x of it (mipmap
    // pyramid signature). Window-scrolling tiles have loaded ≈ rendered or loaded >> rendered;
    // skip both. CLAMP wrap mode always opts in.
    uint32_t tile_w = (uint32_t)((mRdp->texture_tile[tile].lrs - mRdp->texture_tile[tile].uls + 4) / 4);
    uint32_t tile_h = (uint32_t)((mRdp->texture_tile[tile].lrt - mRdp->texture_tile[tile].ult + 4) / 4);
    uint32_t loadedPixels = width * height;
    uint32_t renderedPixels = tile_w * tile_h;
    bool pyramidLike = renderedPixels > 0 && loadedPixels > renderedPixels && loadedPixels * 8 < renderedPixels * 13;
    bool clampS = (mRdp->texture_tile[tile].cms & G_TX_CLAMP) != 0;
    bool clampT = (mRdp->texture_tile[tile].cmt & G_TX_CLAMP) != 0;
    if ((pyramidLike || clampS) && tile_w > 0 && tile_w < width) {
        width = tile_w;
    }
    if ((pyramidLike || clampT) && tile_h > 0 && tile_h < height) {
        height = tile_h;
    }

]=] [=[    const uint32_t baseLineSizeBytes = GetEffectiveLineSize(lineSizeBytes, fullImageLineSizeBytes, sizeBytes,
                                                      mRdp->texture_tile[tile].line_size_bytes);
    const uint32_t rowBytes = baseLineSizeBytes * metadata->h_byte_scale;
    const uint32_t pitch = N64c::TextureSourcePitch(fullImageLineSizeBytes, sizeBytes, rowBytes);
    const auto extent = N64c::CropTexture({rowBytes, rowBytes ? sizeBytes / rowBytes : 0},
                                          N64c::TileExtent(mRdp->texture_tile[tile]),
                                          mRdp->texture_tile[tile].cms & G_TX_CLAMP,
                                          mRdp->texture_tile[tile].cmt & G_TX_CLAMP, mRdp->n64c_mip_levels);
    const auto [width, height] = extent;
    const bool ia = (mRdp->other_mode_h & (3U << G_MDSFT_TEXTLUT)) == G_TT_IA16;
    N64c::DecodeCi8(addr, pitch, extent, mRdp->palettes, ia,
                    mTexUploadBuffer.Span((size_t)width * (size_t)height * 4));

]=])

# Match GfxSpTri1 UV normalization to the importer's exact CropTexture rule (mip_levels, never ratio heuristics).
fast3d_patch([=[            tex_width2[i] = (uint32_t)(int32_t)((mRdp->texture_tile[tile].lrs - mRdp->texture_tile[tile].uls + 4) / 4);
            tex_height2[i] = (uint32_t)(int32_t)((mRdp->texture_tile[tile].lrt - mRdp->texture_tile[tile].ult + 4) / 4);

            // Same pyramid-like ratio gate as ImportTexture: only clamp when loaded pixels
            // are close to rendered pixels (mipmap), not when much bigger (window scroll).
            uint32_t loadedPx = tex_width[i] * tex_height[i];
            uint32_t renderedPx = tex_width2[i] * tex_height2[i];
            bool pyrLike = renderedPx > 0 && loadedPx > renderedPx && loadedPx * 8 < renderedPx * 13;
            if ((pyrLike || (cms & G_TX_CLAMP)) && tex_width2[i] > 0 && tex_width2[i] < tex_width[i]) {
                tex_width[i] = tex_width2[i];
            }
            if ((pyrLike || (cmt & G_TX_CLAMP)) && tex_height2[i] > 0 && tex_height2[i] < tex_height[i]) {
                tex_height[i] = tex_height2[i];
            }]=] [=[            const auto n64c_tile = N64c::TileExtent(mRdp->texture_tile[tile]);
            tex_width2[i] = n64c_tile.width;
            tex_height2[i] = n64c_tile.height;
            const auto n64c_extent = N64c::CropTexture({tex_width[i], tex_height[i]}, n64c_tile, cms & G_TX_CLAMP,
                                                       cmt & G_TX_CLAMP, mRdp->n64c_mip_levels);
            tex_width[i] = n64c_extent.width;
            tex_height[i] = n64c_extent.height;]=])

# G_LOADTILE with G_IM_SIZ_4b packs two texels per byte; compute byte offsets and strides via ComputeLoadTileMetrics.
fast3d_patch([=[    uint32_t word_size_shift = 0;
    switch (mRdp->texture_to_load.siz) {
        case G_IM_SIZ_4b:
            word_size_shift = 0;
            break;
        case G_IM_SIZ_8b:
            word_size_shift = 0;
            break;
        case G_IM_SIZ_16b:
            word_size_shift = 1;
            break;
        case G_IM_SIZ_32b:
            word_size_shift = 2;
            break;
    }

    uint32_t offset_x = uls >> G_TEXTURE_IMAGE_FRAC;
    uint32_t offset_y = ult >> G_TEXTURE_IMAGE_FRAC;
    uint32_t tile_width = ((lrs - uls) >> G_TEXTURE_IMAGE_FRAC) + 1;
    uint32_t tile_height = ((lrt - ult) >> G_TEXTURE_IMAGE_FRAC) + 1;
    uint32_t full_image_width = mRdp->texture_to_load.width;

    uint32_t offset_x_in_bytes = offset_x << word_size_shift;
    uint32_t tile_line_size_bytes = tile_width << word_size_shift;
    uint32_t full_image_line_size_bytes = full_image_width << word_size_shift;

    uint32_t orig_size_bytes = tile_line_size_bytes * tile_height;
    uint32_t size_bytes = orig_size_bytes;
    uint32_t start_offset_bytes = full_image_line_size_bytes * offset_y + offset_x_in_bytes;]=] [=[    const uint32_t offset_y = ult >> G_TEXTURE_IMAGE_FRAC;
    const auto n64c_tile = N64c::ComputeLoadTileMetrics(mRdp->texture_to_load.siz, uls, ult, lrs, lrt,
                                                        mRdp->texture_to_load.width);
    const uint32_t offset_x_in_bytes = n64c_tile.offset_x_bytes;
    uint32_t tile_line_size_bytes = n64c_tile.tile_line_bytes;
    uint32_t full_image_line_size_bytes = n64c_tile.full_image_line_bytes;

    const uint32_t orig_size_bytes = n64c_tile.size_bytes;
    uint32_t size_bytes = orig_size_bytes;
    uint32_t start_offset_bytes = n64c_tile.start_offset_bytes;]=])

# Use the same row dimensions for UVs as the importer, ahead of the shaped-load stride.
fast3d_patch([=[            uint32_t loaded_line_size = mRdp->loaded_texture[mRdp->texture_tile[tile].tmem_index].line_size_bytes;
            uint32_t loaded_size = mRdp->loaded_texture[mRdp->texture_tile[tile].tmem_index].size_bytes;
            uint32_t loaded_full_line =
                mRdp->loaded_texture[mRdp->texture_tile[tile].tmem_index].full_image_line_size_bytes;
            uint32_t tex_size_bytes;
            uint32_t line_size;
            if ((loaded_line_size != loaded_size || loaded_full_line != loaded_size) && loaded_line_size > 0) {
                line_size = loaded_line_size;
                tex_size_bytes = loaded_size;
            } else {
                line_size = mRdp->texture_tile[tile].line_size_bytes;
                tex_size_bytes = mRdp->loaded_texture[mRdp->texture_tile[tile].tmem_index].orig_size_bytes;
                // RGBA32: texture_tile stores TMEM-interleaved stride (half of actual DRAM stride).
                if (mRdp->texture_tile[tile].siz == G_IM_SIZ_32b) {
                    line_size *= 2;
                }
            }

            if (line_size == 0) {
                line_size = 1;
            }
]=] [=[            const auto& draw_tile = mRdp->texture_tile[tile];
            const auto span = N64c::DrawTextureLoadSpan(draw_tile, mRdp->loaded_texture[draw_tile.tmem_index]);
            uint32_t line_size = span.line_bytes;
            const uint32_t tex_size_bytes = span.size_bytes;
]=])
# Retain the native sample coordinates while the rectangle draws.
fast3d_patch([=[    GfxDrawRectangle(ulx, uly, lrx, lry);
    if (saved_tile != tile) {
        mRdp->textures_changed[0] = true;
        mRdp->textures_changed[1] = true;
    }
    mRdp->first_tile_index = saved_tile;
    mRdp->combine_mode = saved_combine_mode;
}
]=] [=[    unsigned n64c_wide_tex = N64c::WideNone;
    if (N64c::g_wide_full_rect) {
        n64c_wide_tex |= N64c::WideFullTexRect(ulx, lrx, dsdx, 2 * HALF_SCREEN_WIDTH(mActiveFrameBuffer), N64C_WIDE_K);
        n64c_wide_tex |= N64c::WideFullTexRect(uly, lry, dtdy, 2 * HALF_SCREEN_HEIGHT(mActiveFrameBuffer), N64C_WIDE_KY);
    }
    n64c_wide_fill = n64c_wide_tex;
    const N64c::RectSampling n64c_sampling{ulx, uly, uls, ult, dsdx, dtdy};
    N64c::active_rect_sampling = &n64c_sampling;
    GfxDrawRectangle(ulx, uly, lrx, lry);
    N64c::active_rect_sampling = nullptr;
    n64c_wide_fill = N64c::WideNone;
    if (saved_tile != tile) {
        mRdp->textures_changed[0] = true;
        mRdp->textures_changed[1] = true;
    }
    mRdp->first_tile_index = saved_tile;
    mRdp->combine_mode = saved_combine_mode;
}
]=])
# Use the same effective tile selection for the sample check and for drawing.
fast3d_patch([=[    ColorCombiner* comb = LookupOrCreateColorCombiner(key);

    uint32_t tm = 0;
]=] [=[    ColorCombiner* comb = LookupOrCreateColorCombiner(key);
    const uint32_t n64c_filter = mRdp->other_mode_h & (3U << G_MDSFT_TEXTFILT);
    const bool n64c_linear_filter = N64c::UseLinearFilter(
        n64c_filter == G_TF_POINT, N64c::g_menu_font, is_rect,
        N64c::RectUsesPoint(n64c_filter == G_TF_BILERP, N64c::active_rect_sampling,
                            mRdp->first_tile_index, comb->usedTextures, mRdp->texture_tile));

    uint32_t tm = 0;
]=])
fast3d_patch([=[        uint32_t tile = mRdp->first_tile_index + i;

        // No LOD support: force both slots to the base mip level.
        if (i == 1 && mRdp->first_tile_index >= 2) {
            tile = mRdp->first_tile_index;
        }
]=] [=[        const uint32_t tile = N64c::SampledTile(mRdp->first_tile_index, i);
]=])
fast3d_patch([=[            bool linear_filter = (mRdp->other_mode_h & (3U << G_MDSFT_TEXTFILT)) != G_TF_POINT;
]=] [=[            const bool linear_filter = n64c_linear_filter;
]=])
fast3d_patch([=[            if ((mRdp->other_mode_h & (3U << G_MDSFT_TEXTFILT)) != G_TF_POINT) {
                // Linear filter adds 0.5f to the coordinates
]=] [=[            if (n64c_linear_filter) {
                // Linear filter adds 0.5f to the coordinates
]=])
