/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The icon helpers of inst_icon.h over a drawn 13x7 sprite. */
#include "det.h"
#include "packaging/native/inst_icon.h"
#include "packaging/native/inst_png.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { W = 13, H = 7 };

static uint8_t sprite[W * H * 4];

static void draw(void) {
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            uint8_t *p = sprite + (size_t)(y * W + x) * 4;
            p[0] = (uint8_t)(200 + x * 4);
            p[1] = (uint8_t)(y * 30);
            p[2] = (uint8_t)(x * y);
            p[3] = (uint8_t)(x == 0 ? 0 : x == W - 1 ? 128 : 255);
        }
}

static uint32_t le32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8u | (uint32_t)p[2] << 16u | (uint32_t)p[3] << 24u;
}

static void expect_png(const uint8_t *file, size_t size, const uint8_t *pixels, uint32_t width,
                       uint32_t height) {
    InstPng png;
    memset(&png, det_fill(), sizeof png);
    CHECK(inst_png_read(file, size, &png) == 0);
    CHECK(png.width == width && png.height == height && png.type == INST_PNG_RGBA &&
          png.depth == 8);
    CHECK(memcmp(png.rows, pixels, (size_t)width * height * 4) == 0);
    inst_png_free(&png);
}

static void expect_file(const char *path, const uint8_t *bytes, size_t size) {
    size_t got = 0;
    uint8_t *file = det_read_file(path, &got);
    CHECK(file != NULL && got == size && memcmp(file, bytes, size) == 0);
    free(file);
}

static void scaling(void) {
    static const int sizes[] = {1, 7, 13, 16, 64, 137};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        const int side = sizes[i];
        det_poison_stack();
        uint8_t *scaled = inst_icon_scale_rgba(sprite, W, H, side);
        CHECK(scaled != NULL);
        det_note("scaled", scaled, (size_t)side * (size_t)side * 4);
        /* the sprite is wider than tall, so the top row is padding */
        CHECK(side < 3 || (!scaled[0] && !scaled[1] && !scaled[2] && !scaled[3]));
        free(scaled);
        uint8_t *tall = inst_icon_scale_rgba(sprite, H, W, side);
        CHECK(tall != NULL);
        det_note("scaled-tall", tall, (size_t)side * (size_t)side * 4);
        free(tall);
    }
    uint8_t *same = inst_icon_scale_rgba(sprite, H, H, H);
    CHECK(same != NULL && memcmp(same, sprite, (size_t)H * H * 4) == 0);
    free(same);
    CHECK(inst_icon_scale_rgba(NULL, W, H, 8) == NULL &&
          inst_icon_scale_rgba(sprite, 0, H, 8) == NULL);
    CHECK(inst_icon_scale_rgba(sprite, W, H, 0) == NULL &&
          inst_icon_scale_rgba(sprite, W, H, 1025) == NULL);
}

static void png_output(void) {
    /* rows with padding between them */
    static uint8_t padded[(W * 4 + 12) * H];
    memset(padded, det_fill(), sizeof padded);
    for (int y = 0; y < H; ++y)
        memcpy(padded + (size_t)y * (size_t)(W * 4 + 12), sprite + (size_t)y * (size_t)W * 4u,
               (size_t)W * 4u);
    size_t size = 0;
    det_poison_stack();
    uint8_t *png = inst_icon_encode_png(padded, W, H, W * 4 + 12, &size);
    CHECK(png != NULL);
    det_note("icon-png", png, size);
    expect_png(png, size, sprite, W, H);
    CHECK(inst_icon_write_png(det_path("icon.png"), sprite, W, H, W * 4));
    expect_file(det_path("icon.png"), png, size);
    free(png);

    CHECK(inst_icon_write_scaled_png(det_path("scaled.png"), sprite, W, H, 32));
    uint8_t *scaled = inst_icon_scale_rgba(sprite, W, H, 32);
    CHECK(scaled != NULL);
    size_t got = 0;
    uint8_t *file = det_read_file(det_path("scaled.png"), &got);
    CHECK(file != NULL);
    det_note("icon-scaled-png", file, got);
    expect_png(file, got, scaled, 32, 32);
    free(file);
    free(scaled);

    CHECK(inst_icon_encode_png(sprite, W, H, W * 4 - 1, &size) == NULL);
    CHECK(inst_icon_encode_png(NULL, W, H, W * 4, &size) == NULL);
    CHECK(inst_icon_encode_png(sprite, W, H, W * 4, NULL) == NULL);
    CHECK(!inst_icon_write_png(det_path("no/such.png"), sprite, W, H, W * 4));
    CHECK(!inst_icon_write_scaled_png(det_path("zero.png"), sprite, W, H, 0));
}

