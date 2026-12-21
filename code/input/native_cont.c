/* SPDX-License-Identifier: GPL-3.0-or-later */
/* native_cont: serial interface adapter. Controllers come from a port-supplied source (live device or recorded
 * input script); EEPROM and the Controller Pak are plain files. Absent files mean absent hardware, which is
 * what the oracle reports (no Pak). */
#include <stdint.h>
#include "../debug/native_prof.h"
#include "../../shim/core/n64c_internal.h"
#include "native_cont.h"
#include "../debug/native_hook.h"
#include "native_cpak.h"
#include "native_si.h"
#include "../debug/native_tas.h"
#include "../afile/native_afile.h"
#ifdef NATIVE_INPUT_SDL3
#include "native_input.h"
#endif
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

static NativeInputFn input_fn;
static void *input_user;
static NativePortFn presence_fn;
static void *presence_user;
static IN_PadState latched[MAXCONTROLLERS];
static uint8_t serial_packet[64];
static char eeprom_path[512], pak_path[512];
static int eeprom_present, eeprom_16k;
/* libultra's __osContLastCmd: the request the PIF holds. A command equal to it is not written again, only its answer is
 * read. A one-channel request (status of one port, accessory packet) carries its channel and address, so it is always
 * written and leaves CMD_ONE, which no all-port command equals. The reset command (native_cont_bus_reset) is always written too. */
enum { CMD_STATUS = 0x00, CMD_READ = 0x01, CMD_ONE = 0xFD, CMD_NONE = 0xFE, CMD_RESET = 0xFF };
static uint8_t last_cmd = CMD_NONE;
static int cont_initialized; /* libultra's __osContinitialized: the settle and SI exchange run once per boot */
static uint8_t pak_ram[NATIVE_CPAK_BYTES];
static int pak_ok;
static uint8_t pak_dex_header[NATIVE_CPAK_DEX_HEADER]; /* the DexDrive header the file came with, kept in front of every save */
static int pak_dex;                              /* the file is a DexDrive .n64 container */
static int pak_on(int channel);
static int pak_dirty;       /* the card in memory is newer than the file */
static unsigned pak_gen;    /* counts the changes to the card in memory */
static unsigned pak_sent;   /* the change the save in flight carries */
static NativeAFileJob *pak_job; /* the save the writer thread is making, if any */
static int pak_failing;     /* the last save failed and was reported */
static unsigned pak_failed; /* the change the failed save carried: the poll saves again only once the card moves past it */
/* The file is only ever replaced whole (native_afile_replace): the card is written to PATH.tmp in the same folder, flushed
 * to the disk (or the share), then renamed over PATH, and the folder is flushed. A save that stops anywhere leaves the
 * old file as it was. The poll never waits for that: the card is copied to the writer thread, which makes the save. */
/* Collect the save in flight. With wait it blocks until the save is done (the reset and the shutdown). Returns 1 while
 * the save is still running, else 0: a good save clears the dirty mark unless the card changed again meanwhile, and a
 * failed one keeps the card in memory and records which change it carried. */
static int pak_settle(int wait)
{
    if (!pak_job)
        return 0;
    int error = 0;
    int state;
    if (wait) {
        state = native_afile_wait(pak_job) == 0 ? 0 : -1;
        error = errno;
    } else
        state = native_afile_poll(pak_job, &error);
    if (state > 0)
        return 1;
    native_afile_release(pak_job);
    pak_job = NULL;
    if (state == 0) {
        if (pak_sent == pak_gen)
            pak_dirty = 0;
        if (pak_failing)
            fprintf(stderr, "n64c: the Controller Pak %s is saved again\n", pak_path);
        pak_failing = 0;
        return 0;
    }
    pak_failed = pak_sent;
    if (!pak_failing)
        fprintf(stderr, "n64c: the Controller Pak %s stays in memory and the save is tried again (%s)\n", pak_path,
                strerror(error));
    pak_failing = 1;
    return 0;
}
int native_cont_pak_save_due(int failing, unsigned gen, unsigned failed, int force)
{
    return force || !failing || gen != failed;
}
/* Save the card if it changed. The poll (force 0) hands the card to the writer thread and returns at once, -1 only while
 * the last save is failing. A forced flush (reset, shutdown) waits for the file. A failed save keeps the card in memory
 * and is saved again by the next poll after the card changes, and by every forced flush. A poll never repeats a save
 * that failed on the same card, so a share that is gone is not asked once a frame. The old file stays whole. */
