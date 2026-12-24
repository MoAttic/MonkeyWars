/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The one PNG decoder: RGBA, palette with transparency, gray, and the refusals of a bad, interlaced or 16 bit file. */
#include "assets/pack_png.h"
#include "pack_fixture.h"

/**
 * Decodes a 2x1 RGBA image and checks its pixels.
 */
static void test_rgba(void)
{
    const uint8_t scan[] = {0, 10, 20, 30, 40, 50, 60, 70, 80};
    uint8_t file[512];
    const size_t size = fx_png(file, 2, 1, 8, 6, 0, nullptr, 0, scan, sizeof scan);
    Pack_Image image;
    CHECK(Pack_PngDecode(file, size, &image) == MOTECH_OK);
    CHECK(image.width == 2 && image.height == 1);
    CHECK(image.rgba && memcmp(image.rgba, scan + 1, 8) == 0);
    Pack_ImageFree(&image);
    CHECK(image.rgba == nullptr && image.width == 0);
}

/**
 * Decodes a palette image with a transparency entry and a gray image with a Sub filter.
 */
static void test_palette_and_gray(void)
{
    uint8_t extra[128];
    size_t at = 0;
    const uint8_t plte[6] = {255, 0, 0, 0, 255, 0};
    const uint8_t trns[1] = {7};
    fx_chunk(extra, &at, "PLTE", plte, sizeof plte);
    fx_chunk(extra, &at, "tRNS", trns, sizeof trns);
    const uint8_t scan[] = {0, 0, 1};
    uint8_t file[512];
    size_t size = fx_png(file, 2, 1, 8, 3, 0, extra, at, scan, sizeof scan);
    Pack_Image image;
    CHECK(Pack_PngDecode(file, size, &image) == MOTECH_OK);
    const uint8_t want[8] = {255, 0, 0, 7, 0, 255, 0, 255};
    CHECK(image.rgba && memcmp(image.rgba, want, 8) == 0);
    Pack_ImageFree(&image);
    const uint8_t gray[] = {1, 5, 3};
    size = fx_png(file, 2, 1, 8, 0, 0, nullptr, 0, gray, sizeof gray);
    CHECK(Pack_PngDecode(file, size, &image) == MOTECH_OK);
    const uint8_t gwant[8] = {5, 5, 5, 255, 8, 8, 8, 255};
    CHECK(image.rgba && memcmp(image.rgba, gwant, 8) == 0);
    Pack_ImageFree(&image);
}

/**
 * Decodes 4 bit palette and gray images of an odd width: the left sample is the high half of a byte, the last low half is
 * padding and gray 15 is full white. A 4 bit RGBA image does not exist and is refused.
 */
static void test_four_bit(void)
{
    uint8_t extra[128];
    size_t at = 0;
    const uint8_t plte[9] = {255, 0, 0, 0, 255, 0, 0, 0, 255};
    const uint8_t trns[1] = {0};
    fx_chunk(extra, &at, "PLTE", plte, sizeof plte);
    fx_chunk(extra, &at, "tRNS", trns, sizeof trns);
    const uint8_t scan[] = {0, 0x12, 0x0F, 2, 0x10, 0x10}; /* the second row adds the row above it */
    uint8_t file[512];
    size_t size = fx_png(file, 3, 2, 4, 3, 0, extra, at, scan, sizeof scan);
    Pack_Image image;
    CHECK(Pack_PngDecode(file, size, &image) == MOTECH_OK);
    const uint8_t want[24] = {0, 255, 0, 255, 0, 0, 255, 255, 255, 0, 0, 0,
                              0, 0, 255, 255, 0, 0, 255, 255, 0, 255, 0, 255};
    CHECK(image.width == 3 && image.height == 2 && image.rgba && memcmp(image.rgba, want, sizeof want) == 0);
    Pack_ImageFree(&image);
    const uint8_t gray[] = {0, 0xF1};
    size = fx_png(file, 2, 1, 4, 0, 0, nullptr, 0, gray, sizeof gray);
    CHECK(Pack_PngDecode(file, size, &image) == MOTECH_OK);
    const uint8_t gwant[8] = {255, 255, 255, 255, 17, 17, 17, 255};
    CHECK(image.rgba && memcmp(image.rgba, gwant, 8) == 0);
    Pack_ImageFree(&image);
    size = fx_png(file, 2, 1, 4, 6, 0, nullptr, 0, gray, sizeof gray);
    CHECK(Pack_PngDecode(file, size, &image) == MOTECH_ERR_UNSUPPORTED);
}

/**
 * Checks that every defect has its own status and leaves the image empty.
 */
static void test_refusals(void)
{
    uint8_t file[512];
    const uint8_t scan[] = {0, 1, 2, 3, 4};
    Pack_Image image = {.width = 9};
    CHECK(Pack_PngDecode(nullptr, 4, &image) == MOTECH_ERR_INVALID);
    CHECK(Pack_PngDecode(file, 4, nullptr) == MOTECH_ERR_INVALID);
    memset(file, 0, sizeof file);
    CHECK(Pack_PngDecode(file, 64, &image) == MOTECH_ERR_FORMAT);
    CHECK(image.rgba == nullptr && image.width == 0);
    size_t size = fx_png(file, 1, 1, 8, 6, 1, nullptr, 0, scan, sizeof scan);
    CHECK(Pack_PngDecode(file, size, &image) == MOTECH_ERR_UNSUPPORTED);
    size = fx_png(file, 1, 1, 16, 6, 0, nullptr, 0, scan, sizeof scan);
    CHECK(Pack_PngDecode(file, size, &image) == MOTECH_ERR_UNSUPPORTED);
    size = fx_png(file, 1, 1, 8, 6, 0, nullptr, 0, scan, sizeof scan);
    CHECK(Pack_PngDecode(file, size / 2, &image) == MOTECH_ERR_FORMAT);
    size = fx_png(file, 4, 4, 8, 6, 0, nullptr, 0, scan, sizeof scan);
    CHECK(Pack_PngDecode(file, size, &image) == MOTECH_ERR_FORMAT);
}

/**
 * Runs the PNG decoder tests.
 * @return 0 when every check passed.
 */
int main(void)
{
    test_rgba();
    test_palette_and_gray();
    test_four_bit();
    test_refusals();
    return failures ? 1 : 0;
}
