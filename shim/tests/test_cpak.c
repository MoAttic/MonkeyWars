/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Controller Pak: the card image, its serial-bus packets (address and data CRCs) and the file system over it,
 * including that a card persists in its file across runs and a damaged file is refused. */
#include "../n64c_os.h"
#include "../../code/input/native_cont.h"
#include "../../code/input/native_cpak.h"
#include "../../code/input/native_pfs.h"
#include "../../code/input/native_si.h"
#include "../core/n64c_memory.h"
#include "../core/n64c_internal.h"
#include <stdio.h>
#include <string.h>
static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)
static const char *path = "n64c_test_cpak.mpk";
/* One serial transaction: the packet the game builds for the SI, run through the raw DMA entry. */
static int exchange(u8 *packet)
{
    OSMesgQueue mq; OSMesg buf[4];
    osCreateMesgQueue(&mq, buf, 4);
    osSetEventMesg(OS_EVENT_SI, &mq, (OSMesg){0});
    if (__osSiRawStartDma(OS_WRITE, packet) != 0)
        return -1;
    return __osSiRawStartDma(OS_READ, packet);
}
static void field(u16 block, u8 *hi, u8 *lo)
{
    u16 f = (u16)((block << 5) | native_cpak_address_crc(block));
    *hi = (u8)(f >> 8); *lo = (u8)f;
}
static u64 fnv(const u8 *p, size_t n)
{
    u64 h = 1469598103934665603ull;
    while (n--) { h ^= *p++; h *= 1099511628211ull; }
    return h;
}
#ifdef TEST_PAK_GAME_ENTRY
extern s32 Pfs_ReadWriteFile(OSPfs *, s32, s32, s32, s32, void *);
static void controller_record(void)
{
    /* SHAREDPLAYER.H struct Saved, filled by Snapshot_CheckStatusPrompt and saved by
     * Snapshot_SaveControllerRecord: four u16 settings, flags, padding, eight name bytes,
     * then Note_Crc32(record, 20, 4). Note_CreateAndWriteNote pads the 24-byte record to a 256-byte page. */
    u8 note[256] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08,
                    0x01, 0, 0, 0, 'P', 'L', 'A', 'Y', 'E', 'R', '1', 0,
                    0x17, 0x88, 0x46, 0x33};
    u8 back[256] = {0}, name[16] = "CONTROLLER", ext[4] = "A";
    N64cConfig cfg = {.pak_path = path};
    OSMesgQueue mq; OSMesg messages[4]; OSPfs pfs; s32 file = -1;
    n64c_init(&cfg);
    osCreateMesgQueue(&mq, messages, 4);
    CHECK(osPfsInitPak(&mq, &pfs, 0) == 0);
    CHECK(osPfsAllocateFile(&pfs, 0x3031, 0x4E525745, name, ext, sizeof(note), &file) == 0);
    CHECK(Pfs_ReadWriteFile(&pfs, file, 1, 0, sizeof(note), note) == 0);
    CHECK(Pfs_ReadWriteFile(&pfs, file, 0, 0, sizeof(back), back) == 0);
    CHECK(memcmp(note, back, sizeof(note)) == 0);
    CHECK(IN_PakDeleteFile(&pfs, 0x3031, 0x4E525745, name, ext) == 0);
    n64c_shutdown();
    printf("controller_record roundtrip passed\n");
}
#endif
/* The handle names its message queue by the guest address of the queue, the word the 32 bit build stores, so the guest RAM of
 * the two builds holds the same word there. A queue outside guest RAM still binds, by an index no guest address equals. */
