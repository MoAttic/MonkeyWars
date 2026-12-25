/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Small tile grids and image tables in the layout the cartridge loader hands out, each in an
 * allocation of its exact size, so a read past one is a sanitizer finding. */
#ifndef TEST_ONSCRN_DATA_H
#define TEST_ONSCRN_DATA_H
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "test_check.h"

/** Tiles are 4 by 2 texels. */
enum { TILE_W = 4, TILE_H = 2, TILE_AREA = TILE_W * TILE_H, IMAGE_ENTRIES = 11 };

typedef struct TestGrid {
    uint16_t words[1];
} TestGrid;

typedef struct TestImage {
    uint8_t *table;
} TestImage;

static inline size_t TestGrid_Size(int columns, int rows, int colour) {
    const size_t tile = 8u + TILE_AREA / 2u + (colour ? TILE_AREA * 2u : 0u);
    return 8u + (size_t)columns * (size_t)rows * tile;
}

static inline void TestGrid_Fill(uint8_t *at, int columns, int rows, int colour) {
    const uint16_t shape[4] = {(uint16_t)columns, (uint16_t)rows, (uint16_t)(columns * TILE_W),
                               (uint16_t)(rows * TILE_H)};
    const uint32_t tile[2] = {TILE_W, TILE_H};
    const size_t texels = TestGrid_Size(1, 1, colour) - 16u;
    memcpy(at, shape, sizeof shape);
    at += sizeof shape;
    for (int i = 0; i < columns * rows; ++i) {
        memcpy(at, tile, sizeof tile);
        memset(at + sizeof tile, 0xFF, texels);
        at += sizeof tile + texels;
    }
}

/** A grid on its own, as the tile grid draws take it. */
static inline TestGrid *TestGrid_Make(int columns, int rows, int colour) {
    uint8_t *bytes = malloc(TestGrid_Size(columns, rows, colour));
    Test_Check(bytes != NULL, "grid");
    TestGrid_Fill(bytes, columns, rows, colour);
    return (TestGrid *)bytes;
}

/* An image table: a count, then rows of an offset and a tag, then the data every row points at. */
static inline TestImage *TestImage_Table(int count, size_t dataSize, uint8_t tag, uint8_t **data) {
    const size_t head = 8u + (size_t)count * 8u;
    TestImage *image = malloc(sizeof *image);
    Test_Check(image != NULL, "image");
    image->table = calloc(1, head + dataSize);
    Test_Check(image->table != NULL, "image table");
    const int16_t shortCount = (int16_t)count;
    memcpy(image->table, &shortCount, sizeof shortCount);
    for (int i = 0; i < count; ++i) {
        const int32_t offset = (int32_t)head;
        uint8_t *row = image->table + 8u + (size_t)i * 8u;
        memcpy(row, &offset, sizeof offset);
        row[4] = tag;
    }
    *data = image->table + head;
    return image;
}

static inline TestImage *TestImage_Grid(int count, int columns, int rows, int colour) {
    uint8_t *data;
    TestImage *image =
        TestImage_Table(count, TestGrid_Size(columns, rows, colour), colour ? 0 : 1, &data);
    TestGrid_Fill(data, columns, rows, colour);
    return image;
}

static inline TestImage *TestImage_Intensity(int columns, int rows) {
    return TestImage_Grid(1, columns, rows, 0);
}

static inline TestImage *TestImage_Colour(int columns, int rows) {
    return TestImage_Grid(1, columns, rows, 1);
}

/** The ten digits and the minus sign of a counter. */
static inline TestImage *TestImage_Digits(void) {
    return TestImage_Grid(IMAGE_ENTRIES, 1, 1, 0);
}

/** A font texture: a 16 byte header and 144 bytes counting up. */
static inline TestImage *TestImage_Font(void) {
    uint8_t *data;
    TestImage *image = TestImage_Table(1, 160, 0, &data);
    for (int i = 0; i < 144; ++i) {
        data[16 + i] = (uint8_t)i;
    }
    return image;
}

static inline void TestImage_Free(TestImage *image) {
    free(image->table);
    free(image);
}

#endif
