/* SPDX-License-Identifier: GPL-3.0-or-later */
/* native_pfs: Controller Pak file system and Rumble Pak, over the card image in the slot (native_cpak.h for the
 * layout). With no card in the slot every call answers what the hardware reports then:
 *  - an empty slot answers PFS_ERR_NOPACK to the probe, exactly as the hardware reports an empty slot;
 *  - every file call on a handle that never initialised answers PFS_ERR_INVALID, the documented result;
 *  - a memory-only card answers PFS_ERR_DEVICE to native_motor_init; host haptics supply the Rumble Pak.
 * Files are chains of 256-byte pages named by the index table; a note names a file by company code, game code,
 * game name and extension. The card is the user's save: nothing is ever invented. */
#include <stdint.h>
#include "native_pfs.h"
#include "native_cpak.h"
#include "native_si.h"
#include "../../shim/core/n64c_memory.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if __SIZEOF_POINTER__ > 4
/* The game keeps few message queues outside guest RAM, one per controller pak channel it opens. */
enum { PFS_HOST_QUEUES = 32 };
static OSMesgQueue *pfs_queues[PFS_HOST_QUEUES];
static int pfs_queue_count;
static uint32_t pfs_queue_token(OSMesgQueue *mq)
{
    uint32_t guest;
    if (!mq) return 0;
    /* A queue in guest RAM is named by its guest address, the word the 32 bit build stores, so the handle holds the same word
     * on both. A queue outside guest RAM (a host stack object) gets a small index, which no guest address can equal. */
    if (n64c_host_to_guest(mq, 0, &guest)) return guest;
    for (int i = 0; i < pfs_queue_count; i++)
        if (pfs_queues[i] == mq) return (uint32_t)(i + 1);
    if (pfs_queue_count >= PFS_HOST_QUEUES) {
        fprintf(stderr, "native_pfs: host message queue %d has no token\n", PFS_HOST_QUEUES + 1);
        abort();
    }
    pfs_queues[pfs_queue_count++] = mq;
    return (uint32_t)pfs_queue_count;
}
static OSMesgQueue *pfs_queue_get(const OSPfs *pfs)
{
    if (!pfs || pfs->queue == 0) return NULL;
    if (pfs->queue >= N64C_GUEST_KSEG0) return guest_pointer(pfs->queue);
    if (pfs->queue > (uint32_t)pfs_queue_count) return NULL;
    return pfs_queues[pfs->queue - 1];
}
void native_pfs_set_queue(OSPfs *pfs, OSMesgQueue *mq)
{
    if (pfs) pfs->queue = pfs_queue_token(mq);
}
#endif
static void bind(OSPfs *pfs, OSMesgQueue *mq, int channel)
{
#if __SIZEOF_POINTER__ > 4
    pfs->queue = pfs_queue_token(mq);
#else
    pfs->queue = mq;
#endif
    pfs->channel = channel;
    pfs->activebank = 0xFF;
    pfs->status = 0;
}
/* libultra's one-channel status request: one exchange on the bus, then the slot's state. */
int32_t __osPfsGetStatus(OSMesgQueue *mq, int channel)
{
    if (channel < 0 || channel >= MAXCONTROLLERS)
        return PFS_ERR_NOPACK;
    native_cont_channel_exchange(mq, channel);
    return native_cont_pak_present(channel) ? 0 : PFS_ERR_NOPACK;
}
static uint16_t get16(const uint8_t *p) { return (uint16_t)((p[0] << 8) | p[1]); }
static uint32_t get32(const uint8_t *p) { return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3]; }
static void put16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void put32(uint8_t *p, uint32_t v) { put16(p, (uint16_t)(v >> 16)); put16(p + 2, (uint16_t)v); }
#define INDEX(img) ((img) + NATIVE_CPAK_PAGE)
#define NOTE(img, n) ((img) + 3 * NATIVE_CPAK_PAGE + (n) * NATIVE_CPAK_NOTE_BYTES)
/* Note: game code uint32_t @0, company uint16_t @4, first page uint16_t @6, status @8, extension @0xC (4), name @0x10 (16). */
static int note_used(const uint8_t *note)
{
    uint16_t first = get16(note + 6);
    return first >= NATIVE_CPAK_FIRST_DATA_PAGE && first < NATIVE_CPAK_PAGES;
}
static uint8_t *card(const OSPfs *pfs) { return native_cont_pak_image(pfs->channel); }
/* ---- Bus time ----
 * libultra's pfs reaches the card one 32-byte block at a time, each block one accessory packet on the serial bus
 * (__osContRamRead, __osContRamWrite). The port's pfs works on the card image directly, so each call charges the
 * packets the ROM's pfs sends for it, in its shape: the id check reads block 1, a bank select writes block 0x400, a
 * directory note is one block, an inode page read is 8 blocks then its 8-block backup written back, an inode page write
 * is 8 blocks and 8 backups, and a page cleared (allocate) or summed (delete) is a bank select, 8 blocks and a bank
 * select. A standard card has one bank. The packet time is the Joybus rule of native_cont.c. */