static void pfs_queue_word(void)
{
    N64cConfig cfg = {.pak_path = path};
    OSMesg buf[4];
    OSPfs pfs, other;
    OSMesgQueue host_mq;
    OSMesgQueue *mq;
    u32 word;
    N64cMemoryConfig memory = {0x400000, 0x1000, 48681812};
    n64c_init(&cfg);
    n64c_pi_open("/dev/zero");
    CHECK(n64c_memory_open(&memory));
    mq = n64c_memory_ram(0x00100000u, sizeof *mq);
    CHECK(mq != NULL);
    osCreateMesgQueue(mq, buf, 4);
    (void)native_motor_init(mq, &pfs, 0); /* the slot answer is no part of this test: the handle is bound before any packet */
    word = n64c_guest_word(mq);
#if __SIZEOF_POINTER__ > 4
    CHECK(pfs.queue == word && word >= 0x80000000u);
#else
    CHECK((u32)(uintptr_t)pfs.queue == word);
#endif
    osCreateMesgQueue(&host_mq, buf, 4);
    (void)native_motor_init(&host_mq, &other, 0);
#if __SIZEOF_POINTER__ > 4
    CHECK(other.queue != 0 && other.queue < 0x80000000u);
#endif
    n64c_memory_close();
    n64c_shutdown();
}
static void run(void)
{
    N64cConfig cfg = {.pak_path = path};
    OSMesgQueue mq; OSMesg buf[4];
    OSPfs pfs;
    OSPfsState st;
    u8 name[16] = "SAVE ONE", ext[4] = "ABC", data[256], back[256];
    s32 file = -1, free_bytes = 0;
    n64c_init(&cfg);
    osCreateMesgQueue(&mq, buf, 4);
    CHECK(native_cont_pak_present(0));
    /* the formatted card reads as a free card with 123 data pages */
    CHECK(osPfsInitPak(&mq, &pfs, 0) == 0);
    CHECK(osPfsFreeBlocks(&pfs, &free_bytes) == 0 && free_bytes == 123 * 256);
    CHECK(osPfsFileState(&pfs, 0, &st) == PFS_ERR_INVALID);
    CHECK(IN_PakFindFile(&pfs, 0x3031, 0x4E525745, name, ext, &file) == PFS_ERR_INVALID);
    for (int i = 0; i < 256; i++) data[i] = (u8)(i * 7 + 1);
    CHECK(osPfsAllocateFile(&pfs, 0x3031, 0x4E525745, name, ext, 100, &file) == PFS_ERR_INVALID); /* not whole blocks */
    CHECK(osPfsAllocateFile(&pfs, 0x3031, 0x4E525745, name, ext, 512, &file) == 0 && file == 0);
    CHECK(osPfsAllocateFile(&pfs, 0x3031, 0x4E525745, name, ext, 512, &file) == PFS_ERR_EXIST);
    CHECK(osPfsFreeBlocks(&pfs, &free_bytes) == 0 && free_bytes == 121 * 256);
    CHECK(osPfsFileState(&pfs, 0, &st) == 0 && st.file_size == 512 && st.game_code == 0x4E525745 &&
          st.company_code == 0x3031 && !memcmp(st.game_name, name, 16) && !memcmp(st.ext_name, ext, 4));
    CHECK(IN_PakReadWriteFile(&pfs, file, 1, 256, 256, data) == 0);
    CHECK(IN_PakReadWriteFile(&pfs, file, 0, 256, 256, back) == 0 && !memcmp(data, back, 256));
    CHECK(IN_PakReadWriteFile(&pfs, file, 0, 0, 256, back) == 0 && back[0] == 0 && back[255] == 0); /* new pages are zero */
    CHECK(IN_PakReadWriteFile(&pfs, file, 1, 480, 64, data) == PFS_ERR_INVALID);                      /* past the end */
    CHECK(IN_PakReadWriteFile(&pfs, file, 1, 16, 32, data) == PFS_ERR_INVALID);                       /* unaligned */
    CHECK(osPfsAllocateFile(&pfs, 1, 2, (u8 *)"BIG", NULL, 123 * 256, &file) == PFS_ERR_DATA_FULL);
    CHECK(osPfsAllocateFile(&pfs, 1, 2, (u8 *)"BIG", NULL, 121 * 256, &file) == 0 && file == 1);
    CHECK(IN_PakDeleteFile(&pfs, 1, 2, (u8 *)"BIG", NULL) == 0);
    CHECK(IN_PakFindFile(&pfs, 1, 2, (u8 *)"BIG", NULL, &file) == PFS_ERR_INVALID);
    for (unsigned i = 0; i < 16; i++) { /* the note table fills before the pages do */
        u8 n[16] = {0};
        n[0] = (u8)('a' + i);
        s32 r = osPfsAllocateFile(&pfs, 5, 6, n, NULL, 32, &file);
        CHECK(i < 15 ? r == 0 : r == PFS_ERR_DIR_FULL);
    }
    n64c_shutdown();
    /* the card is the file: a new run finds the same files */
    n64c_init(&cfg);
    CHECK(osPfsInitPak(&mq, &pfs, 0) == 0);
    CHECK(IN_PakFindFile(&pfs, 0x3031, 0x4E525745, name, ext, &file) == 0 && file == 0);
    CHECK(IN_PakReadWriteFile(&pfs, file, 0, 256, 256, back) == 0 && !memcmp(data, back, 256));
    n64c_shutdown();
}
/* Canonical raw 32 KiB Controller Pak (.mpk) roundtrip across all five cartridge regions (US v1.1, US v1.0, EU, EU-X,
 * DE) plus clean unplugged (--cpak off) reporting. */
