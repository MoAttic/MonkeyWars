/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The cinemas index (blob resource.cinemas): section 0 is the track table, a leaf (stride 76, count) of
 * TrackResourceEntry records that Track_RequestTrackByKey scans for the entry whose id8 is the request key; sections 1
 * to 37 are the cinema sequences, each a 4-section directory that Track_BuildTrackResourceSplines reads: the spline
 * parts (one part of 5 sections: 12-byte points, 4-byte weights, points, weights, 8 raw bytes) and three record blocks.
 * Regression slice of pp-1p-match poll 5922 (115,560,560,000ns): the oracle finds key 637 at entry 36 and starts the
 * cinema window (Track_LoadTrackSequence sets active); the port read the records as the ROM's big-endian bytes (id8
 * 0x7D020000), never matched, left resourceDC at -1 and so ran the frame 2 retraces where the oracle ran 4. With the
 * table typed the port next faulted in Track_BuildTrackResourceSplines on the sequence's big-endian offsets
 * (SetN64_GetPackSection of the raw directory gave 0x986a6bb0). With the sequences typed every word reaches RAM in
 * host order. The fixture has the shape of the ROM's sequences (padded sections, a and b empty, c one 8-byte record). */
#include "../n64c_os.h"
#include "../core/n64c_internal.h"
#include "../core/n64c_pi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(value) do { if (!(value)) { fprintf(stderr,"FAIL cinema_track:%d: %s\n",__LINE__,#value); exit(1); } } while (0)
enum { BASE = 0x40, RECORD = 76, COUNT = 2, KEY = 637, TABLE = 8 + COUNT * RECORD, INDEX_HEADER = 16,
       /* sequence: directory header 24, parts 16 + part (header 32, p 8+3*12 padded to 48, q 8+3*4 padded to 24,
        * r 8+2*12, s 24, extra 8), a 8, b 8, c 16 */
       PART = 32 + 48 + 24 + 32 + 24 + 8, PARTS = 16 + PART, SEQUENCE = 24 + PARTS + 8 + 8 + 16,
       SIZE = INDEX_HEADER + TABLE + SEQUENCE };
/* the program link.py compiles from manifest.json blob_layouts resource.cinemas (graph_program: 38 index sections, the
 * test fixture's two are enough): CinemasIndex, CinemaRecord, CinemaRecordBlock, CinemaSequence, CinemaSplinePart,
 * CinemaSplineParts, CinemaSplinePoint, CinemaSplinePoints, CinemaSplineWeight, CinemaSplineWeights, CinemaTrackEntry,
 * CinemaTrackTable */
static const char program[] = "D:11,3;F:4 4;L:1;D:5,2,2,2;D:7,9,7,9,-;E:4;F:4 4 4;L:6;F:4;L:8;"
                              "F:4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4;L:10";
static OSMesgQueue queue;
static OSMesg messages[4];
static u8 rom[0x400];