enum { PK_ID = 1, PK_INODE = 16, PK_PAGE = 10 };
static int packets(const OSPfs *pfs, unsigned n)
{
#if __SIZEOF_POINTER__ > 4
    OSMesgQueue *mq = pfs_queue_get(pfs);
#else
    OSMesgQueue *mq = pfs->queue;
#endif
    while (n--)
        if (!native_cont_accessory(mq, pfs->channel))
            return 0;
    return 1;
}
/* libultra names a note in use by a nonzero company and game code. */
static int note_named(const uint8_t *note) { return get16(note + 4) != 0 && get32(note) != 0; }
static int page_valid(unsigned page) { return page >= NATIVE_CPAK_FIRST_DATA_PAGE && page < NATIVE_CPAK_PAGES; }
/* The link a file's chain ends on: NATIVE_CPAK_INDEX_END for a sound chain, anything else for a damaged one. */
static unsigned chain_end(const uint8_t *image, unsigned page)
{
    for (unsigned steps = 0; page_valid(page) && steps <= NATIVE_CPAK_PAGES; steps++)
        page = get16(INDEX(image) + page * 2);
    return page;
}
/* osPfsChecker, run by osPfsInitPak: the id check; the inode page read for the cache; one pass over the notes, each
 * named note walking its chain (an inode page read, plus the cache's first read once) and a damaged or half-named note
 * cleared and written; a second pass over the notes; the inode page read and rewritten. */
static unsigned checker_packets(const uint8_t *image)
{
    unsigned n = PK_ID + PK_INODE + NATIVE_CPAK_NOTES, walked = 0;
    for (unsigned i = 0; i < NATIVE_CPAK_NOTES; i++) {
        const uint8_t *note = NOTE(image, i);
        unsigned first = get16(note + 6);
        if (note_named(note)) {
            if (page_valid(first)) {
                n += PK_INODE;
                walked = 1;
            }
            n += chain_end(image, first) != NATIVE_CPAK_INDEX_END;
        } else {
            n += get16(note + 4) != 0 || get32(note) != 0;
        }
    }
    return n + walked * PK_INODE + NATIVE_CPAK_NOTES + 2 * PK_INODE;
}
/* osPfsFindFile: the id check, then the notes up to the match, all of them on a miss. A null name or extension
 * matches any. */
static unsigned find_packets(const uint8_t *image, uint16_t company, uint32_t game, const uint8_t *name, const uint8_t *ext)
{
    for (unsigned i = 0; i < NATIVE_CPAK_NOTES; i++) {
        const uint8_t *note = NOTE(image, i);
        if (get16(note + 4) == company && get32(note) == game && (!name || !memcmp(note + 0x10, name, 16)) &&
            (!ext || !memcmp(note + 0xC, ext, 4)))
            return PK_ID + i + 1;
    }
    return PK_ID + NATIVE_CPAK_NOTES;
}
/* A handle that never reached PFS_INITIALIZED cannot name files (no packet); a card that left the slot answers NOPACK
 * to the id check. */