static void five_regions_roundtrip(void)
{
    static const struct {
        u32 game_code;
        const char *ext;
        u8 seed;
    } regions[5] = {
        {0x4E525745u, "A", 0x11}, /* us-rev1: NRWE */
        {0x4E525745u, "B", 0x22}, /* us:      NRWE */
        {0x4E525750u, "A", 0x33}, /* eu:      NRWP */
        {0x4E525758u, "A", 0x44}, /* eu-x:    NRWX */
        {0x4E525744u, "A", 0x55}, /* de:      NRWD */
    };
    const char *reg_path = "n64c_test_cpak_regions.mpk";
    N64cConfig cfg = {.pak_path = reg_path};
    OSMesgQueue mq;
    OSMesg buf[4];
    OSPfs pfs;
    OSPfsState st;
    u8 name[16] = "RAGE WARS";
    u8 payload[7 * 256], back[7 * 256], disk[NATIVE_CPAK_BYTES];
    s32 file = -1;
    FILE *f;

    remove(reg_path);
    n64c_init(&cfg);
    osCreateMesgQueue(&mq, buf, 4);
    CHECK(osPfsInitPak(&mq, &pfs, 0) == 0);
    for (unsigned r = 0; r < 5; r++) {
        u8 ext[4] = {0};
        ext[0] = (u8)regions[r].ext[0];
        for (size_t i = 0; i < sizeof payload; i++)
            payload[i] = (u8)(regions[r].seed ^ (i * 13u + r));
        CHECK(osPfsAllocateFile(&pfs, 0x3531, regions[r].game_code, name, ext, sizeof payload, &file) == 0);
        CHECK(IN_PakReadWriteFile(&pfs, file, 1, 0, sizeof payload, payload) == 0);
    }
    n64c_shutdown();

    /* On disk, the image is an exact raw 32 KiB N64 Controller Pak with valid ID blocks and mirrored index table. */
    f = fopen(reg_path, "rb");
    CHECK(f != NULL && fread(disk, 1, sizeof disk, f) == sizeof disk && fgetc(f) == EOF);
    if (f)
        fclose(f);
    CHECK(native_cpak_id_ok(disk + 0x20) && native_cpak_id_ok(disk + 0x60) && native_cpak_id_ok(disk + 0x80) &&
          native_cpak_id_ok(disk + 0xC0));
    CHECK(memcmp(disk + NATIVE_CPAK_PAGE, disk + 2 * NATIVE_CPAK_PAGE, NATIVE_CPAK_PAGE) == 0);

    /* Reopen in a fresh session and verify all five regions' notes read back byte-for-byte. */
    n64c_init(&cfg);
    osCreateMesgQueue(&mq, buf, 4);
    CHECK(osPfsInitPak(&mq, &pfs, 0) == 0);
    for (unsigned r = 0; r < 5; r++) {
        u8 ext[4] = {0};
        ext[0] = (u8)regions[r].ext[0];
        for (size_t i = 0; i < sizeof payload; i++)
            payload[i] = (u8)(regions[r].seed ^ (i * 13u + r));
        memset(back, 0, sizeof back);
        CHECK(IN_PakFindFile(&pfs, 0x3531, regions[r].game_code, name, ext, &file) == 0);
        CHECK(osPfsFileState(&pfs, file, &st) == 0 && st.file_size == sizeof payload &&
              st.company_code == 0x3531 && st.game_code == regions[r].game_code);
        CHECK(IN_PakReadWriteFile(&pfs, file, 0, 0, sizeof back, back) == 0);
        CHECK(memcmp(payload, back, sizeof payload) == 0);
    }
    n64c_shutdown();
    remove(reg_path);

    /* Unplugged Controller Pak (--cpak off -> pak_path NULL) leaves the slot empty cleanly with no side-channel save. */
    {
        N64cConfig off_cfg = {.pak_path = NULL};
        n64c_init(&off_cfg);
        CHECK(!native_cont_pak_present(0));
        osCreateMesgQueue(&mq, buf, 4);
        osSetEventMesg(OS_EVENT_SI, &mq, (OSMesg){0});
        memset(&pfs, 0, sizeof pfs);
        CHECK(osPfsInitPak(&mq, &pfs, 0) == PFS_ERR_NOPACK);
        n64c_shutdown();
    }
}
/* A DexDrive .n64 container (synthetic header, no third party data) loads as its 32 KiB card and saves back with its
 * 4160 byte header in front; a truncated one is refused and a raw .mpk stays exactly 32 KiB. */