int native_cont_pak_flush(int force)
{
    if (!pak_on(0))
        return 0;
    if (pak_settle(force))
        return pak_failing ? -1 : 0;
    if (!pak_dirty)
        return 0;
    if (!native_cont_pak_save_due(pak_failing, pak_gen, pak_failed, force))
        return -1;
    if (pak_dex) {
        /* the writer takes its own copy, so the joined file can sit in a static buffer */
        static uint8_t joined[NATIVE_CPAK_DEX_BYTES];
        memcpy(joined, pak_dex_header, NATIVE_CPAK_DEX_HEADER);
        memcpy(joined + NATIVE_CPAK_DEX_HEADER, pak_ram, sizeof pak_ram);
        pak_job = native_afile_submit(pak_path, joined, sizeof joined, NULL, 0, NATIVE_AFILE_UNCHECKED, native_afile_replace);
    } else
        pak_job = native_afile_submit(pak_path, pak_ram, sizeof pak_ram, NULL, 0, NATIVE_AFILE_UNCHECKED, native_afile_replace);
    pak_sent = pak_gen;
    if (!pak_job) /* no memory for the copy: the card stays dirty and the next poll tries again */
        return -1;
    if (!force)
        return pak_failing ? -1 : 0;
    (void)pak_settle(1);
    return pak_dirty ? -1 : 0;
}
/* The card in the slot is the file. A file that is not there (and only that) is a new card, formatted and saved at
 * once. An existing one must be a whole 32 KiB image or a whole DexDrive .n64 container (its 4160 byte header is kept
 * in front of the card on every save). Any other trouble, such as a share that answers with an error,
 * leaves the slot empty with the reason on stderr and the file untouched: it is never replaced by a blank card. */
static void pak_open(void)
{
    FILE *f = fopen(pak_path, "rb");
    if (f) {
        /* a raw .mpk is exactly 32 KiB; a DexDrive .n64 is its magic, a 4160 byte header and the same 32 KiB */
        static uint8_t file[NATIVE_CPAK_DEX_BYTES];
        size_t got = fread(file, 1, sizeof file, f);
        int more = fgetc(f);
        int bad = ferror(f);
        fclose(f);
        pak_dex = !bad && got == sizeof file && more == EOF &&
                  !memcmp(file, NATIVE_CPAK_DEX_MAGIC, NATIVE_CPAK_DEX_MAGIC_BYTES);
        if (pak_dex) {
            memcpy(pak_dex_header, file, NATIVE_CPAK_DEX_HEADER);
            memcpy(pak_ram, file + NATIVE_CPAK_DEX_HEADER, sizeof pak_ram);
            pak_ok = 1;
            return;
        }
        if (!bad && got == sizeof pak_ram && more == EOF)
            memcpy(pak_ram, file, sizeof pak_ram);
        if (bad || got != sizeof pak_ram || more != EOF) {
            fprintf(stderr, bad ? "n64c: cannot read the Controller Pak %s; the slot stays empty\n"
                                : "n64c: Controller Pak %s is not a 32 KiB image or a DexDrive .n64 file; the slot stays empty\n", pak_path);
            pak_path[0] = 0;
            return;
        }
        pak_ok = 1;
        return;
    }
    if (errno != ENOENT) {
        fprintf(stderr, "n64c: cannot open the Controller Pak %s: %s; the slot stays empty\n", pak_path, strerror(errno));
        pak_path[0] = 0;
        return;
    }
    native_cpak_format(pak_ram);
    if (native_afile_replace(pak_path, pak_ram, sizeof pak_ram, NULL, 0, NATIVE_AFILE_UNCHECKED) != 0) {
        fprintf(stderr, "n64c: cannot create the Controller Pak %s: %s; the slot stays empty\n", pak_path, strerror(errno));
        pak_path[0] = 0;
        return;
    }
    pak_ok = 1;
}

