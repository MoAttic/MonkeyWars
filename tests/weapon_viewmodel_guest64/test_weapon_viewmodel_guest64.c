/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The first person weapon model of every weapon. Weapon_DrawWeaponLookupModel draws nothing for a weapon from 18 up
   (Cerebral Bore, PFM Mine, Iron Claw, Sentry Turret) while the ammunition slot its class names is empty, and the same
   empty slot keeps the weapon from firing. A seat pinned to such a weapon (Weapon_HoldPinned) was supplied slots 0 to 2
   only, so the model was missing in every frame. The test lays the player and the weapon table out as guest memory with
   the ammunition classes the cartridge holds, then for each of the 22 weapons pins a seat to it and draws it from the
   first person view and the split screen views alike (the draw takes no view). The game's own objects are linked, the
   resolver, the harness hooks and the model draw are faked here. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "TYPES.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit path"
#endif

enum {
    WEAPONS = 22, AMMO_SLOTS = 7,
    PLAYER_SIZE = 0x1800, WEAPON_ACTOR_SIZE = 0x400,
    PLAYER_GEAR = 1428, PLAYER_LIVES = 1514, PLAYER_AMMO = 1524, PLAYER_CONTROLS = 1496, PLAYER_MESSAGE = 1500,
    PLAYER_SELECTED = 1582, PLAYER_NEXT = 1904, ACTOR_CONTROLLER = 472,
    STATE_FIRE_ENABLED = 324, LOOKUP_VALUE = 12
};

extern int Weapon_HoldPinned(void *player);
extern void Weapon_DrawWeaponLookupModel(void *actorStorage, void *weaponState, void *lookup);
extern short Playerai_GetWeaponAmmo(void *actor, int weaponId);

/* The cartridge's own ammunition classes (slot, most held, id, cost of one use), read from the running game. */
static const short classes[WEAPONS][2][4] = {
    {{0}, {0}}, {{1, 100, 1044, 10}, {1, 100, 1069, 20}}, {{1, 100, 1000, 10}, {1, 100, 1003, 25}},
    {{0, 200, 1009, 1}, {0, 200, 1073, 25}}, {{0, 200, 7, 1}, {0, 200, 1081, 12}},
    {{0, 200, 1075, 1}, {0, 200, 1079, 1}}, {{0, 200, 1017, 2}, {0}}, {{1, 100, 1013, 10}, {1, 100, 1046, 5}},
    {{1, 100, 1029, 3}, {1, 100, 1051, 50}}, {{1, 100, 1025, 10}, {1, 100, 1027, 50}},
    {{2, 75, 1015, 1}, {2, 75, 1061, 1}}, {{2, 75, 1004, 1}, {0}}, {{2, 75, 1007, 1}, {0}},
    {{1, 100, 1019, 10}, {1, 100, 1022, 100}}, {{1, 100, 1032, 10}, {1, 100, 1074, 50}},
    {{1, 100, 1023, 5}, {1, 100, 1049, 50}}, {{0}, {0}}, {{0}, {0}},
    {{3, 20, 297, 1}, {0}}, {{4, 20, 1034, 1}, {0}}, {{6, 20, 1038, 1}, {0}}, {{5, 1, 1036, 1}, {0}}
};
/* weapons with a class record in the second place (the alternate fire) */
static int has_primary(int w) { return w != 0 && w != 16 && w != 17; }
static int has_alternate(int w) { return classes[w][1][1] != 0; }

static unsigned char player[PLAYER_SIZE] __attribute__((aligned(16)));
static unsigned char weapon_actor[WEAPON_ACTOR_SIZE] __attribute__((aligned(16)));
static unsigned char controls_record[16], message_target[16], lookup[32], fire_state[0x200];
static unsigned char info[WEAPONS][96] __attribute__((aligned(16)));
static short class_records[WEAPONS][2][4] __attribute__((aligned(16)));
static unsigned char name_cell[WEAPONS][4], name_text[WEAPONS][4];
static unsigned char model_cell[8];
unsigned char g_gameSettings[0x40000] __attribute__((aligned(16)));
unsigned int g_weaponInfoByType[WEAPONS];
int g_lightingBufferIndex;

