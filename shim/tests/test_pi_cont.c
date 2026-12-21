/* SPDX-License-Identifier: GPL-3.0-or-later */
/* PI DMA with typed endian fixup, controller input, EEPROM and Pak as files, and the SP task dispatch. */
#include "../n64c_os.h"
#include "../core/n64c_internal.h"
#include "../core/n64c_memory.h"
#include "../core/pack_cart.h"
#include "../../code/input/in_cont.h"
#include <stdio.h>
#include <string.h>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static void pad_source(int port, IN_PadState *p, void *user)
{
    (void)user;
    p->button = 0x8000 | (u16)port; /* A button; port in the low bits to prove the call */
    p->stick_x = -5;
    p->stick_y = 7;
}
static int gfx_seen, aud_seen;
static void gfx_task(OSTask *t, void *u) { (void)t; gfx_seen += *(int *)u; }
static void aud_task(OSTask *t, void *u) { (void)t; aud_seen += *(int *)u; }

static OSMesgQueue submissions;
static OSTask submitted;
static void submit_tick(void)
{
    int before = gfx_seen;
    CHECK(osSendMesg(&submissions, (OSMesg){.ptr = &submitted}, OS_MESG_BLOCK) == 0);
    CHECK(gfx_seen == before + 1);
}
static void start_task(void *task, unsigned word, void *user)
{
    (void)word;
    (void)user;
    osSpTaskStartGo(task);
}