void native_cont_set_input(NativeInputFn fn, void *user)
{
    input_fn = fn;
    input_user = user;
}
void native_cont_set_presence(NativePortFn fn, void *user)
{
    presence_fn = fn;
    presence_user = user;
}
static int port_present(int port)
{
    return presence_fn ? presence_fn(port, presence_user) != 0 : port < native_tas_pads();
}
void native_cont_reset(const N64cConfig *cfg)
{
#ifdef NATIVE_INPUT_SDL3
    native_input_stop();
#endif
    (void)native_cont_pak_flush(1);
    pak_dirty = pak_failing = 0;
    pak_gen = pak_sent = 0;
    memset(latched, 0, sizeof latched);
    memset(serial_packet,0,sizeof serial_packet);
    last_cmd = CMD_NONE;
    cont_initialized = 0;
    eeprom_present = cfg && cfg->eeprom_path != NULL;
    eeprom_16k = cfg ? cfg->eeprom_16k : 0;
    eeprom_path[0] = pak_path[0] = 0;
    pak_ok = 0;
    pak_dex = 0;
    if (eeprom_present)
        snprintf(eeprom_path, sizeof eeprom_path, "%s", cfg->eeprom_path);
    if (cfg && cfg->pak_path) {
        snprintf(pak_path, sizeof pak_path, "%s", cfg->pak_path);
        pak_open();
    }
    input_fn = NULL;
    presence_fn = NULL;
    native_si_reset();
}
void n64c_cont_close(void)
{
#ifdef NATIVE_INPUT_SDL3
    native_input_stop();
#endif
    (void)native_cont_pak_flush(1);
    input_fn = NULL;
    input_user = NULL;
    presence_fn = NULL;
}
static int pak_on(int channel) { return channel == 0 && pak_path[0] && pak_ok; }
int native_cont_rumble_present(int channel)
{
#ifdef NATIVE_INPUT_SDL3
    return native_input_rumble_present(channel);
#else
    (void)channel;
    return 0;
#endif
}
int native_cont_rumble(int channel, int on)
{
#ifdef NATIVE_INPUT_SDL3
    return native_input_rumble(channel, on);
#else
    (void)on;
    return channel >= 0 && channel < MAXCONTROLLERS;
#endif
}
int native_cont_rumble_level(int channel, float level)
{
#ifdef NATIVE_INPUT_SDL3
    return native_input_rumble_level(channel, level);
#else
    (void)level;
    return channel >= 0 && channel < MAXCONTROLLERS;
#endif
}
int native_cont_pak_present(int channel) { return pak_on(channel) || native_cont_rumble_present(channel); }
static void query(OSContStatus *s)
{
    for (int i = 0; i < MAXCONTROLLERS; i++) {
        int present = port_present(i); /* scripted: standard controllers on the first NATIVE_PADS ports (default 1) */
        s[i].type = present ? 0x0005 : 0;
        /* a standard controller answers its pak bits as the status packet does (pif reply below): 1 with a pak, 2 without */
        s[i].status = !present ? 0 : native_cont_pak_present(i) ? CONT_CARD_ON : CONT_CARD_PULL;
        s[i].errno_ = present ? 0 : CONT_ERR_NO_CONTROLLER;
    }
}
static OSContStatus last_status[MAXCONTROLLERS];
static void done(OSMesgQueue *mq)
{
    OSMesg m;
    m.ptr = NULL;
    if (mq) {
        osSendMesg(mq, m, OS_MESG_NOBLOCK);
    }
}
/* A packet exchange on the serial bus takes the console's time, and its end is the SI interrupt: the PIF takes the
 * 64-byte request in 64 us (6000 cycles of the bus clock), then answers the read in 256 us plus 320 us for each
 * controller that talks. The numbers are those of the oracle's SI adapter (CakeTaste64 hosts/n64recomp/si_adapter.cpp),
 * so the interrupt lands at the same virtual time on both sides. */