static void windows_icons(void) {
    static const int sides[INST_ICON_ICO_SIZES] = {16, 32, 48, 64, 256};
    size_t size = 0;
    det_poison_stack();
    uint8_t *ico = inst_icon_encode_ico(sprite, W, H, &size);
    CHECK(ico != NULL && ico[0] == 0 && ico[2] == 1 && ico[4] == INST_ICON_ICO_SIZES);
    det_note("ico", ico, size);
    size_t at = 6 + 16 * INST_ICON_ICO_SIZES;
    InstPeIconGroup group;
    memset(&group, det_fill(), sizeof group);
    CHECK(inst_icon_build_pe_group(sprite, W, H, &group));
    CHECK(group.count == INST_ICON_ICO_SIZES && group.group_length == 6 + 14 * INST_ICON_ICO_SIZES);
    det_note("pe-group", group.group_bytes, group.group_length);
    for (size_t i = 0; i < group.count; ++i) {
        const uint8_t *entry = ico + 6 + 16 * i;
        CHECK(group.icons[i].id == i + 1 && group.icons[i].size == sides[i]);
        CHECK(le32(entry + 8) == group.icons[i].length && le32(entry + 12) == at);
        CHECK(at + group.icons[i].length <= size);
        CHECK(memcmp(ico + at, group.icons[i].bytes, group.icons[i].length) == 0);
        at += group.icons[i].length;
    }
    CHECK(at == size);
    uint8_t *large = inst_icon_scale_rgba(sprite, W, H, 256);
    CHECK(large != NULL);
    expect_png(group.icons[4].bytes, group.icons[4].length, large, 256, 256);
    free(large);
    inst_icon_free_pe_group(&group);
    CHECK(group.count == 0 && group.group_bytes == NULL);
    inst_icon_free_pe_group(NULL);
    CHECK(inst_icon_write_ico(det_path("icon.ico"), sprite, W, H));
    expect_file(det_path("icon.ico"), ico, size);
    free(ico);
    CHECK(inst_icon_encode_ico(sprite, 0, H, &size) == NULL &&
          inst_icon_encode_ico(sprite, W, H, NULL) == NULL);
    CHECK(!inst_icon_build_pe_group(NULL, W, H, &group));
    CHECK(!inst_icon_write_ico(det_path("no/such.ico"), sprite, W, H));
    CHECK(!inst_icon_embed_win32_exe(det_path("game.exe"), sprite, W, H));
}

static void glow(void) {
    static const int sides[] = {16, 64, 137};
    for (size_t i = 0; i < sizeof sides / sizeof sides[0]; ++i) {
        det_poison_stack();
        uint8_t *lit = inst_icon_glow_rgba(sprite, W, H, sides[i]);
        CHECK(lit != NULL);
        det_note("glow", lit, (size_t)sides[i] * (size_t)sides[i] * 4);
        free(lit);
    }
    det_note_number("glow-colour", inst_icon_glow_color(sprite, W, H));
    const uint8_t grey[4] = {90, 90, 90, 255};
    CHECK(inst_icon_glow_color(grey, 1, 1) == 0xf8fafcu &&
          inst_icon_glow_color(NULL, 1, 1) == 0xf8fafcu);
    /* a dark translucent pixel two away from the opaque one is shadow, the one beside it is an edge
     */
    uint8_t row[16] = {255, 0, 0, 255, 10, 10, 10, 100, 10, 10, 10, 100, 200, 200, 200, 100};
    inst_icon_lift_shadow(row, 4, 1);
    CHECK(row[7] == 100 && row[11] == 0 && row[15] == 100);
    inst_icon_lift_shadow(NULL, 4, 1);
    static const uint8_t clear[W * H * 4];
    CHECK(inst_icon_glow_rgba(clear, W, H, 64) == NULL);
    CHECK(inst_icon_glow_rgba(sprite, W, H, 15) == NULL &&
          inst_icon_glow_rgba(sprite, W, H, 1025) == NULL);
    CHECK(inst_icon_glow_rgba(NULL, W, H, 64) == NULL);
}

void det_icon_area(void) {
    draw();
    scaling();
    png_output();
    windows_icons();
    glow();
}
