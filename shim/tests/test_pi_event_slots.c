/* SPDX-License-Identifier: GPL-3.0-or-later */
/* CROMParticleImpact_t (resource.particle-effects pool records, 196 bytes): m_ImpactEventValue[14] are s_CEventValue
 * unions whose member is picked by the sibling m_ImpactEventType[i] (u16 at 140 + 2i): each event id's
 * g_effectCallbackFlags handler reads the value as its own struct. The GRAPH S kind types slot i by that selector.
 * Regression slices: three US-rev1 impact records as the cartridge stores them (at 0x2288, 0x1d60 and 0x3ed0 of the unpacked blob).
 * Raw (the old typing) a little-endian host read Shared_DamageParameters byte-swapped (radius 0x000f for 0x0f00);
 * typed as two words it swapped radius and damage. */
#include "../n64c_os.h"
#include "../core/n64c_internal.h"
#include "../core/n64c_pi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(value) do { if (!(value)) { fprintf(stderr,"FAIL event_slots:%d: %s\n",__LINE__,#value); exit(1); } } while (0)
enum { RECORD = 196, BASE = 0x40 };
/* the program link.py compiles from manifest.json resource.particle-effects CROMParticleImpact_t (graph_program) */
static const char program[] =
    "S:8,14,8:140/2/2:0=4,1=7,2=2,3=2,4=2,5=7,6=7,7=7,8=7,9=1,10=7,11=7,12=6,13=6,14=7,15=2,16=2,17=2,18=2,19=2,20="
    "2,21=3,22=7,23=4,24=7,25=2,26=7,27=7,28=7,29=4,30=7,31=7,32=7,33=7,34=7,35=7,36=7,65535=5;F:1 1 1 1 1 1 1 1;F:"
    "2 2 1 1 1 1;F:4 2 1 1;F:2 2 4;F:1 1 1 1 1 1 1 1;F:2 2 2 2;F:4 4;F:2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 "
    "2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2";
static const u8 __attribute__((nonstring)) damage_bytes[RECORD] =
    "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
    "\x0f\x00\x28\x00\x01\x01\x01\x01\x05\x00\x23\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
    "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
    "\x05\x00\x1e\x00\x00\x00\x00\x00\x50\x14\xc8\xff\x00\x05\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
    "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\xff\xff\xff\xff\xff\xff\x03\xf6"
    "\x03\xf6\xff\xff\xff\xff\xff\xff\xff\xff\x03\xf6\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff"
    "\xff\xff\x00\x03\x00\x02\xff\xff\xff\xff\xff\xff\xff\xff\x00\x02\x00\x09\xff\xff\xff\xff\xff\xff"
    "\xff\xff\xff\xff\xff\xff\x05\xfa\x05\xfa\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff"
    "\xff\xff\xff\xff";
static const u8 __attribute__((nonstring)) emitter[RECORD] =
    "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
    "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
    "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
    "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x0f\x00\xaa\xff\x00\x00\x00\x00\x00\x00\x00\x00\x00"
    "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\xff\xff\xff\xff\xff\xff\xff\xff"
    "\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff"
    "\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\x00\x15\xff\xff\xff\xff\xff\xff"
    "\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff"
    "\xff\xff\xff\xff";
static const u8 __attribute__((nonstring)) words[RECORD] =
    "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
    "\x00\x00\x04\x0c\x3f\x80\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
    "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
    "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
    "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\xff\xff\xff\xff\xff\xff\xff\xff"
    "\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff"
    "\xff\xff\x00\x1c\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff"
    "\xff\xff\xff\xff\xff\xff\x0c\x1c\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff"
    "\xff\xff\xff\xff";
static OSMesgQueue queue;
static OSMesg messages[4];
static u8 rom[BASE + 4 * RECORD];
typedef struct { u16 radius, damage; s8 impulse; u8 reserved[3]; } Damage;   /* Shared_DamageParameters */
typedef struct { s32 value; s16 angle; u8 scale, pad; } Emitter;               /* ParamsEventsStartActorEmitter */
typedef struct { s32 id; f32 scale; } Words;                                     /* Extra / Spawn tail */
typedef struct { u8 value[8]; } Bytes;                                           /* CEventValueFormat7a */
typedef struct { u8 values[14][8]; u16 particle[14], event[14], sound[14]; } Impact;