static int32_t usable(const OSPfs *pfs, uint8_t **image)
{
    if (!(pfs->status & PFS_INITIALIZED))
        return PFS_ERR_INVALID;
    *image = card(pfs);
    if (*image)
        return 0;
    packets(pfs, PK_ID);
    return PFS_ERR_NOPACK;
}
/* Write the index tables and the changed range back to the file. */
static int32_t commit(uint8_t *image, uint32_t offset, uint32_t length)
{
    native_cpak_index_seal(image);
    if (native_cont_pak_commit(NATIVE_CPAK_PAGE, 2 * NATIVE_CPAK_PAGE) != 0)
        return PFS_ERR_CONTRFAIL;
    if (length && native_cont_pak_commit(offset, length) != 0)
        return PFS_ERR_CONTRFAIL;
    return 0;
}
static int id_block(const uint8_t *image)
{
    static const unsigned at[4] = {0x20, 0x60, 0x80, 0xC0};
    for (int i = 0; i < 4; i++)
        if (native_cpak_id_ok(image + at[i]))
            return (int)at[i];
    return -1;
}
/* The index table is trusted only when its checksum holds; page 2 is a second copy. */
static int index_ok(const uint8_t *table)
{
    uint8_t sum = 0;
    for (unsigned i = NATIVE_CPAK_FIRST_DATA_PAGE; i < NATIVE_CPAK_PAGES; i++)
        sum = (uint8_t)(sum + table[i * 2 + 1]);
    return table[0] == 0 && table[1] == sum;
}
int32_t osPfsInitPak(OSMesgQueue *mq, OSPfs *pfs, int channel)
{
    int32_t ret;
    uint8_t *image;
    int id;
    /* The cartridge's osPfsInitPak (us-rev1 0x80447BB0) asks the slot's status first and stores queue, channel,
     * status 0 and activebank 0 only when a pak answers: an empty slot leaves the handle as it was (w6 dump poll 22:
     * g_controllerPakFileSystems+4 and +0x65 stay 0 on the oracle). */
    ret = __osPfsGetStatus(mq, channel);
    if (ret != 0)
        return ret;
    bind(pfs, mq, channel);
    pfs->activebank = 0;
    image = card(pfs);
    if (!image)
        return PFS_ERR_NOPACK;
    packets(pfs, 1 + PK_ID); /* bank 0 selected, the id block read */
    id = id_block(image);
    if (id < 0)
        return PFS_ERR_ID_FATAL;
    if (!index_ok(INDEX(image))) {
        if (!index_ok(INDEX(image) + NATIVE_CPAK_PAGE))
            return PFS_ERR_INCONSISTENT;
        memcpy(INDEX(image), INDEX(image) + NATIVE_CPAK_PAGE, NATIVE_CPAK_PAGE); /* repair from the copy */
        if (commit(image, 0, 0) != 0)
            return PFS_ERR_CONTRFAIL;
    }
    packets(pfs, 1 + checker_packets(image)); /* the label block, then osPfsChecker */
    memcpy(pfs->id, image + id, 32);
    memcpy(pfs->label, image + 0xE0, 32);
    pfs->version = image[id + 0x1B];
    pfs->banks = image[id + 0x1A];
    pfs->activebank = 0;
    pfs->inode_table = 1;
    pfs->minode_table = 2;
    pfs->dir_table = 3;
    pfs->dir_size = NATIVE_CPAK_NOTES;
    pfs->inode_start_page = NATIVE_CPAK_FIRST_DATA_PAGE;
    pfs->status = PFS_INITIALIZED;
    return 0;
}
static unsigned count_free(const uint8_t *image)
{
    unsigned n = 0;
    for (unsigned i = NATIVE_CPAK_FIRST_DATA_PAGE; i < NATIVE_CPAK_PAGES; i++)
        n += get16(INDEX(image) + i * 2) == NATIVE_CPAK_INDEX_FREE;
    return n;
}
/* Pages of a file, following the chain; stops on a damaged chain (loop or out-of-range link). */
static unsigned chain_length(const uint8_t *image, unsigned first)
{
    unsigned n = 0, page = first;
    while (page >= NATIVE_CPAK_FIRST_DATA_PAGE && page < NATIVE_CPAK_PAGES && n <= NATIVE_CPAK_PAGES) {
        n++;
        page = get16(INDEX(image) + page * 2);
    }
    return n;
}
int32_t osPfsFileState(OSPfs *pfs, int file_no, OSPfsState *state)
{
    uint8_t *image;
    int32_t ret = usable(pfs, &image);
    if (ret)
        return ret;
    if (file_no < 0 || file_no >= (int)NATIVE_CPAK_NOTES)
        return PFS_ERR_INVALID;
    const uint8_t *note = NOTE(image, file_no);
    /* the id check and the note, then the inode page the chain is counted on */
    packets(pfs, PK_ID + 1 + (note_named(note) && page_valid(get16(note + 6)) ? PK_INODE : 0));
    if (!note_used(note))
        return PFS_ERR_INVALID;
    state->file_size = chain_length(image, get16(note + 6)) * NATIVE_CPAK_PAGE;
    state->game_code = get32(note);
    state->company_code = get16(note + 4);
    memcpy(state->ext_name, note + 0xC, 4);
    memcpy(state->game_name, note + 0x10, 16);
    return 0;
}
int32_t osPfsFreeBlocks(OSPfs *pfs, int32_t *bytes_not_used)
{
    uint8_t *image;
    int32_t ret = usable(pfs, &image);
    if (ret)
        return ret;
    packets(pfs, PK_ID + PK_INODE);
    *bytes_not_used = (int32_t)(count_free(image) * NATIVE_CPAK_PAGE);
    return 0;
}
/* The note of a file, -1 when there is none. A missing extension is four zero bytes. */
static int find_note(const uint8_t *image, uint16_t company, uint32_t game, const uint8_t *name, const uint8_t *ext)
{
    uint8_t n[16] = {0}, e[4] = {0};
    if (name)
        memcpy(n, name, 16);
    if (ext)
        memcpy(e, ext, 4);
    for (unsigned i = 0; i < NATIVE_CPAK_NOTES; i++) {
        const uint8_t *note = NOTE(image, i);
        if (note_used(note) && get16(note + 4) == company && get32(note) == game && !memcmp(note + 0x10, n, 16) &&
            !memcmp(note + 0xC, e, 4))
            return (int)i;
    }
    return -1;
}
int32_t osPfsFindFile(OSPfs *pfs, uint16_t company_code, uint32_t game_code, uint8_t *game_name, uint8_t *ext_name, int32_t *file_no)
{
    uint8_t *image;
    int32_t ret = usable(pfs, &image);
    if (ret)
        return ret;
    packets(pfs, find_packets(image, company_code, game_code, game_name, ext_name));
    int n = find_note(image, company_code, game_code, game_name, ext_name);
    if (n < 0)
        return PFS_ERR_INVALID;
    *file_no = n;
    return 0;
}
static void free_chain(uint8_t *image, unsigned first)
{
    unsigned page = first, steps = 0;
    while (page >= NATIVE_CPAK_FIRST_DATA_PAGE && page < NATIVE_CPAK_PAGES && steps++ < NATIVE_CPAK_PAGES) {
        unsigned next = get16(INDEX(image) + page * 2);
        put16(INDEX(image) + page * 2, NATIVE_CPAK_INDEX_FREE);
        page = next;
    }
}
int32_t osPfsDeleteFile(OSPfs *pfs, uint16_t company_code, uint32_t game_code, uint8_t *game_name, uint8_t *ext_name)
{
    uint8_t *image;
    int32_t ret = usable(pfs, &image);
    if (ret)
        return ret;
    int n = find_note(image, company_code, game_code, game_name, ext_name);
    /* the id check and the search; on a hit the note, the inode page read, each page summed, the inode page
     * rewritten and the note cleared */
    packets(pfs, PK_ID + find_packets(image, company_code, game_code, game_name, ext_name) +
                     (n < 0 ? 0 : 1 + 2 * PK_INODE + PK_PAGE * chain_length(image, get16(NOTE(image, n) + 6)) + 1));
    if (n < 0)
        return PFS_ERR_INVALID;
    free_chain(image, get16(NOTE(image, n) + 6));
    memset(NOTE(image, n), 0, NATIVE_CPAK_NOTE_BYTES);
    return commit(image, 3 * NATIVE_CPAK_PAGE, 2 * NATIVE_CPAK_PAGE);
}
int32_t osPfsAllocateFile(OSPfs *pfs, uint16_t company_code, uint32_t game_code, uint8_t *game_name, uint8_t *ext_name, int nbytes,
                      int32_t *file_no)
{
    uint8_t *image;
    int32_t ret = usable(pfs, &image);
    if (ret)
        return ret;
    if (nbytes <= 0 || nbytes % 32)
        return PFS_ERR_INVALID;
    /* the id check and the search for the name */
    packets(pfs, PK_ID + find_packets(image, company_code, game_code, game_name, ext_name));
    if (find_note(image, company_code, game_code, game_name, ext_name) >= 0)
        return PFS_ERR_EXIST;
    unsigned pages = ((unsigned)nbytes + NATIVE_CPAK_PAGE - 1) / NATIVE_CPAK_PAGE;
    packets(pfs, PK_ID + PK_INODE); /* osPfsFreeBlocks */
    if (pages > count_free(image))
        return PFS_ERR_DATA_FULL;
    /* the search for a free note; then the inode page read, each page cleared, the inode page written and the note */
    packets(pfs, find_packets(image, 0, 0, NULL, NULL) + 2 * PK_INODE + PK_PAGE * pages + 1);
    int slot = -1;
    for (unsigned i = 0; i < NATIVE_CPAK_NOTES && slot < 0; i++)
        if (!note_used(NOTE(image, i)))
            slot = (int)i;
    if (slot < 0)
        return PFS_ERR_DIR_FULL;
    unsigned prev = 0, first = 0, got = 0;
    for (unsigned p = NATIVE_CPAK_FIRST_DATA_PAGE; p < NATIVE_CPAK_PAGES && got < pages; p++) {
        if (get16(INDEX(image) + p * 2) != NATIVE_CPAK_INDEX_FREE)
            continue;
        if (prev)
            put16(INDEX(image) + prev * 2, (uint16_t)p);
        else
            first = p;
        memset(image + p * NATIVE_CPAK_PAGE, 0, NATIVE_CPAK_PAGE);
        put16(INDEX(image) + p * 2, NATIVE_CPAK_INDEX_END);
        prev = p;
        got++;
    }
    uint8_t *note = NOTE(image, slot);
    memset(note, 0, NATIVE_CPAK_NOTE_BYTES);
    put32(note, game_code);
    put16(note + 4, company_code);
    put16(note + 6, (uint16_t)first);
    note[8] = 2;
    if (ext_name)
        memcpy(note + 0xC, ext_name, 4);
    if (game_name)
        memcpy(note + 0x10, game_name, 16);
    *file_no = slot;
    ret = commit(image, 3 * NATIVE_CPAK_PAGE, 2 * NATIVE_CPAK_PAGE);
    if (ret == 0 && native_cont_pak_commit(NATIVE_CPAK_FIRST_DATA_PAGE * NATIVE_CPAK_PAGE,
                                         (NATIVE_CPAK_PAGES - NATIVE_CPAK_FIRST_DATA_PAGE) * NATIVE_CPAK_PAGE) != 0)
        ret = PFS_ERR_CONTRFAIL;
    return ret;
}
/* flag 0 reads, 1 writes; offset and size in bytes, both whole 32-byte blocks inside the file. */
int32_t osPfsReadWriteFile(OSPfs *pfs, int32_t file_no, uint8_t flag, int offset, int nbytes, uint8_t *buffer)
{
    uint8_t *image;
    int32_t ret = usable(pfs, &image);
    if (ret)
        return ret;
    if (file_no < 0 || file_no >= (int)NATIVE_CPAK_NOTES || !note_used(NOTE(image, file_no)) || offset < 0 ||
        nbytes <= 0 || offset % 32 || nbytes % 32 || !buffer)
        return PFS_ERR_INVALID;
    unsigned first = get16(NOTE(image, file_no) + 6), size = chain_length(image, first) * NATIVE_CPAK_PAGE;
    if ((unsigned)offset + (unsigned)nbytes > size)
        return PFS_ERR_INVALID;
    /* the id check and the note; the inode page read once the transfer leaves its first page; one packet per block;
     * a first write marks the note written */
    packets(pfs, PK_ID + 1 + ((unsigned)offset % NATIVE_CPAK_PAGE + (unsigned)nbytes > NATIVE_CPAK_PAGE ||
                                       (unsigned)offset >= NATIVE_CPAK_PAGE
                                   ? PK_INODE
                                   : 0) +
                     (unsigned)nbytes / 32 + (flag && !(NOTE(image, file_no)[8] & 2) ? 2 : 0));
    while (nbytes > 0) {
        unsigned skip = (unsigned)offset / NATIVE_CPAK_PAGE, page = first;
        while (skip--)
            page = get16(INDEX(image) + page * 2);
        unsigned at = page * NATIVE_CPAK_PAGE + (unsigned)offset % NATIVE_CPAK_PAGE;
        if (flag) {
            memcpy(image + at, buffer, 32);
            if (native_cont_pak_commit(at, 32) != 0)
                return PFS_ERR_CONTRFAIL;
        } else {
            memcpy(buffer, image + at, 32);
        }
        buffer += 32;
        offset += 32;
        nbytes -= 32;
    }
    return 0;
}
int32_t native_pfs_check_id(OSPfs *pfs)
{
    /* libultra's osPfsRepairId: bank 0 selected unless it is, the id block read, then the label block. The id area is
     * read through the slot: an empty slot answers NOPACK to the first packet. */
    unsigned select = pfs->activebank != 0;
    pfs->activebank = 0;
    if (!packets(pfs, select + PK_ID))
        return PFS_ERR_NOPACK;
    uint8_t *image = card(pfs);
    if (!image || id_block(image) < 0)
        return PFS_ERR_ID_FATAL;
    packets(pfs, 1);
    return 0;
}
/* ---- Rumble Pak ---- */
/* libultra's native_motor_init probes the accessory area with four packets: it writes 0xFE to 0x400 and reads it back, then
 * 0x80. A memory card ignores the area and answers zeros, so the probe ends with PFS_ERR_DEVICE; an empty slot or a
 * silent channel ends at the first packet with PFS_ERR_NOPACK. */