static void dexdrive(void)
{
    static u8 file[NATIVE_CPAK_DEX_BYTES], back[NATIVE_CPAK_DEX_BYTES + 1];
    const char *dex_path = "n64c_test_cpak_dex.n64";
    N64cConfig cfg = {.pak_path = dex_path};
    OSMesgQueue mq; OSMesg buf[4]; OSPfs pfs; OSPfsState st;
    u8 name[16] = "DEXNOTE", ext[4] = {'A'}, payload[3 * 256], got[3 * 256];
    s32 n = -1;
    size_t len;
    FILE *f;

    memset(file, 0xA5, NATIVE_CPAK_DEX_HEADER);
    memcpy(file, NATIVE_CPAK_DEX_MAGIC, NATIVE_CPAK_DEX_MAGIC_BYTES);
    for (unsigned i = NATIVE_CPAK_DEX_MAGIC_BYTES; i < NATIVE_CPAK_DEX_HEADER; i++)
        file[i] = (u8)(i * 7u + 3u);
    native_cpak_format(file + NATIVE_CPAK_DEX_HEADER);
    f = fopen(dex_path, "wb"); fwrite(file, 1, sizeof file, f); fclose(f);

    n64c_init(&cfg);
    CHECK(native_cont_pak_present(0));
    CHECK(!memcmp(native_cont_pak_image(0), file + NATIVE_CPAK_DEX_HEADER, NATIVE_CPAK_BYTES));
    osCreateMesgQueue(&mq, buf, 4);
    CHECK(osPfsInitPak(&mq, &pfs, 0) == 0);
    for (size_t i = 0; i < sizeof payload; i++)
        payload[i] = (u8)(i * 11u + 5u);
    CHECK(osPfsAllocateFile(&pfs, 0x3531, 0x4E525745, name, ext, sizeof payload, &n) == 0);
    CHECK(IN_PakReadWriteFile(&pfs, n, 1, 0, sizeof payload, payload) == 0);
    n64c_shutdown();

    f = fopen(dex_path, "rb");
    len = f ? fread(back, 1, sizeof back, f) : 0;
    if (f)
        fclose(f);
    CHECK(len == NATIVE_CPAK_DEX_BYTES);
    CHECK(!memcmp(back, file, NATIVE_CPAK_DEX_HEADER));
    CHECK(memcmp(back + NATIVE_CPAK_DEX_HEADER, file + NATIVE_CPAK_DEX_HEADER, NATIVE_CPAK_BYTES) != 0);
    CHECK(native_cpak_id_ok(back + NATIVE_CPAK_DEX_HEADER + 0x20));

    n64c_init(&cfg);
    osCreateMesgQueue(&mq, buf, 4);
    CHECK(osPfsInitPak(&mq, &pfs, 0) == 0);
    CHECK(IN_PakFindFile(&pfs, 0x3531, 0x4E525745, name, ext, &n) == 0);
    CHECK(osPfsFileState(&pfs, n, &st) == 0 && st.file_size == sizeof payload);
    CHECK(IN_PakReadWriteFile(&pfs, n, 0, 0, sizeof got, got) == 0 && !memcmp(got, payload, sizeof got));
    n64c_shutdown();

    /* the magic with a wrong total size is not a card */
    f = fopen(dex_path, "wb"); fwrite(file, 1, sizeof file - 1, f); fclose(f);
    n64c_init(&cfg);
    CHECK(!native_cont_pak_present(0));
    n64c_shutdown();
    remove(dex_path);
}
static void serial(void)
{
    N64cConfig cfg = {.pak_path = path};
    u8 packet[64], block[32], hi, lo;
    n64c_init(&cfg);
    /* controller status: a card is announced */
    memset(packet, 0, sizeof packet);
    packet[0] = 1; packet[1] = 3; packet[2] = 0; packet[6] = 0xFE; packet[63] = 1;
    CHECK(exchange(packet) == 0 && packet[3] == 5 && packet[4] == 0 && packet[5] == 1);
    /* write a block to the card, read it back */
    for (int i = 0; i < 32; i++) block[i] = (u8)(0x40 + i);
    field(0x20, &hi, &lo);
    memset(packet, 0, sizeof packet);
    packet[0] = 35; packet[1] = 1; packet[2] = 3; packet[3] = hi; packet[4] = lo;
    memcpy(packet + 5, block, 32); packet[38] = 0xFE; packet[63] = 1;
    CHECK(exchange(packet) == 0 && packet[37] == native_cpak_data_crc(block));
    memset(packet, 0, sizeof packet);
    packet[0] = 3; packet[1] = 33; packet[2] = 2; packet[3] = hi; packet[4] = lo; packet[38] = 0xFE; packet[63] = 1;
    CHECK(exchange(packet) == 0 && !memcmp(packet + 5, block, 32) && packet[37] == native_cpak_data_crc(block));
    /* a wrong address CRC is a failed transfer: the data CRC does not match */
    memset(packet, 0, sizeof packet);
    packet[0] = 3; packet[1] = 33; packet[2] = 2; packet[3] = hi; packet[4] = (u8)(lo ^ 1); packet[38] = 0xFE; packet[63] = 1;
    CHECK(exchange(packet) == 0 && packet[37] != native_cpak_data_crc(packet + 5));
    /* the accessory area answers zeros and takes writes without effect */
    field(0x400, &hi, &lo);
    CHECK(hi == 0x80 && lo == 0x01); /* the well-known address of the accessory control block */
    memset(packet, 0, sizeof packet);
    packet[0] = 3; packet[1] = 33; packet[2] = 2; packet[3] = hi; packet[4] = lo; packet[38] = 0xFE; packet[63] = 1;
    CHECK(exchange(packet) == 0 && packet[5] == 0 && packet[36] == 0 && packet[37] == native_cpak_data_crc(packet + 5));
    n64c_shutdown();
}
int main(void)
{
    u8 image[NATIVE_CPAK_BYTES], image2[NATIVE_CPAK_BYTES];
    FILE *f;
    remove(path);
    /* a fresh card is always the same bytes (replays start from identical images) and is internally consistent */
    native_cpak_format(image);
    native_cpak_format(image2);
    CHECK(!memcmp(image, image2, sizeof image) && native_cpak_id_ok(image + 0x20) && native_cpak_id_ok(image + 0xC0));
    CHECK(!memcmp(image + 0x100, image + 0x200, 0x100));
    CHECK(fnv(image, sizeof image) == 0x5731d45387193563ull); /* the same constant tests/test_tas.py holds */
#ifdef TEST_PAK_GAME_ENTRY
    controller_record();
#endif
    run();
    five_regions_roundtrip();
    dexdrive();
    pfs_queue_word();
    serial();
    /* a file that is not a whole card is refused; the slot stays empty */
    f = fopen(path, "wb"); fputs("short", f); fclose(f);
    {
        N64cConfig cfg = {.pak_path = path};
        n64c_init(&cfg);
        CHECK(!native_cont_pak_present(0));
        /* wave 6 R3: the cartridge's osPfsInitPak asks the status first; an empty slot leaves the handle untouched
         * (w6 dump poll 22: queue +4 and activebank +0x65 stay 0 on the oracle, the port had bound them) */
        OSMesgQueue mq; OSMesg messages[4]; OSPfs pfs;
        osCreateMesgQueue(&mq, messages, 4);
        osSetEventMesg(OS_EVENT_SI, &mq, (OSMesg){0});
        memset(&pfs, 0, sizeof pfs);
        CHECK(osPfsInitPak(&mq, &pfs, 0) == PFS_ERR_NOPACK);
        CHECK(!pfs.queue && pfs.channel == 0 && pfs.activebank == 0 && pfs.status == 0);
        n64c_shutdown();
    }
    remove(path);
    if (fails) { printf("%d failures\n", fails); return 1; }
    printf("test_cpak ok\n");
    return 0;
}