enum { SI_WRITE_NS = 64000, SI_READ_NS = 256000, SI_READ_PORT_NS = 320000 };
static OSTime si_ticks(uint32_t ns) { return (OSTime)ns * OS_CPU_COUNTER / 1000000000u; }
static OSTime si_deadline;
static void si_complete(void) { n64c_event_post(OS_EVENT_SI); }
/* Start one DMA on the bus. While one runs, libultra's raw DMA refuses (returns -1) and a caller's wait takes the
 * running exchange's interrupt instead. */
static int si_start(uint32_t ns)
{
    if (n64c_clock_si_armed())
        return -1;
    si_deadline = n64c_clock_now() + si_ticks(ns);
    n64c_clock_arm_si(si_deadline, si_complete);
    return 0;
}
/* Wait out the running DMA: a guest thread blocks on mq for its SI interrupt; a host caller with no guest thread to
 * block lets the bus run out its time here. */
static void si_wait(OSMesgQueue *mq)
{
    /* A native task step, the scheduler's retrace hook polling the pads, has no thread to block, so it waits as a host caller. */
    if (n64c_sched_on_guest() && !Sys_TaskActive()) {
        osRecvMesg(mq, NULL, OS_MESG_BLOCK);
    } else {
        n64c_clock_advance_to(si_deadline);
        osRecvMesg(mq, NULL, OS_MESG_NOBLOCK);
    }
}
/* libultra's shape of one Joybus command: the request is written and waited out unless the PIF already holds it, then
 * the answer is read from the `talking` controllers the request addresses (a silent channel costs no port time). A
 * blocking call (status, accessory packet) waits out the read too; a start call returns with the read running, and its
 * interrupt is the message the game's next poll waits for. `sample` runs as the PIF answers. Returns the read's raw DMA
 * result. */
static int si_transfer(OSMesgQueue *mq, uint8_t cmd, int talking, int block, void (*sample)(void))
{
    if (last_cmd != cmd || cmd == CMD_ONE || cmd == CMD_RESET) {
        si_start(SI_WRITE_NS);
        si_wait(mq);
    }
    last_cmd = cmd;
    if (n64c_clock_si_armed())
        return -1; /* the read is refused: no answer, nothing sampled */
    if (sample)
        sample();
    int ret = si_start(SI_READ_NS + SI_READ_PORT_NS * (uint32_t)talking);
    if (block)
        si_wait(mq);
    return ret;
}
static int talking_ports(void)
{
    int talking = 0;
    for (int i = 0; i < MAXCONTROLLERS; i++)
        talking += port_present(i) != 0;
    return talking;
}
/* libultra's n64c_cont_init: once per boot, it first lets the controllers settle until 500 ms after osInitialize (a
 * one-shot timer to Count 23437500, the ROM's own constant), then exchanges the status request with the PIF (a write
 * and a read, each ending in the SI interrupt on mq) and reports the status. A later call, or a host caller with no
 * queue, reports the status at once with no bus time. */
enum { CONT_SETTLE_COUNT = 23437500 };
int32_t n64c_cont_init(OSMesgQueue *mq, uint8_t *bitpattern, OSContStatus *status)
{
    if (!cont_initialized && mq && n64c_sched_on_guest()) {
        cont_initialized = 1;
        OSTime t = osGetTime();
        if (t < CONT_SETTLE_COUNT) {
            OSMesgQueue settle;
            OSMesg slot = {0};
            OSTimer timer;
            osCreateMesgQueue(&settle, &slot, 1);
            osSetTimer(&timer, CONT_SETTLE_COUNT - t, 0, &settle, slot);
            osRecvMesg(&settle, NULL, OS_MESG_BLOCK);
        }
        si_transfer(mq, CMD_STATUS, talking_ports(), 1, NULL);
    }
    query(last_status);
    if (status)
        memcpy(status, last_status, sizeof last_status);
    if (bitpattern) {
        *bitpattern = 0;
        for (int i = 0; i < MAXCONTROLLERS; i++)
            *bitpattern |= (uint8_t)(port_present(i) << i);
    }
    (void)mq;
    return 0;
}
/* libultra's native_cont_bus_reset (libreultra src/io/contreset.c): the reset command (0xFF) on every channel, always written, its
 * answer read like the status request's and both waited out; the PIF then holds the reset request, so the next read or
 * query writes its own again. The oracle's PIF answers 0xFF as a status (CakeTaste64 si_adapter.cpp execute). A host
 * caller with no queue gets the status at once, with no bus time. */
