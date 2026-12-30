/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The JSON documents of packs and servers, and the text form of a match. */
#include <stdlib.h>
#include <string.h>

#include "assets/pack_additive.h"
#include "assets/pack_light_profile.h"
#include "assets/pack_overlay.h"
#include "assets/pack_sky.h"
#include "assets/pack_weapon.h"
#include "fuzz.h"
#include "motech/status.h"
#include "qcommon/com_content.h"
#include "qcommon/com_json.h"
#include "qcommon/com_matchspec.h"
#include "readers.h"
#include "trials/trials_graph.h"

enum { WHY_BYTES = 256 };

/** Tells whether the text of a document reads back and is written as the same text. */
static bool reads_back(const char *text, size_t length) {
    size_t again_length = 0;
    char *again = nullptr;
    Com_Json *document = Com_JsonParse(text, length);
    if (document != nullptr) {
        again = Com_JsonDump(document, -1, &again_length);
    }
    const bool same = again != nullptr && again_length == length && memcmp(text, again, length) == 0;
    free(again);
    Com_JsonFree(document);
    return same;
}

static const char *read_json(const uint8_t *bytes, size_t size) {
    Com_Json *document = Com_JsonParse((const char *)bytes, size);
    if (document == nullptr) {
        return nullptr;
    }
    size_t length = 0;
    char *text = Com_JsonDump(document, -1, &length);
    Com_JsonFree(document);
    const bool holds = text == nullptr || reads_back(text, length);
    free(text);
    return Fuzz_Promise(holds, "a written document reads back as it was");
}

static const char *read_content(const uint8_t *bytes, size_t size) {
    char why[WHY_BYTES];
    Com_ContentManifest first;
    Com_ContentManifest second = {0};
    if (!Com_ContentRead((const char *)bytes, size, &first, why, sizeof why)) {
        return nullptr;
    }
    size_t length = 0;
    char *text = Com_ContentWrite(&first, &length);
    bool holds = text != nullptr && Com_ContentRead(text, length, &second, why, sizeof why);
    if (holds) {
        Com_ContentAnswer answer;
        holds = Com_ContentCompare(&first, &second, &answer) == COM_CONTENT_MATCH;
        Com_ContentFree(&second);
    }
    free(text);
    Com_ContentFree(&first);
    return Fuzz_Promise(holds, "a header is written, reads back and matches itself");
}

static bool has_file(void *user, const char *path) {
    (void)user;
    (void)path;
    return true;
}

static const char *read_weapon(const uint8_t *bytes, size_t size) {
    static const Pack_AmmoPool pool = {.id = "cells", .title = "Cells", .kind = PACK_POOL_SHARED, .max = 60,
                                       .start = 24, .pickup_amount = 12, .fallback = PACK_AMMO_BULLETS};
    static const Pack_WeaponSource source = {.has = has_file, .pools = &pool, .pool_count = 1};
    char why[WHY_BYTES];
    Pack_WeaponSpec spec;
    if (Pack_WeaponParse(bytes, size, "zapper", &source, &spec, why, sizeof why) == MOTECH_OK) {
        Pack_WeaponFree(&spec);
    }
    return nullptr;
}

static const char *read_sky(const uint8_t *bytes, size_t size) {
    char why[WHY_BYTES];
    Pack_Sky sky;
    const bool read = Pack_SkyParse((const char *)bytes, size, &sky, why, sizeof why) == MOTECH_OK;
    if (!read) {
        return Fuzz_Promise(sky.layer_count == 0, "a refused sky is empty");
    }
    return Fuzz_Promise(sky.layer_count >= 1 && sky.layer_count <= PACK_SKY_LAYERS, "a sky has its layers");
}

static const char *read_light_profile(const uint8_t *bytes, size_t size) {
    char why[WHY_BYTES];
    static Pack_LightProfile profile;
    (void)Pack_LightProfileParse(bytes, size, "ragewars:0000", &profile, why, sizeof why);
    const bool fits = profile.light_count <= sizeof profile.lights / sizeof profile.lights[0];
    return Fuzz_Promise(fits && profile.baked_light_count <= PACK_LAMPS_MAX, "a profile has room for its lamps");
}

static const char *read_lights(const uint8_t *bytes, size_t size) {
    static R_Rig rig;
    rig = (R_Rig){0};
    (void)Pack_OverlayParseLights(bytes, size, &rig);
    return Fuzz_Promise(rig.light_count <= R_RIG_MAX_LIGHTS, "a rig has room for its lights");
}

static const char *read_atmosphere(const uint8_t *bytes, size_t size) {
    static R_Rig rig;
    rig = (R_Rig){0};
    (void)Pack_OverlayParseAtmosphere(bytes, size, &rig);
    return nullptr;
}

static const char *read_graph(const uint8_t *bytes, size_t size) {
    static const Pack_Arena arena = {.level = PACK_LEVEL_FIRST, .pack = "fixture", .id = "yard",
                                     .name = "fixture:yard", .modes = PACK_MODES_OFFERED};
    static const Pack_Character fighter = {.pack = "fixture", .id = "scout", .name = "fixture:scout"};
    static const Pack_Additive pack = {.id = "fixture", .title = "Fixture", .arenas = &arena, .arena_count = 1,
                                       .characters = &fighter, .character_count = 1};
    static TrialsPage page;
    char why[WHY_BYTES];
    TrialsProvider *graph = nullptr;
    if (Trials_GraphRead(&pack, "gauntlet", (const char *)bytes, size, &graph, why, sizeof why) != MOTECH_OK) {
        return Fuzz_Promise(graph == nullptr, "a refused graph gives none");
    }
    const bool holds = graph->page(graph->self, 0, 0, nullptr, &page) == MOTECH_OK;
    Trials_GraphFree(graph);
    return Fuzz_Promise(holds, "a graph has a first page");
}

static const char *read_match(const uint8_t *bytes, size_t size) {
    static char text[COM_MATCH_TEXT_BYTES];
    static char again[COM_MATCH_TEXT_BYTES];
    char why[WHY_BYTES];
    Com_MatchSpec spec;
    if (size >= sizeof text) {
        return nullptr;
    }
    memcpy(text, bytes, size);
    text[size] = '\0';
    if (!Com_MatchSpecParse(&spec, text, why, sizeof why)) {
        return nullptr;
    }
    if (Com_MatchSpecFormat(&spec, text, sizeof text) == 0 || !Com_MatchSpecParse(&spec, text, why, sizeof why)) {
        return "a match that was read is written and read again";
    }
    (void)Com_MatchSpecFormat(&spec, again, sizeof again);
    return Fuzz_Promise(strcmp(text, again) == 0, "equal matches give equal text");
}

static const char *parse(const uint8_t *bytes, size_t size) {
    static const FuzzReader readers[] = {read_json,   read_content,    read_weapon, read_sky,  read_light_profile,
                                         read_lights, read_atmosphere, read_graph,  read_match};
    return Fuzz_Read(readers, sizeof readers / sizeof readers[0], bytes, size);
}

static const MoTechFuzzParser PARSER = {.parse = parse};
const MoTechFuzzTarget motech_fuzz_target = {.parser = &PARSER};