int32_t native_motor_init(OSMesgQueue *mq, OSPfs *pfs, int channel)
{
    bind(pfs, mq, channel);
    /* The cartridge's native_motor_init (us-rev1 0x802BD0A8, the libultra before __osPfsSelectBank) stores queue, channel,
     * status 0 and activebank 0x80 (sb 0x80, 0x65) on entry, before any packet: the Rumble Pak's bank, whatever the slot
     * answers. Later pfs calls read activebank (osPfsRepairId selects bank 0 unless it is 0). */
    pfs->activebank = 0x80;
    if (channel < 0 || channel >= MAXCONTROLLERS)
        return PFS_ERR_NOPACK;
    for (int i = 0; i < 4; i++)
        if (!native_cont_accessory(mq, channel))
            return PFS_ERR_NOPACK;
    return native_cont_rumble_present(channel) ? 0 : PFS_ERR_DEVICE;
}
/* A host without rumble accepts motor commands without an effect. SDL failures remain visible. */
int32_t native_motor_start(OSPfs *pfs)
{
    if (!pfs || pfs->channel < 0 || pfs->channel >= MAXCONTROLLERS) return PFS_ERR_INVALID;
    return native_cont_rumble(pfs->channel, 1) ? 0 : PFS_ERR_CONTRFAIL;
}
int32_t native_motor_stop(OSPfs *pfs)
{
    if (!pfs || pfs->channel < 0 || pfs->channel >= MAXCONTROLLERS) return PFS_ERR_INVALID;
    return native_cont_rumble(pfs->channel, 0) ? 0 : PFS_ERR_CONTRFAIL;
}
