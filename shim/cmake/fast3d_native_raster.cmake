# SPDX-License-Identifier: GPL-3.0-or-later
# Keep native raster state alongside the interpreter's task/RDP snapshots.
fast3d_header_patch(fast_interpreter_header [=[    void* color_image_address;]=] [=[    void* color_image_address;
    uint32_t native_scissor[4];
    bool native_scissor_valid;
    bool native_rgba16;
]=])

fast3d_patch([=[    float x = ulx / 4.0f;
    float y = lry / 4.0f;
    float width = (lrx - ulx) / 4.0f;
    float height = (lry - uly) / 4.0f;

    mRdp->scissor.x = x;]=] [=[    mRdp->native_scissor[0] = ulx;
    mRdp->native_scissor[1] = uly;
    mRdp->native_scissor[2] = lrx;
    mRdp->native_scissor[3] = lry;
    mRdp->native_scissor_valid = mode == 0;
    float x = ulx / 4.0f;
    float y = lry / 4.0f;
    float width = (lrx - ulx) / 4.0f;
    float height = (lry - uly) / 4.0f;

    mRdp->scissor.x = x;]=])
fast3d_patch([=[    mRdp->color_image_address = address;]=] [=[    mRdp->color_image_address = address;
    mRdp->native_rgba16 = format == G_IM_FMT_RGBA && size == G_IM_SIZ_16b;]=])

# The authoritative packet already includes clipping. Reuse the rectangle's viewport,
# horizontal aspect correction and Y convention to place its quantized write.
# Skip anchored HUD draws, split screen panels and zoomed menus: they shift or scale into host space and
# blend against the host framebuffer rather than the unshifted 4:3 native shadow.
fast3d_patch([=[    // printf("render %d at %d\n", tile, lrx);
    uint64_t saved_combine_mode = mRdp->combine_mode;]=] [=[    if (auto* pass = mN64cDraw->shadow;
        pass && !flip && N64c::g_wide_hud_anchor == N64c::WideNone && N64c::g_menu_zoom == 1.0f &&
        !N64c::g_wide_panel.active &&
        mFbActive && mRdp->native_rgba16 && mRdp->native_scissor_valid &&
        mRdp->color_image_address && mRdp->color_image_address != mRdp->z_buf_address &&
        !mRdp->grayscale && mShaderStack.empty() && ulx >= 0 && uly >= 0 && lrx > ulx && lry > uly &&
        N64c::Serves(pass->request, mRdp->other_mode_h, mRdp->other_mode_l, mRdp->combine_mode)) {
        const auto& scissor = mRdp->native_scissor;
        const auto& surface = mActiveFrameBuffer->second;
        const N64c::Preset21Draw draw{
            {unsigned(ulx), unsigned(uly), unsigned(lrx), unsigned(lry)},
            {scissor[0], scissor[1], scissor[2], scissor[3]},
            reinterpret_cast<uintptr_t>(mRdp->color_image_address), surface.orig_width, surface.orig_height,
            tile, uls, ult, dsdx, dtdy};
        const auto bounds = N64c::Preset21WriteBounds(draw);
        N64c::Preset21Packet packet{};
        const unsigned hw = HALF_SCREEN_WIDTH(mActiveFrameBuffer), hh = HALF_SCREEN_HEIGHT(mActiveFrameBuffer);
        if (bounds.left < bounds.right && bounds.top < bounds.bottom && hw && hh &&
            pass->source.Read(draw, packet) && packet.pixels == bounds) {
            pass->pixels.resize((bounds.right - bounds.left) * (bounds.bottom - bounds.top));
            if (N64c::ResolvePreset21(packet, pass->pixels)) {
                XYWidthHeight area{0, int16_t(surface.orig_height), surface.orig_width, surface.orig_height};
                AdjustVIewportOrScissor(&area);
                const float ysign = mRapi->GetClipParameters().invertY ? -1.f : 1.f;
                const N64c::RasterViewport view{area.x, area.y, int(area.width), int(area.height),
                    AdjXForAspectRatio(float(bounds.left) / hw - 1.f), ysign * AdjYForAspectRatio(1.f - float(bounds.top) / hh),
                    AdjXForAspectRatio(float(bounds.right) / hw - 1.f), ysign * AdjYForAspectRatio(1.f - float(bounds.bottom) / hh)};
                Flush();
                if (pass->present(pass->context, packet, pass->pixels, view))
                    return;
            }
        }
    }
    uint64_t saved_combine_mode = mRdp->combine_mode;]=])