int32_t native_cont_rescan(OSMesgQueue *mq, OSContStatus *status)
{
    if (mq) {
        __osSiGetAccess();
        si_transfer(mq, CMD_RESET, talking_ports(), 1, NULL);
        __osSiRelAccess();
    }
    query(last_status);
    if (status)
        memcpy(status, last_status, sizeof last_status);
    return 0;
}
/* The game's controller bus reset: the same reset and status poll as the rescan. */
int32_t native_cont_bus_reset(OSMesgQueue *mq, OSContStatus *status) { return native_cont_rescan(mq, status); }
/* libultra's n64c_cont_start_query: the status request of every port, its answer the message the game's next poll waits
 * for. A host caller with no queue gets the status at once, with no bus time. */
int32_t n64c_cont_start_query(OSMesgQueue *mq)
{
    query(last_status);
    if (!mq)
        return 0;
    __osSiGetAccess();
    int ret = si_transfer(mq, CMD_STATUS, talking_ports(), 0, NULL);
    __osSiRelAccess();
    return ret;
}
/* One one-channel exchange a guest thread waits out (libultra's __osPfsGetStatus request, or an accessory packet). */
void native_cont_channel_exchange(OSMesgQueue *mq, int channel)
{
    if (mq)
        si_transfer(mq, CMD_ONE, port_present(channel) != 0, 1, NULL);
}
void n64c_cont_get_query(OSContStatus *status) { memcpy(status, last_status, sizeof last_status); }
/* The pad sample of one controller read: the live source or the recorded movie, one TAS poll. */
static void sample_pads(void)
{
    for (int i = 0; i < MAXCONTROLLERS; i++) {
        memset(&latched[i], 0, sizeof latched[i]);
        if (input_fn && (presence_fn ? port_present(i) : i == 0))
            input_fn(i, &latched[i], input_user);
        else if (!port_present(i))
            latched[i].errno_ = CONT_ERR_NO_CONTROLLER;
    }
    NATIVE_ZONE(zi,"input-poll");
    native_tas_poll(&latched[0]);
    NATIVE_ZONE_END(zi);
}
/* libultra's n64c_cont_start_read_data (RENDER controller poll: the game's SI queue is the one it passed to osSetEventMesg for
 * OS_EVENT_SI). Unless the last exchange was already a read, the request is written first and the caller waits on the
 * queue for the write's interrupt; then the read starts, the pads are sampled as the PIF answers (the oracle's TAS poll
 * is at this same point), and the call returns with the exchange still running. Its SI interrupt, one read time later,
 * is the message the game's next poll waits for. A host caller with no queue (the serial adapter, tools) gets the sample
 * at once, with no bus time. */
