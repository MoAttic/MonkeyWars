/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Animation event records (section 4 of an animation clip, CROMEventEntry_t, 28 bytes: u16 frame, effect, s16 bone,
 * pad, CVector3 local, 8 bytes of params). Gobjinst_DispatchAnimationIntervalEvents hands the params by value to the
 * g_effectCallbackFlags handler of the record's effect id, and each handler reads them as its own struct, so the
 * record is tag-selected by the effect id. Regression slice of pp-1p-match poll 9734 (the seed series 2cbee1a1,
 * 94d5ee60, 8d0cf54d, writes 12 to 14 of the oracle): effect 0 Events_PlayClipEvent reads Clip {s16 mode, s16 frames}
 * and passes frames as the sound id. Typed as two host-order words the port read frames as 0 (the id sat in mode),
 * Sound_PlaySoundAtPosition returned -1 and drew nothing where the oracle starts the sound. The damage effects (2-4,
 * 15-20, 25) hand the value to Events_ApplyDamageEvent as Shared_DamageParameters {u16 radius, u16 damage, s8 impulse}:
 * typed as two words a little-endian host swapped radius and damage (slice: the US-rev1 particle impact value
 * 0f00 2800 01010101 of event 3, the same s_CEventValue format). */
#include "../n64c_os.h"
#include "../core/n64c_internal.h"
#include "../core/n64c_pi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(value) do { if (!(value)) { fprintf(stderr,"FAIL anim_event:%d: %s\n",__LINE__,#value); exit(1); } } while (0)
enum { BASE = 0x40, STRIDE = 28, COUNT = 6, SIZE = 8 + COUNT * STRIDE };
/* the program link.py compiles from manifest.json blob_layouts ModelBundle AnimationEvents (graph_program) */
static const char program[] =
    "L:1;T:2/2:0=5,1=7,2=3,3=3,4=3,5=7,6=7,7=7,8=7,9=2,10=7,11=7,12=6,13=6,14=7,15=3,16=3,17=3,18=3,19=3,20=3,21=4,22=7,"
    "23=5,24=7,25=3,26=7,27=7,28=7,29=5,30=7,31=7,32=7,33=7,34=7,35=7,36=7;"
    "F:2 2 2 2 4 4 4 1 1 1 1 1 1 1 1;F:2 2 2 2 4 4 4 2 2 1 1 1 1;F:2 2 2 2 4 4 4 4 2 1 1;F:2 2 2 2 4 4 4 2 2 4;"
    "F:2 2 2 2 4 4 4 2 2 2 2;F:2 2 2 2 4 4 4 4 4";
static OSMesgQueue queue;
static OSMesg messages[4];
static u8 rom[0x400];

static void be16(u8 *w, u32 v) { w[0] = (u8)(v >> 8); w[1] = (u8)v; }
static void be32(u8 *w, u32 v) { be16(w, v >> 16); be16(w + 2, v); }
/* a record: frame, effect, bone, pad, local (f32 bit patterns 1.0 1.0 1.0) and the 8 params bytes as given */
static void record(u8 *r, u32 frame, u32 effect, const u8 *params)
{
    be16(r, frame); be16(r + 2, effect); be16(r + 4, 0xFFFF); be16(r + 6, 0);
    be32(r + 8, 0x3F800000); be32(r + 12, 0x3F800000); be32(r + 16, 0x3F800000);
    memcpy(r + 20, params, 8);
}
int main(void)
{
    const char *path = "n64c_anim_event_test.rom";
    u8 *leaf = rom + BASE;
    be32(leaf, STRIDE); be32(leaf + 4, COUNT);
    const u8 clip[8] = {0x00, 0x03, 0x01, 0x23, 0xDE, 0xAD, 0xBE, 0xEF};      /* mode 3, frames 0x123 */
    const u8 words[8] = {0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x2A};     /* IntPair 256, 42 (effect 14) */
    const u8 damage[8] = {0x0F, 0x00, 0x28, 0x00, 0x01, 0x01, 0x01, 0x01};    /* radius, damage, impulse (effect 3) */
    const u8 quad[8] = {0x00, 0x01, 0x00, 0x02, 0x00, 0x03, 0x00, 0x04};      /* Vec4s (effect 12) */
    const u8 emitter[8] = {0x00, 0x00, 0x00, 0x07, 0x00, 0x09, 0x0A, 0x0B};   /* value 7, angle 9, scale 10 (21) */
    const u8 team[8] = {0x00, 0x05, 0x00, 0x06, 0x00, 0x00, 0x00, 0x02};      /* halfBeforeValue 5, value 6, team 2 (23) */
    record(leaf + 8, 1, 0, clip);
    record(leaf + 8 + STRIDE, 2, 14, words);
    record(leaf + 8 + 2 * STRIDE, 3, 12, quad);
    record(leaf + 8 + 3 * STRIDE, 4, 21, emitter);
    record(leaf + 8 + 4 * STRIDE, 5, 23, team);
    record(leaf + 8 + 5 * STRIDE, 6, 3, damage);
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
    struct { u16 frame, effect; s16 bone, pad; f32 local[3]; union { s16 h[4]; s32 w[2]; u8 b[8]; } params; } rec[COUNT];
    CHECK(sizeof rec[0] == STRIDE);
    memcpy(rec, ram + 8, sizeof rec);
    CHECK(rec[0].frame == 1 && rec[0].effect == 0 && rec[0].bone == -1 && rec[0].local[0] == 1.0f);
    /* Clip {mode, frames}: Events_PlayClipEvent's sound id */
    CHECK(rec[0].params.h[0] == 3 && rec[0].params.h[1] == 0x123);
    CHECK(rec[1].params.w[0] == 256 && rec[1].params.w[1] == 42);
    for (int i = 0; i < 4; i++) CHECK(rec[2].params.h[i] == i + 1);
    CHECK(rec[3].params.w[0] == 7 && rec[3].params.h[2] == 9 && rec[3].params.b[6] == 0x0A && rec[3].params.b[7] == 0x0B);
    CHECK(rec[4].params.h[0] == 5 && rec[4].params.h[1] == 6 && rec[4].params.w[1] == 2);
    /* Shared_DamageParameters: radius 0x0F00, damage 0x2800, impulse and the three bytes after it as stored */
    CHECK((u16)rec[5].params.h[0] == 0x0F00 && (u16)rec[5].params.h[1] == 0x2800);
    CHECK(rec[5].params.b[4] == 1 && rec[5].params.b[5] == 1 && rec[5].params.b[6] == 1 && rec[5].params.b[7] == 1);
    n64c_pi_close();
    CHECK(remove(path) == 0);
    puts("PASS anim_event");
    return 0;
}
