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
    const size_t size = fx_png(file, &(FxImage){2, 1, 8, 6, 0}, nullptr, 0, scan, sizeof scan);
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
    size_t size = fx_png(file, &(FxImage){2, 1, 8, 3, 0}, extra, at, scan, sizeof scan);
    Pack_Image image;
    CHECK(Pack_PngDecode(file, size, &image) == MOTECH_OK);
    const uint8_t want[8] = {255, 0, 0, 7, 0, 255, 0, 255};
    CHECK(image.rgba && memcmp(image.rgba, want, 8) == 0);
    Pack_ImageFree(&image);
    const uint8_t gray[] = {1, 5, 3};
    size = fx_png(file, &(FxImage){2, 1, 8, 0, 0}, nullptr, 0, gray, sizeof gray);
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
    size_t size = fx_png(file, &(FxImage){3, 2, 4, 3, 0}, extra, at, scan, sizeof scan);
    Pack_Image image;
    CHECK(Pack_PngDecode(file, size, &image) == MOTECH_OK);
    const uint8_t want[24] = {0, 255, 0, 255, 0, 0, 255, 255, 255, 0, 0, 0,
                              0, 0, 255, 255, 0, 0, 255, 255, 0, 255, 0, 255};
    CHECK(image.width == 3 && image.height == 2 && image.rgba && memcmp(image.rgba, want, sizeof want) == 0);
    Pack_ImageFree(&image);
    const uint8_t gray[] = {0, 0xF1};
    size = fx_png(file, &(FxImage){2, 1, 4, 0, 0}, nullptr, 0, gray, sizeof gray);
    CHECK(Pack_PngDecode(file, size, &image) == MOTECH_OK);
    const uint8_t gwant[8] = {255, 255, 255, 255, 17, 17, 17, 255};
    CHECK(image.rgba && memcmp(image.rgba, gwant, 8) == 0);
    Pack_ImageFree(&image);
    size = fx_png(file, &(FxImage){2, 1, 4, 6, 0}, nullptr, 0, gray, sizeof gray);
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
    size_t size = fx_png(file, &(FxImage){1, 1, 8, 6, 1}, nullptr, 0, scan, sizeof scan);
    CHECK(Pack_PngDecode(file, size, &image) == MOTECH_ERR_UNSUPPORTED);
    size = fx_png(file, &(FxImage){1, 1, 16, 6, 0}, nullptr, 0, scan, sizeof scan);
    CHECK(Pack_PngDecode(file, size, &image) == MOTECH_ERR_UNSUPPORTED);
    size = fx_png(file, &(FxImage){1, 1, 8, 6, 0}, nullptr, 0, scan, sizeof scan);
    CHECK(Pack_PngDecode(file, size / 2, &image) == MOTECH_ERR_FORMAT);
    size = fx_png(file, &(FxImage){4, 4, 8, 6, 0}, nullptr, 0, scan, sizeof scan);
    CHECK(Pack_PngDecode(file, size, &image) == MOTECH_ERR_FORMAT);
}

/**
 * Writes a 4 bit gray image as stored deflate blocks, so scanlines longer than one block fit. Row y holds the gray level
 * y modulo 16 in every sample.
 * @param width The image width.
 * @param height The image height.
 * @param size Receives the file size.
 * @return The file bytes, the caller frees them.
 */
static uint8_t *big_gray(uint32_t width, uint32_t height, size_t *size)
{
    const size_t stride = ((size_t)width + 1) / 2 + 1, raw = stride * height, block = 0xFFFF;
    uint8_t *scan = malloc(raw), *zlib = malloc(raw + (raw / block + 1) * 5 + 6), *file = nullptr;
    CHECK(scan && zlib);
    if (!scan || !zlib) exit(1);
    uint32_t a = 1, b = 0;
    for (size_t i = 0; i < raw; ++i) {
        scan[i] = i % stride ? (uint8_t)((i / stride % 16) * 17) : 0;
        a = (a + scan[i]) % 65521u;
        b = (b + a) % 65521u;
    }
    size_t z = 0;
    zlib[z++] = 0x78;
    zlib[z++] = 0x01;
    for (size_t done = 0; done < raw;) {
        const size_t n = raw - done < block ? raw - done : block;
        zlib[z++] = done + n == raw;
        zlib[z++] = (uint8_t)n;
        zlib[z++] = (uint8_t)(n >> 8u);
        zlib[z++] = (uint8_t)~n;
        zlib[z++] = (uint8_t)(~n >> 8u);
        memcpy(zlib + z, scan + done, n);
        z += n;
        done += n;
    }
    fx_be32(zlib, &z, b << 16u | a);
    file = malloc(z + 128);
    CHECK(file != nullptr);
    if (!file) exit(1);
    /* the header of a file of the same kind, then the long pixel data */
    static const uint8_t none[1] = {0};
    (void)fx_png(file, &(FxImage){width, height, 4, 0, 0}, nullptr, 0, none, 1);
    size_t at = 8 + 12 + 13;
    fx_chunk(file, &at, "IDAT", zlib, z);
    fx_chunk(file, &at, "IEND", nullptr, 0);
    *size = at;
    free(scan);
    free(zlib);
    return file;
}

/**
 * Decodes odd and very tall sizes, and refuses the sizes past the decoder's limit.
 */
static void test_sizes(void)
{
    static const uint32_t sizes[][2] = {{1337, 777}, {419, 1999}};
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; ++s) {
        const uint32_t width = sizes[s][0], height = sizes[s][1];
        size_t size = 0;
        uint8_t *file = big_gray(width, height, &size);
        Pack_Image image;
        CHECK(Pack_PngDecode(file, size, &image) == MOTECH_OK);
        CHECK(image.width == width && image.height == height && image.rgba);
        if (image.rgba) {
            const uint8_t *last = image.rgba + ((size_t)width * height - 1) * 4;
            CHECK(last[0] == (height - 1) % 16 * 17 && last[3] == 255);
        }
        Pack_ImageFree(&image);
        free(file);
    }
    static const uint32_t refused[][2] = {{20000, 10984}, {16385, 1}, {1, 16385}, {0, 1}, {1, 0}, {0xFFFFFFFFu, 0xFFFFFFFFu}};
    const uint8_t scan[] = {0, 1, 2, 3, 4};
    for (size_t s = 0; s < sizeof refused / sizeof refused[0]; ++s) {
        uint8_t file[512];
        const FxImage image_of = {refused[s][0], refused[s][1], 8, 6, 0};
        const size_t size = fx_png(file, &image_of, nullptr, 0, scan, sizeof scan);
        Pack_Image image;
        CHECK(Pack_PngDecode(file, size, &image) == MOTECH_ERR_FORMAT && image.rgba == nullptr);
    }
}

/**
 * Cuts a file at every length, each in a buffer of exactly that size. Only a cut inside the closing chunk still decodes.
 */
static void test_truncation(void)
{
    const uint8_t scan[] = {0, 1, 2, 3, 4};
    uint8_t file[512];
    const size_t size = fx_png(file, &(FxImage){1, 1, 8, 6, 0}, nullptr, 0, scan, sizeof scan);
    for (size_t cut = 0; cut < size; ++cut) {
        uint8_t *part = malloc(cut ? cut : 1);
        CHECK(part != nullptr);
        if (!part) exit(1);
        memcpy(part, file, cut);
        Pack_Image image;
        CHECK((Pack_PngDecode(part, cut, &image) == MOTECH_OK) == (cut >= size - 12));
        Pack_ImageFree(&image);
        free(part);
    }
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
    test_sizes();
    test_truncation();
    return failures ? 1 : 0;
}