static void be32(u8 *where, u32 value)
{
    where[0] = (u8)(value >> 24); where[1] = (u8)(value >> 16); where[2] = (u8)(value >> 8); where[3] = (u8)value;
}
/* a directory header at c: count, the section offsets (relative to c), the end offset, padded to 8 bytes */
static void header(u8 *c, u32 header_bytes, const u32 *sizes, u32 count)
{
    u32 at = header_bytes;
    be32(c, count);
    for (u32 i = 0; i < count; i++) { be32(c + 4 + 4 * i, at); at += sizes[i]; }
    be32(c + 4 + 4 * count, at);
}
/* a SplineSource leaf: stride, count, records of `words` words valued 0x3F800000 + seed + index */
static void leaf(u8 *c, u32 stride, u32 count, u32 seed)
{
    be32(c, stride); be32(c + 4, count);
    for (u32 i = 0; i < count * stride / 4; i++) be32(c + 8 + 4 * i, 0x3F800000u + seed + i);
}
/* index {38-section-shaped: 2 sections}; section 0 the track table (records 0 and 1, key 637 on record 1); section 1 the sequence */
static void container(u8 *c)
{
    const u32 index_sizes[2] = {TABLE, SEQUENCE};
    header(c, INDEX_HEADER, index_sizes, 2);
    u8 *table = c + INDEX_HEADER;
    be32(table, RECORD); be32(table + 4, COUNT);
    for (int r = 0; r < COUNT; r++) {
        u8 *rec = table + 8 + r * RECORD;
        be32(rec, 7 + (u32)r); be32(rec + 4, 3); be32(rec + 8, r ? KEY : 12); be32(rec + 12, 2);
        for (int w = 4; w < 19; w++) be32(rec + w * 4, 0x3F800000u + (u32)(r * 19 + w));
    }
    u8 *sequence = table + TABLE;
    const u32 sequence_sizes[4] = {PARTS, 8, 8, 16};
    header(sequence, 24, sequence_sizes, 4);
    u8 *parts = sequence + 24;
    const u32 parts_sizes[1] = {PART};
    header(parts, 16, parts_sizes, 1);
    u8 *part = parts + 16;
    const u32 part_sizes[5] = {48, 24, 32, 24, 8};
    header(part, 32, part_sizes, 5);
    leaf(part + 32, 12, 3, 100);
    leaf(part + 32 + 48, 4, 3, 200);
    leaf(part + 32 + 48 + 24, 12, 2, 300);
    leaf(part + 32 + 48 + 24 + 32, 4, 3, 400);
    u8 *blocks = sequence + 24 + PARTS;
    be32(blocks, 0); be32(blocks + 4, 0);          /* a: stride 0, count 0 */
    be32(blocks + 8, 0); be32(blocks + 12, 0);     /* b */
    leaf(blocks + 16, 8, 1, 500);                  /* c: one record of two f32 */
}
static u32 word(const u8 *ram, u32 at) { u32 value; memcpy(&value, ram + at, 4); return value; }
int main(void)
{
    const char *path = "n64c_cinema_track_test.rom";
    container(rom + BASE);
    FILE *file = fopen(path, "wb");
    CHECK(file && fwrite(rom, 1, sizeof rom, file) == sizeof rom && fclose(file) == 0);
    N64cConfig config = {.rom_path = path};
    n64c_init(&config);
    osCreateMesgQueue(&queue, messages, 4);
    CHECK(n64c_pi_register(BASE, BASE + SIZE, N64C_RES_GRAPH, program) == 0);
    u8 ram[SIZE];
    OSMesg message;
    CHECK(osPiStartDma(NULL, 0, OS_READ, BASE, ram, SIZE, &queue) == 0);
    CHECK(osRecvMesg(&queue, &message, OS_MESG_NOBLOCK) == 0);
    /* the index directory: Cache_RequestWordCountedResourcePinned / SetN64_LocatePackSection read count and offsets */
    CHECK(word(ram, 0) == 2 && word(ram, 4) == INDEX_HEADER && word(ram, 8) == INDEX_HEADER + TABLE);
    CHECK(word(ram, 12) == SIZE);
    /* Track_RequestTrackByKey: the entries follow the leaf's stride and count words, scanned for id8 == key */
    const s32 *entries = (const s32 *)(ram + INDEX_HEADER + 8);
    CHECK(word(ram, INDEX_HEADER) == RECORD && word(ram, INDEX_HEADER + 4) == COUNT);
    int found = -1;
    for (int i = 0; i < COUNT; i++)
        if (entries[i * 19 + 2] == KEY) { found = i; break; }
    CHECK(found == 1);
    CHECK(entries[0] == 7 && entries[19] == 8 && entries[1] == 3 && entries[3] == 2);
    for (int w = 4; w < 19; w++) CHECK((u32)entries[19 + w] == 0x3F800000u + (u32)(19 + w));
    /* Track_BuildTrackResourceSplines: SetN64_GetPackSection of the sequence, its parts and the part's four spline
     * sources, then the record blocks that SetN64_GetRecordBlockSize sizes */
    const u32 sequence = INDEX_HEADER + TABLE;
    CHECK(word(ram, sequence) == 4 && word(ram, sequence + 4) == 24 && word(ram, sequence + 8) == 24 + PARTS);
    CHECK(word(ram, sequence + 12) == 24 + PARTS + 8 && word(ram, sequence + 16) == 24 + PARTS + 16);
    CHECK(word(ram, sequence + 20) == SEQUENCE);
    const u32 parts = sequence + 24;
    CHECK(word(ram, parts) == 1 && word(ram, parts + 4) == 16 && word(ram, parts + 8) == PARTS);
    const u32 part = parts + 16;
    CHECK(word(ram, part) == 5 && word(ram, part + 4) == 32 && word(ram, part + 8) == 32 + 48);
    CHECK(word(ram, part + 24) == PART);
    CHECK(word(ram, part + 32) == 12 && word(ram, part + 36) == 3);                 /* p: stride 12, count 3 */
    for (u32 i = 0; i < 9; i++) CHECK(word(ram, part + 40 + 4 * i) == 0x3F800000u + 100 + i);
    CHECK(word(ram, part + 80) == 4 && word(ram, part + 84) == 3);                  /* q: stride 4, count 3 */
    for (u32 i = 0; i < 3; i++) CHECK(word(ram, part + 88 + 4 * i) == 0x3F800000u + 200 + i);
    CHECK(word(ram, part + 104) == 12 && word(ram, part + 108) == 2);               /* r */
    CHECK(word(ram, part + 112) == 0x3F800000u + 300 && word(ram, part + 132) == 0x3F800000u + 305);
    CHECK(word(ram, part + 136) == 4 && word(ram, part + 140) == 3);                /* s */
    CHECK(word(ram, part + 144) == 0x3F800000u + 400);
    const u32 blocks = sequence + 24 + PARTS;
    CHECK(word(ram, blocks) == 0 && word(ram, blocks + 4) == 0 && word(ram, blocks + 8) == 0 && word(ram, blocks + 12) == 0);
    CHECK(word(ram, blocks + 16) == 8 && word(ram, blocks + 20) == 1);              /* c: stride 8, count 1 */
    CHECK(word(ram, blocks + 24) == 0x3F800000u + 500 && word(ram, blocks + 28) == 0x3F800000u + 501);
    n64c_pi_close();
    CHECK(remove(path) == 0);
    puts("PASS cinema_track");
    return 0;
}