int32_t n64c_cont_start_read_data(OSMesgQueue *mq)
{
    (void)native_cont_pak_flush(0);
    if (!mq) {
        sample_pads();
        return 0;
    }
    __osSiGetAccess();
    int ret = si_transfer(mq, CMD_READ, talking_ports(), 0, sample_pads);
    __osSiRelAccess();
    return ret;
}
void n64c_cont_get_read_data(IN_PadState *pad) { memcpy(pad, latched, sizeof latched); }
void native_cont_consume_buttons(int port, uint16_t buttons)
{
#ifdef NATIVE_INPUT_SDL3
    native_input_consume_buttons(port, buttons);
#else
    (void)port;
    (void)buttons;
#endif
}
/* ---- EEPROM: 8-byte blocks, 4 Kbit (64 blocks) or 16 Kbit (256 blocks) ---- */
int32_t osEepromProbe(OSMesgQueue *mq)
{
    (void)mq;
    return eeprom_present ? (eeprom_16k ? 2 : 1) : 0;
}
static int32_t eeprom_io(uint8_t block, uint8_t *buf, int n, int write)
{
    int blocks = eeprom_16k ? 256 : 64;
    if (!eeprom_present || block + (n + 7) / 8 > blocks)
        return -1;
    FILE *f = fopen(eeprom_path, "r+b");
    if (!f && !(f = fopen(eeprom_path, "w+b")))
        return -1;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    for (long i = size; i < blocks * 8; i++)
        fputc(0xFF, f); /* erased */
    fseek(f, block * 8L, SEEK_SET);
    size_t ok = write ? fwrite(buf, 1, (size_t)n, f) : fread(buf, 1, (size_t)n, f);
    fclose(f);
    return ok == (size_t)n ? 0 : -1;
}
int32_t osEepromLongRead(OSMesgQueue *mq, uint8_t block, uint8_t *buf, int n)
{
    int32_t r = eeprom_io(block, buf, n, 0);
    done(mq);
    return r;
}
int32_t osEepromLongWrite(OSMesgQueue *mq, uint8_t block, uint8_t *buf, int n)
{
    int32_t r = eeprom_io(block, buf, n, 1);
    done(mq);
    return r;
}
/* ---- Controller Pak: 32 KiB, accessed in 32-byte blocks ---- */
uint8_t *native_cont_pak_image(int channel) { return pak_on(channel) ? pak_ram : NULL; }
/* A changed range of the card is taken: the card in memory is the truth and the file follows at the next controller
 * poll, at shutdown or at the next reset (native_cont_pak_flush), as one whole-file replacement. A game save is a long
 * run of 32-byte writes, and each one must not be a flush to a network share. */
int native_cont_pak_commit(uint32_t offset, uint32_t length)
{
    if (!pak_on(0) || offset > sizeof pak_ram || length > sizeof pak_ram - offset)
        return -1;
    pak_dirty = 1;
    pak_gen++;
    return 0;
}
/* libultra's accessory packet (__osContRamRead/Write): one exchange on the channel. A silent channel does not answer; a
 * controller with an empty slot answers with a bad data CRC, so libultra asks that channel's status (its
 * __osPfsGetStatus: one more exchange) and gives up; a card answers. Returns 1
 * when a card answered. */
int native_cont_accessory(OSMesgQueue *mq, int channel)
{
    native_cont_channel_exchange(mq, channel);
    if (!port_present(channel))
        return 0;
    if (!native_cont_pak_present(channel)) {
        native_cont_channel_exchange(mq, channel);
        return 0;
    }
    return 1;
}
int32_t osContRamRead(OSMesgQueue *mq, int channel, uint16_t address, uint8_t *buffer)
{
    if (!native_cont_accessory(mq, channel) || (uint32_t)address * 32 + 32 > sizeof pak_ram)
        return -1;
    memcpy(buffer, pak_ram + address * 32, 32);
    return 0;
}
int32_t osContRamWrite(OSMesgQueue *mq, int channel, uint16_t address, uint8_t *buffer)
{
    if (!native_cont_accessory(mq, channel) || (uint32_t)address * 32 + 32 > sizeof pak_ram)
        return -1;
    memcpy(pak_ram + address * 32, buffer, 32);
    return native_cont_pak_commit((uint32_t)address * 32, 32) != 0 ? -1 : 0;
}
/* Pak packets on the serial bus: read is [2, addr_hi, addr_lo] answered by 32 bytes and their CRC; write is
 * [3, addr_hi, addr_lo, 32 bytes] answered by the CRC of the data. The low five bits of the address field are the
 * address CRC. Blocks below 0x400 are the card; 0x400.. is the accessory area (bank select, rumble), which a
 * memory card answers with zeros and ignores. A packet whose address CRC is wrong is answered with an inverted
 * data CRC, which the caller sees as a failed transfer. */