static const void *guest_table[512];
static unsigned guest_table_count;
static int pinned_weapon = -1;
static int draws;

static unsigned word_of(const void *host) {
    unsigned i;
    if (!host) return 0u;
    for (i = 0; i < guest_table_count; ++i)
        if (guest_table[i] == host) return 0x80010000u + (i << 2);
    assert(guest_table_count < sizeof guest_table / sizeof guest_table[0]);
    guest_table[guest_table_count] = host;
    return 0x80010000u + (guest_table_count++ << 2);
}
void *n64c_guest_pointer(unsigned int word) {
    unsigned idx;
    if (word < 0x80010000u || (word & 3u)) return NULL;
    idx = (word - 0x80010000u) >> 2;
    return idx < guest_table_count ? (void *)guest_table[idx] : NULL;
}
unsigned int n64c_guest_word(const void *host) { return word_of(host); }
void (*n64c_callback_resolve(unsigned int token))(void) { (void)token; return 0; }

int NativeHarness_PinnedWeapon(const void *record) { return record == controls_record ? pinned_weapon : -1; }
void Random_NoteHarnessWeapon(const void *record, int selected, const char *name) { (void)record; (void)selected; (void)name; }
int Menu_CountLiveNodes(void *head) { (void)head; return 0; }
void Geometry_DrawModelResource(void **resource, void *matrix, int segment, void *lights, void *textures, int pass) {
    (void)resource; (void)matrix; (void)segment; (void)lights; (void)textures; (void)pass;
    ++draws;
}

static void put32(void *base, unsigned offset, unsigned value) { memcpy((char *)base + offset, &value, sizeof value); }
static void put16(void *base, unsigned offset, short value) { memcpy((char *)base + offset, &value, sizeof value); }
static short get16(const void *base, unsigned offset) { short value; memcpy(&value, (const char *)base + offset, sizeof value); return value; }

static void lay_out_weapons(void) {
    int w;
    for (w = 0; w < WEAPONS; ++w) {
        memset(info[w], 0, sizeof info[w]);
        memcpy(class_records[w], classes[w], sizeof class_records[w]);
        /* the name chain Weapon_HoldPinned reads: the record, its first word, the cell that word names, the text */
        put32(name_cell[w], 0, word_of(name_text[w]));
        put32(info[w], 0, word_of(name_cell[w]));
        if (has_primary(w)) put32(info[w], 32, word_of(class_records[w][0]));
        if (has_alternate(w)) put32(info[w], 36, word_of(class_records[w][1]));
        g_weaponInfoByType[w] = word_of(info[w]);
    }
}

/* One seat as the cartridge lays it out: the weapon actor inside the player points back at the player. */
static void lay_out_player(void) {
    memset(player, 0, sizeof player);
    memset(weapon_actor, 0, sizeof weapon_actor);
    memset(fire_state, 0, sizeof fire_state);
    memset(lookup, 0, sizeof lookup);
    put32(player, PLAYER_CONTROLS, word_of(controls_record));
    put32(player, PLAYER_MESSAGE, word_of(message_target));
    put16(player, PLAYER_LIVES, 1);
    put32(player, PLAYER_GEAR, 1);
    put32(weapon_actor, ACTOR_CONTROLLER, word_of(player));
    put32(fire_state, STATE_FIRE_ENABLED, 1);
    put32(lookup, LOOKUP_VALUE, word_of(model_cell));
}

static int drawn(int weapon) {
    draws = 0;
    put16(player, PLAYER_SELECTED, (short)weapon);
    Weapon_DrawWeaponLookupModel(weapon_actor, fire_state, lookup);
    return draws;
}