static void load(int index, Impact *out)
{
    u8 ram[RECORD];
    OSMesg message;
    CHECK(osPiStartDma(NULL, 0, OS_READ, BASE + index * RECORD, ram, RECORD, &queue) == 0);
    CHECK(osRecvMesg(&queue, &message, OS_MESG_NOBLOCK) == 0);
    CHECK(sizeof *out == RECORD);
    memcpy(out, ram, RECORD);
}
int main(void)
{
    const char *path = "n64c_event_slots_test.rom";
    memcpy(rom + BASE, damage_bytes, RECORD);
    memcpy(rom + BASE + RECORD, emitter, RECORD);
    memcpy(rom + BASE + 2 * RECORD, words, RECORD);
    memcpy(rom + BASE + 3 * RECORD, damage_bytes, RECORD);
    FILE *file = fopen(path, "wb");
    CHECK(file && fwrite(rom, 1, sizeof rom, file) == sizeof rom && fclose(file) == 0);
    N64cConfig config = {.rom_path = path};
    n64c_init(&config);
    osCreateMesgQueue(&queue, messages, 4);
    for (int i = 0; i < 3; i++)
        CHECK(n64c_pi_register(BASE + i * RECORD, BASE + (i + 1) * RECORD, N64C_RES_GRAPH, program) == 0);
    Impact impact;
    Damage damage;
    load(0, &impact);
    /* the sibling arrays are host u16s */
    CHECK(impact.event[3] == 3 && impact.event[4] == 2 && impact.event[9] == 2 && impact.event[10] == 9);
    CHECK(impact.event[0] == 0xFFFF && impact.particle[3] == 1014 && impact.sound[3] == 1530);
    /* events 3 and 2: Events_ApplyRadialDamage / Events_ApplyDirectDamage read Shared_DamageParameters */
    memcpy(&damage, impact.values[3], sizeof damage);
    CHECK(damage.radius == 0x0F00 && damage.damage == 0x2800 && damage.impulse == 1 && damage.reserved[2] == 1);
    memcpy(&damage, impact.values[4], sizeof damage);
    CHECK(damage.radius == 0x0500 && damage.damage == 0x2300 && damage.impulse == 0);
    memcpy(&damage, impact.values[9], sizeof damage);
    CHECK(damage.radius == 0x0500 && damage.damage == 0x1E00);
    /* event 9: Events_StartCameraFadeAtPoint reads CEventValueFormat7a bytes, kept in cartridge order */
    CHECK(memcmp(impact.values[10], "\x50\x14\xc8\xff\x00\x05\x00\x00", 8) == 0);
    /* 0xFFFF: no event, the value stays as stored */
    CHECK(memcmp(impact.values[0], "\0\0\0\0\0\0\0\0", 8) == 0);
    load(1, &impact);
    Emitter emit;
    memcpy(&emit, impact.values[10], sizeof emit);
    CHECK(impact.event[10] == 21 && emit.value == 15 && emit.angle == 0xAA && emit.scale == 0xFF && emit.pad == 0);
    load(2, &impact);
    Words pair;
    memcpy(&pair, impact.values[3], sizeof pair);
    CHECK(impact.event[3] == 28 && pair.id == 0x40C && pair.scale == 1.0f && impact.sound[3] == 3100);
    /* a selector with no layout fails the layout (the boot gate): it is never served raw */
    char bad[sizeof program + 8];
    snprintf(bad, sizeof bad, "%s", program);
    char *none = strstr(bad, ",65535=");
    CHECK(none != NULL);
    none[5] = '4'; /* 65534: the 0xFFFF slots have no layout */
    CHECK(n64c_pi_register(BASE + 3 * RECORD, BASE + 4 * RECORD, N64C_RES_GRAPH, bad) != 0);
    n64c_pi_close();
    CHECK(remove(path) == 0);
    puts("PASS event_slots");
    return 0;
}
