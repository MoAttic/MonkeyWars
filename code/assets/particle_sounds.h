/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Repair of the impact sounds of the particle effects resource (resource bank child 4, "particle effects").
 *
 * The cartridge put some weapon sounds on the wrong templates of an effect. The pack is a directory of three sections:
 *   section 0  the component pool; every component offset below is relative to its start
 *   section 1  {stride 4, count N} then N sorted u32 effect keys
 *   section 2  {stride 60, count N} then N templates; template i belongs to key i. A template holds its model offset at +0x18
 *              (the impact record, 0 or 0xFFFFFFFF for none) and its params offset at +0x38 (s16 lifeBase first).
 * An impact record holds, from byte 0xA8, fourteen u16 sound ids, one per surface kind (0xFFFF: none). Slot 3 is at 0xAE and
 * slot 4 at 0xB0. A template is found by its key, a non null impact record and its lifeBase, never by its index, so the same
 * rules hold for every cartridge edition and for a custom pack.
 *
 * Rules (the first number is the effect key, a 1P weapon effect unless named):
 *   1029 and 1051 Freeze Gun: the 3 frame muzzle flash template carries slots 3 and 4, the 200 frame projectile has none.
 *        The sounds move to the projectile.
 *   1004 Scorpion Launcher: slot 3 of the 70 frame template is copied from the multiplayer effect 1204.
 *   1233 and 1235 Chest Burster, multiplayer: slots 3 and 4 of the 4000 frame template are copied from 1P effects 1023, 1049.
 *   1081 and 1220 Shotgun alternate fire, 1P and multiplayer: slot 4 of the 90 frame template is copied from 1219, which has the
 *        actor hit sound 1623 there while 1081 and 1220 set only slot 3.
 * A key that the pack does not have is skipped. A key that is present but whose templates are neither the cartridge shape nor
 * the repaired shape, or whose impact record another template shares, is an error: the repair never guesses.
 * The pack is read and written in either host order (the game's resident copy) or big endian (the bytes as the ROM stores them). */
#ifndef PACK_ASSETS_PARTICLE_SOUNDS_H
#define PACK_ASSETS_PARTICLE_SOUNDS_H
#include <stddef.h>
#include <stdint.h>

typedef enum {
    PACK_PSOUND_ORDER_HOST = 0,
    PACK_PSOUND_ORDER_BIG = 1
} Pack_ParticleSoundOrder;

typedef enum {
    PACK_PSOUND_ABSENT = 0,  /* the pack has no template of the rule's key */
    PACK_PSOUND_APPLIED = 1, /* the cartridge shape was found and repaired */
    PACK_PSOUND_ALREADY = 2  /* the repaired shape was already there */
} Pack_ParticleSoundStatus;

#define PACK_PSOUND_RULES 7u

typedef struct {
    uint32_t key[PACK_PSOUND_RULES];
    Pack_ParticleSoundStatus status[PACK_PSOUND_RULES];
} Pack_ParticleSoundReport;

/* Repairs the pack of size bytes in place. 0 on success with the report filled, -1 with *why naming the failed rule or check
 * and the pack left as it was for that rule (rules before it stay applied). report and why may be NULL. */
int pack_particle_sounds_repair(void *pack, size_t size, Pack_ParticleSoundOrder order, Pack_ParticleSoundReport *report,
                                const char **why);

/* The game's call, with the resident pack of total bytes in host order: a failure is the named boot stop
 * "particle-sounds" (a run-on diagnostic boot goes on without the repair). */
void pack_particle_sounds_repair_resident(void *pack, uint32_t total);
#endif