static void pak_packet(uint8_t *command, uint8_t *reply, int write)
{
    uint16_t field = (uint16_t)((command[1] << 8) | command[2]);
    uint16_t block = (uint16_t)(field >> 5);
    int good = native_cpak_address_crc(block) == (field & 0x1F);
    uint8_t data[32];
    if (write) {
        if (good && block < NATIVE_CPAK_BYTES / 32)
            good = (memcpy(pak_ram + block * 32u, command + 3, 32), native_cont_pak_commit(block * 32u, 32) == 0);
        reply[0] = (uint8_t)(native_cpak_data_crc(command + 3) ^ (good ? 0 : 0xFF));
    } else {
        memset(data, 0, sizeof data);
        if (good && block < NATIVE_CPAK_BYTES / 32)
            memcpy(data, pak_ram + block * 32u, 32);
        memcpy(reply, data, 32);
        reply[32] = (uint8_t)(native_cpak_data_crc(data) ^ (good ? 0 : 0xFF));
    }
}
/* PIF command framing and query/poll formats:
 * https://libdragon.dev/ref/group__joybus.html
 * https://libdragon.dev/ref/group__joybus__commands.html
 * Other commands are an explicit stop until their existing save component
 * has a qualified raw packet adapter. They never return fabricated payloads. */
static int serial_execute(void)
{
    size_t cursor=0;
    unsigned channel=0;
    OSContStatus status[MAXCONTROLLERS];
    IN_PadState pads[MAXCONTROLLERS];
    query(status);
    if (!(serial_packet[63]&1)) return 0;
    while (cursor<63) {
        uint8_t tx=serial_packet[cursor];
        if (tx==0xFE) break;
        if (tx==0xFF) { cursor++; continue; }
        if (tx==0) { cursor++; channel++; continue; }
        if (tx>0x3F || cursor+2>=63) return -1;
        uint8_t rx=serial_packet[cursor+1]&0x3F;
        if (!tx || cursor+2+tx+rx>63) return -1;
        uint8_t *command=serial_packet+cursor+2;
        uint8_t *reply=command+tx;
        if (channel>=MAXCONTROLLERS || status[channel].errno_) {
            serial_packet[cursor+1]|=0x80;
        } else if ((command[0]==0 || command[0]==0xFF) && tx==1 && rx==3) {
            reply[0]=(uint8_t)status[channel].type;
            reply[1]=(uint8_t)(status[channel].type>>8);
            reply[2]=(status[channel].status&CONT_CARD_ON) ? 1 : 2;
        } else if (command[0]==1 && tx==1 && rx==4) {
            n64c_cont_start_read_data(NULL);
            n64c_cont_get_read_data(pads);
            reply[0]=(uint8_t)(pads[channel].button>>8);
            reply[1]=(uint8_t)pads[channel].button;
            reply[2]=(uint8_t)pads[channel].stick_x;
            reply[3]=(uint8_t)pads[channel].stick_y;
        } else if (command[0]==2 && tx==3 && rx==33 && (status[channel].status&CONT_CARD_ON)) {
            pak_packet(command,reply,0);
        } else if (command[0]==3 && tx==35 && rx==1 && (status[channel].status&CONT_CARD_ON)) {
            pak_packet(command,reply,1);
        } else return -1;
        cursor+=2+tx+rx;
        channel++;
    }
    serial_packet[63]=0;
    return 0;
}
int32_t __osSiRawStartDma(int32_t direction,void *dram)
{
    if (!dram || (direction!=OS_READ && direction!=OS_WRITE)) return -1;
    if (direction==OS_WRITE) {
        memcpy(serial_packet,dram,sizeof serial_packet);
        if (serial_execute()!=0) return -1;
    } else memcpy(dram,serial_packet,sizeof serial_packet);
    n64c_event_post(OS_EVENT_SI);
    return 0;
}