int main(void)
{
    const char *rom = "n64c_test_rom.z64", *ee = "n64c_test_eeprom.bin", *pak = "n64c_test_pak.bin";
    remove(ee);
    remove(pak);
    u8 image[0x80];
    for (int i = 0; i < 0x80; i++)
        image[i] = (u8)i;
    FILE *f = fopen(rom, "wb");
    fwrite(image, 1, sizeof image, f);
    fclose(f);
    IN_Config cfg = {.rom_path = rom, .eeprom_path = ee, .pak_path = NULL};
    n64c_init(&cfg);
    Pack_Register(0x00, 0x10, N64C_RES_RAW, NULL);
    Pack_Register(0x10, 0x20, N64C_RES_SWAP16, NULL);
    Pack_Register(0x20, 0x30, N64C_RES_SWAP32, NULL);
    Pack_Register(0x30, 0x50, N64C_RES_STRUCT, "222222 1111"); /* 16-byte vertex: six halfwords, four bytes */
    OSMesgQueue mq;
    OSMesg buf[4], m;
    osCreateMesgQueue(&mq, buf, 4);
    u8 out[0x80];
    memset(out, 0xEE, sizeof out);
    OSIoMesg io = {0};
    CHECK(osPiStartDma(&io, 0, OS_READ, 0x00, out, 0x50, &mq) == 0);
    CHECK(osRecvMesg(&mq, &m, OS_MESG_NOBLOCK) == 0 && m.ptr == &io);
    for (int i = 0; i < 0x10; i++) CHECK(out[i] == i);                          /* raw */
    for (int i = 0; i < 0x10; i++) CHECK(out[0x10 + i] == (i ^ 1) + 0x10);      /* 16-bit swapped */
    for (int i = 0; i < 0x10; i++) CHECK(out[0x20 + i] == (i ^ 3) + 0x20);      /* 32-bit swapped */
    for (int i = 0; i < 12; i++) CHECK(out[0x30 + i] == (i ^ 1) + 0x30);        /* x y z flag s t */
    for (int i = 12; i < 16; i++) CHECK(out[0x30 + i] == 0x30 + i);              /* rgba bytes untouched */
    for (int i = 0; i < 12; i++) CHECK(out[0x40 + i] == (i ^ 1) + 0x40);        /* second record */
    /* a DMA starting mid-resource keeps the resource alignment */
    memset(out, 0xEE, sizeof out);
    CHECK(osPiStartDma(&io, 0, OS_READ, 0x12, out, 6, &mq) == 0);
    CHECK(out[0] == 0x13 && out[1] == 0x12 && out[2] == 0x15 && out[5] == 0x16);
    /* register-level read: same bytes, completion through the OS_EVENT_PI message */
    OSMesgQueue piq; OSMesg pib[1];
    osCreateMesgQueue(&piq, pib, 1);
    osSetEventMesg(OS_EVENT_PI, &piq, (OSMesg){.ptr = &piq});
    memset(out, 0xEE, sizeof out);
    CHECK(osPiRawStartDma(OS_READ, 0x00, out, 0x10) == 0);
    CHECK(osRecvMesg(&piq, &m, OS_MESG_NOBLOCK) == 0 && m.ptr == &piq);
    for (int i = 0; i < 0x10; i++) CHECK(out[i] == i);
    CHECK(osPiRawStartDma(OS_WRITE, 0x00, out, 0x10) == -1);
    u32 word;
    CHECK(osPiReadIo(0x20, &word) == 0 && word == 0x20212223u);
    /* controller */
    IN_ContSetInput(pad_source, NULL);
    u8 bits = 0;
    OSContStatus st[MAXCONTROLLERS];
    IN_PadState pad[MAXCONTROLLERS];
    CHECK(in_cont_init(&mq, &bits, st) == 0 && bits == 1 && st[0].errno_ == 0 && st[1].errno_ == CONT_ERR_NO_CONTROLLER);
    CHECK(st[0].status == CONT_CARD_PULL); /* no Pak: the oracle's status packet answers 2 (pp-1p-match poll 1 g_controllerQueryStatus 00050200) */
    while (osRecvMesg(&mq, &m, OS_MESG_NOBLOCK) == 0) {} /* the DMA completions above were not collected */
    osSetEventMesg(OS_EVENT_SI, &mq, (OSMesg){.data32 = 1});
    CHECK(in_cont_start_read_data(&mq) == 0);
    CHECK(osRecvMesg(&mq, &m, OS_MESG_NOBLOCK) == -1); /* the exchange is still on the bus: no answer yet */
    n64c_clock_advance_to(n64c_clock_now() + 1000000);
    CHECK(osRecvMesg(&mq, &m, OS_MESG_NOBLOCK) == 0 && m.data32 == 1); /* the SI interrupt is the answer */
    in_cont_get_read_data(pad);
    CHECK(in_cont_start_query(&mq) == 0 && osRecvMesg(&mq, &m, OS_MESG_NOBLOCK) == -1); /* a query is an exchange too */
    n64c_clock_advance_to(n64c_clock_now() + 1000000);
    CHECK(osRecvMesg(&mq, &m, OS_MESG_NOBLOCK) == 0 && mq.validCount == 0);
    CHECK(pad[0].button == 0x8000 && pad[0].stick_x == -5 && pad[0].stick_y == 7 && pad[1].errno_ == CONT_ERR_NO_CONTROLLER);
    /* EEPROM as a file */
    CHECK(IN_EepromProbe() == 1);
    u8 blk[16], rd[16];
    for (int i = 0; i < 16; i++) blk[i] = (u8)(0xA0 + i);
    CHECK(IN_EepromWrite(3, blk, 16) == 0);
    CHECK(IN_EepromRead(3, rd, 16) == 0 && memcmp(blk, rd, 16) == 0);
    CHECK(IN_EepromRead(0, rd, 8) == 0 && rd[0] == 0xFF); /* erased */
    CHECK(IN_EepromRead(63, rd, 16) == -1);                 /* beyond 4 Kbit */
    CHECK(IN_PakRead(&mq, 0, 0, rd) == -1);                       /* no Pak configured */
    n64c_shutdown();
    /* Pak present */
    cfg.pak_path = pak;
    n64c_init(&cfg);
    osCreateMesgQueue(&mq, buf, 4);
    u8 b32[32], r32[32];
    for (int i = 0; i < 32; i++) b32[i] = (u8)(i * 3);
    CHECK(in_cont_init(&mq, &bits, st) == 0 && (st[0].status & CONT_CARD_ON));
    CHECK(IN_PakWrite(&mq, 0, 5, b32) == 0 && IN_PakRead(&mq, 0, 5, r32) == 0 && memcmp(b32, r32, 32) == 0);
    n64c_shutdown();
    n64c_init(&cfg); /* persists across runs */
    CHECK(IN_PakRead(&mq, 0, 5, r32) == 0 && memcmp(b32, r32, 32) == 0);
    /* SP task dispatch: handler runs, then the one task done event reaches the registered queue */
    OSMesgQueue spq;
    OSMesg spb[2];
    int one = 1, ten = 10;
    osCreateMesgQueue(&spq, spb, 2);
    osSetEventMesg(OS_EVENT_SP, &spq, m);
    n64c_set_task_handler(M_GFXTASK, gfx_task, &one);
    n64c_set_task_handler(M_AUDTASK, aud_task, &ten);
    OSTask t = {.type = M_GFXTASK};
    n64c_host_record(&t);
    osSpTaskStartGo(&t);
    CHECK(gfx_seen == 1 && aud_seen == 0 && spq.validCount == 0); /* the RSP is still running */
    n64c_clock_advance_to(n64c_clock_now() + OS_CPU_COUNTER / 125 - 1);
    CHECK(spq.validCount == 0);
    n64c_clock_advance_to(n64c_clock_now() + 1); /* graphics: 8 ms after the start */
    CHECK(spq.validCount == 1);
    t.type = M_AUDTASK;
    osSpTaskStartGo(&t);
    n64c_clock_advance_to(n64c_clock_now() + OS_CPU_COUNTER / 500 - 1);
    CHECK(aud_seen == 10 && spq.validCount == 1);
    n64c_clock_advance_to(n64c_clock_now() + 1); /* audio: 2 ms */
    CHECK(spq.validCount == 2);
    /* VI swap latches at the next retrace */
    char fb1[1], fb2[1];
    Boot_DisplaySwap(fb1);
    CHECK(Boot_DisplayCurrent() == NULL);
    n64c_frame();
    CHECK(Boot_DisplayCurrent() == fb1);
    Boot_DisplaySwap(fb2);
    CHECK(Boot_DisplayCurrent() == fb1 && Boot_DisplayNext() == fb2);
    n64c_frame();
    CHECK(Boot_DisplayCurrent() == fb2);
    /* A tick may replace scene data as soon as the scheduler takes its graphics task. */
    OSThread consumer;
    OSMesg slot;
    submitted.type = M_GFXTASK;
    n64c_host_record(&submitted);
    osCreateMesgQueue(&submissions, &slot, 1);
    Sys_TaskCreate(&consumer, 2, 10, &submissions, start_task, NULL);
    osStartThread(&consumer);
    Sys_OsSetTick(NULL, submit_tick);
    Sys_OsStartGame();
    n64c_run_idle();
    CHECK(gfx_seen == 2);
    n64c_shutdown();
    remove(rom); remove(ee); remove(pak);
    printf(fails ? "FAILED %d\n" : "all passed\n", fails);
    return fails != 0;
}
