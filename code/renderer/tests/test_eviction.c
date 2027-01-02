/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The registry under the holders of MoTech (motech/hold.h): thousands of textures come and go, the
 * bytes stay bounded, a held texture keeps its pixels and every registration is accounted for. */
#include "motech/hold.h"
#include "renderer/r_draw.h"
#include "test_check.h"
#include <stdio.h>
#include <string.h>

enum { SIDE = 8, BYTES = SIDE * SIDE * 4 };

/* The picture of a number: its texels differ from those of every other number. */
static void picture(uint32_t number, uint8_t out[BYTES]) {
    for (size_t i = 0; i < BYTES; ++i)
        out[i] = (uint8_t)(i * 7u);
    memcpy(out, &number, sizeof number);
}

static bool shows(R_TextureHandle handle, uint32_t number) {
    uint8_t want[BYTES];
    picture(number, want);
    const R_Texture *texture = R_TextureFromHandle(handle);
    return texture && texture->width == SIDE && !memcmp(texture->rgba8, want, BYTES);
}

static R_TextureHandle registered(uint32_t number) {
    uint8_t texels[BYTES];
    picture(number, texels);
    return R_RegisterTexture(SIDE, SIDE, texels);
}

static void give_back(void *user, uint32_t texture) {
    (void)user;
    R_ReleaseTexture(texture);
}

static void table_up(R_Build *build) {
    R_CommandList none = {0};
    Test_Check(R_BuildPasses(&none, build, NULL, 0, 64, 64, NULL, R_TEXFILTER_HARDWARE),
               "the table is built");
}

static void name_of(char out[static 24], uint32_t number) {
    const int length = snprintf(out, 24, "image/%u", number);
    Test_Check(length > 0 && length < 24, "the name fits");
}

/* Thousands of places emptied in any order are all taken again before the table grows. */
static void places_are_reused(void) {
    enum { MANY = 5000 };
    static R_TextureHandle handles[MANY];
    R_RegistryClear();
    for (uint32_t i = 0; i < MANY; ++i)
        handles[i] = registered(i);
    for (uint32_t round = 1; round <= 4; ++round) {
        for (uint32_t i = 0; i < MANY; ++i) {
            const uint32_t at = i * 7u % MANY;
            R_ReleaseTexture(handles[at]);
        }
        Test_Check(R_RegistryTexelBytes() == 0, "every place is empty");
        for (uint32_t i = 0; i < MANY; ++i)
            handles[i] = registered(round * MANY + i);
        Test_Check(R_RegistryTextureCount() == MANY, "the emptied places are taken, none is added");
        for (uint32_t i = 0; i < MANY; i += 11)
            Test_Check(shows(handles[i], round * MANY + i) && R_TextureUses(handles[i]) == 1,
                       "each holds its picture");
    }
    R_RegistryClear();
}

/* Levels of keyed textures load and unload, some of them shared: one registration each, two levels
 * of bytes at most. */
static void levels_stay_bounded(void) {
    enum { LEVELS = 200, OWN = 40, SHARED = 10, ONE = OWN + SHARED };
    R_RegistryClear();
    const MoTechHoldHost host = {.release = give_back};
    MoTechHoldKeys *keys = NULL;
    Test_Check(motech_hold_keys_create(&host, &keys) == MOTECH_OK, "keys");
    R_Build build = {0};
    uint32_t held[ONE] = {0}, numbers[ONE] = {0}, next[ONE];
    for (uint32_t level = 0; level < LEVELS; ++level) {
        for (uint32_t i = 0; i < ONE; ++i) {
            const uint32_t number = i < SHARED ? i : 1000u + level * OWN + i;
            char name[24];
            name_of(name, number);
            if (motech_hold_keys_use(keys, name, &next[i]) != MOTECH_OK)
                Test_Check(motech_hold_keys_add(keys, name, registered(number), &next[i]) ==
                               MOTECH_OK,
                           "a new image");
            numbers[i] = number;
        }
        Test_Check(R_RegistryTexelBytes() <= (size_t)(ONE + OWN) * BYTES, "two levels at most");
        for (uint32_t i = 0; level && i < ONE; ++i)
            motech_hold_keys_done(keys, held[i]);
        memcpy(held, next, sizeof held);
        table_up(&build);
        for (uint32_t i = 0; i < ONE; ++i) {
            Test_Check(shows(held[i], numbers[i]) && R_TextureUses(held[i]) == 1,
                       "a texture in use is the one it was");
            Test_Check(
                !memcmp(build.table[held[i]].rgba8, R_TextureFromHandle(held[i])->rgba8, BYTES),
                "in the table too");
        }
    }
    for (uint32_t i = 0; i < ONE; ++i)
        motech_hold_keys_done(keys, held[i]);
    table_up(&build);
    Test_Check(R_RegistryTexelBytes() == 0 && motech_hold_keys_stats(keys).places == 0,
               "nothing is left");
    motech_hold_keys_destroy(keys);
    R_BuildRelease(&build);
    R_RegistryClear();
}

/* A long walk through pictures under a budget: the recent ones stay whole, the rest give their
 * texels back. */
static void drawn_pictures_stay_bounded(void) {
    enum { WALK = 6000, EACH = 12, BUDGET = 64 * BYTES };
    R_RegistryClear();
    const MoTechHoldHost host = {.release = give_back};
    MoTechHoldCache *cache = NULL;
    Test_Check(motech_hold_cache_create(&host, &cache) == MOTECH_OK, "a cache");
    for (uint32_t step = 0; step < WALK / EACH; ++step) {
        motech_hold_cache_next(cache, BUDGET);
        uint32_t drawn[EACH];
        for (uint32_t i = 0; i < EACH; ++i) {
            const uint32_t number = step * EACH + i;
            drawn[i] = registered(number);
            Test_Check(motech_hold_cache_draw(cache, drawn[i], BYTES) == MOTECH_OK, "drawn");
        }
        for (uint32_t i = 0; i < EACH; ++i)
            Test_Check(shows(drawn[i], step * EACH + i) && R_TextureUses(drawn[i]) == 1,
                       "what the frame draws is whole");
        Test_Check(R_RegistryTexelBytes() <= BUDGET + 2 * EACH * BYTES,
                   "bounded by the budget and two frames");
    }
    Test_Check(R_RegistryTextureCount() <= BUDGET / BYTES + 2 * EACH, "and so are the places");
    motech_hold_cache_destroy(cache);
    Test_Check(R_RegistryTexelBytes() == 0, "the cache gives everything back");
    R_RegistryClear();
}

int main(void) {
    places_are_reused();
    levels_stay_bounded();
    drawn_pictures_stay_bounded();
    return 0;
}