int main(void) {
    int w, slot, viewport;

    lay_out_weapons();
    for (w = 0; w < WEAPONS; ++w) {
        /* a seat with the cartridge's own start (50 in slot 0) and nothing else */
        lay_out_player();
        put16(player, PLAYER_AMMO, 50);
        pinned_weapon = w;
        assert(Weapon_HoldPinned(player) == 1 && "a pinned seat is held");
        assert(get16(player, PLAYER_NEXT) == w && "the seat selects the pinned weapon");

        /* every slot the weapon draws on is supplied, so the weapon can fire */
        if (has_primary(w)) {
            slot = classes[w][0][0];
            assert(slot >= 0 && slot < AMMO_SLOTS);
            assert(get16(player, PLAYER_AMMO + 2 * slot) >= classes[w][0][3] && "the primary slot holds a use");
            /* the boomerang (1) has no ammunition count: the game answers -1 for it */
            if (w != 1) assert(Playerai_GetWeaponAmmo(player, w) > 0 && "the weapon reports ammunition");
        }
        if (has_alternate(w)) {
            slot = classes[w][1][0];
            assert(get16(player, PLAYER_AMMO + 2 * slot) >= classes[w][1][3] && "the alternate slot holds a use");
        }

        /* the first person model is drawn: once in the single view, and once for each seat of a split screen */
        for (viewport = 0; viewport < 4; ++viewport)
            assert(drawn(w) == 1 && "the first person model is drawn");
    }

    /* the draw rule itself: a weapon from 18 up with an empty slot draws nothing, and any weapon draws once it is held */
    for (w = 18; w < WEAPONS; ++w) {
        lay_out_player();
        assert(drawn(w) == 0 && "an empty weapon draws no model");
        put16(player, PLAYER_AMMO + 2 * classes[w][0][0], classes[w][0][3]);
        assert(drawn(w) == 1 && "a loaded weapon draws its model");
    }

    /* Firing every weapon, in plain host calls (no debugger inferior calls): a held seat spends the cost of one use of
       each fire mode, and the next hold supplies the slot again, so the weapon fires on every trigger pull. The Sentry
       Turret (21) is the tightest case: its slot holds one use, so a spent sentry must be resupplied or it never deploys. */
    for (w = 0; w < WEAPONS; ++w) {
        int mode, round;

        lay_out_player();
        pinned_weapon = w;
        for (round = 0; round < 3; ++round) {
            assert(Weapon_HoldPinned(player) == 1 && "a pinned seat is held in every round");
            for (mode = 0; mode < 2; ++mode) {
                if (mode == 0 ? !has_primary(w) : !has_alternate(w)) continue;
                slot = classes[w][mode][0];
                if (get16(player, PLAYER_AMMO + 2 * slot) < classes[w][mode][3])
                    fprintf(stderr, "weapon %d mode %d round %d slot %d holds %d, a use costs %d\n", w, mode, round, slot,
                            get16(player, PLAYER_AMMO + 2 * slot), classes[w][mode][3]);
                assert(get16(player, PLAYER_AMMO + 2 * slot) >= classes[w][mode][3] && "the slot holds a use before firing");
                assert(get16(player, PLAYER_AMMO + 2 * slot) <= classes[w][mode][1] && "the slot never exceeds its most");
            }
            /* the shots spend the slots (the fire modes may share one), after both modes were checked */
            for (mode = 0; mode < 2; ++mode) {
                if (mode == 0 ? !has_primary(w) : !has_alternate(w)) continue;
                put16(player, PLAYER_AMMO + 2 * classes[w][mode][0], 0);
            }
            assert(drawn(w) <= 1 && "a spent seat draws at most the one model");
        }
        assert(Weapon_HoldPinned(player) == 1 && "a spent seat is supplied again");
        assert(drawn(w) == 1 && "the weapon shows its model again once supplied");
    }
    /* the Sentry Turret's own slot: one use held, one use spent, one use supplied again */
    lay_out_player();
    pinned_weapon = 21;
    assert(Weapon_HoldPinned(player) == 1);
    assert(get16(player, PLAYER_AMMO + 2 * 5) == 1 && "the sentry slot holds exactly one use");
    put16(player, PLAYER_AMMO + 2 * 5, 0);
    assert(Weapon_HoldPinned(player) == 1);
    assert(get16(player, PLAYER_AMMO + 2 * 5) == 1 && "the sentry slot is resupplied to one use");
    assert(get16(player, PLAYER_NEXT) == 21 && "the seat keeps the sentry selected so it can deploy");

    puts("weapon viewmodel guest64: ok");
    return 0;
}
