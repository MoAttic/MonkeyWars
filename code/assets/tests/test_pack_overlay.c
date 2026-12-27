/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The lighting overlay readers: every built in arena pair, the pack file that takes its place, and each refusal. */
#include <stdio.h>
#include <string.h>

#include "assets/pack_additive.h"
#include "assets/pack_overlay.h"
#include "pack_fixture.h"

/* The catalog seam: one arena of an invented pack at the first pack level. */
const Pack_Arena *Pack_ArenaByLevel(uint32_t level) {
    static const Pack_Arena yard = {.level = PACK_LEVEL_FIRST,
                                    .pack = "fixture",
                                    .id = "yard",
                                    .name = "fixture:yard",
                                    .title = "Yard",
                                    .directory = "levels/fixture/yard"};
    return level == PACK_LEVEL_FIRST ? &yard : nullptr;
}

#define SUN "{\"type\":\"directional\",\"color\":[1,1,1],\"intensity\":1,\"shadow\":true,\"direction\":[0,-2,0]}"
#define LAMP                                                                                                        \
    "{\"type\":\"point\",\"color\":[1,0.5,0],\"intensity\":2,\"shadow\":false,\"position\":[1,2,3],\"range\":4}"
#define SPOT                                                                                                        \
    "{\"type\":\"spot\",\"color\":[1,1,1],\"intensity\":1,\"shadow\":false,\"position\":[0,1,0],\"range\":2,"       \
    "\"direction\":[0,-1,0],\"cone\":0.5}"
#define RIG(lights) "{\"ambient\":[0.5,0.5,0.5],\"lights\":[" lights "]}"
#define LIGHTS(dynamic)                                                                                             \
    "{\"schema\":\"motech.lights/1\",\"authentic\":{\"ambient\":[1,1,1],\"lights\":[]},\"dynamic\":" dynamic "}"
#define FOG "{\"color\":[0.1,0.2,0.3],\"near\":2,\"far\":10}"
#define SKY "{\"top\":[0,0,1],\"horizon\":[1,0,0]}"
#define AIR(fog, sky, sampling)                                                                                     \
    "{\"schema\":\"motech.atmosphere/1\",\"fog\":" fog ",\"sky\":" sky ",\"sampling\":" sampling "}"

static int lights_of(const char *text, R_Rig *rig) { return Pack_OverlayParseLights(text, strlen(text), rig); }

static int air_of(const char *text, R_Rig *rig) { return Pack_OverlayParseAtmosphere(text, strlen(text), rig); }

static void test_parse(void) {
    R_Rig rig = {0};
    CHECK(lights_of(LIGHTS(RIG(SUN "," LAMP "," SPOT)), &rig) == MOTECH_OK);
    CHECK(rig.light_count == 3 && rig.lights[0].type == R_RIG_DIRECTIONAL && rig.lights[0].shadow &&
                   rig.lights[0].direction[1] == -1.0f);
    CHECK(rig.lights[1].position[2] == 150.0f && rig.lights[1].range == 200.0f && rig.lights[1].intensity == 2.0f);
    CHECK(rig.lights[2].type == R_RIG_SPOT && rig.lights[2].cone == 0.5f);
    CHECK(air_of(AIR(FOG, SKY, "\"bilinear\""), &rig) == MOTECH_OK && rig.fog_near == 100.0f &&
                   rig.fog_far == 500.0f && rig.sky_top[2] == 1.0f && rig.sky_horizon[0] == 1.0f &&
                   rig.sampling == R_RIG_BILINEAR);

    static const char *const bad_lights[] = {
        "",
        "{}",
        LIGHTS("{\"ambient\":[1,1,1]}"),
        LIGHTS(RIG("{\"type\":\"area\",\"color\":[1,1,1],\"intensity\":1,\"shadow\":false}")),
        LIGHTS(RIG("{\"type\":\"point\",\"color\":[1,1,1],\"intensity\":1,\"shadow\":false,\"position\":[0,0,0]}")),
        LIGHTS(RIG("{\"type\":\"point\",\"color\":[1,1],\"intensity\":1,\"shadow\":false,\"position\":[0,0,0],"
                   "\"range\":1}")),
        LIGHTS(RIG("{\"type\":\"directional\",\"color\":[1,1,1],\"intensity\":-1,\"shadow\":false,"
                   "\"direction\":[0,1,0]}")),
        LIGHTS(RIG("{\"type\":\"directional\",\"color\":[1,1,1],\"intensity\":1,\"shadow\":false,"
                   "\"direction\":[0,0,0]}")),
        LIGHTS(RIG("{\"type\":\"directional\",\"color\":[1,1,1],\"intensity\":1,\"shadow\":false,"
                   "\"direction\":[0,1,0],\"range\":3}")),
        "{\"schema\":\"motech.lights/2\",\"authentic\":" RIG("") ",\"dynamic\":" RIG("") "}",
        "{\"schema\":\"motech.lights/1\",\"dynamic\":" RIG("") "}",
        "{\"schema\":\"motech.lights/1\",\"authentic\":" RIG("") ",\"dynamic\":" RIG("") ",\"extra\":1}",
    };
    for (size_t i = 0; i < sizeof bad_lights / sizeof *bad_lights; ++i)
        CHECK(lights_of(bad_lights[i], &rig) == MOTECH_ERR_FORMAT);
    static const char *const bad_air[] = {
        AIR("{\"color\":[0,0,0],\"near\":5,\"far\":5}", SKY, "\"nearest\""),
        AIR(FOG, "{\"top\":[0,0,1]}", "\"nearest\""),
        AIR(FOG, SKY, "\"cubic\""),
        AIR(FOG, SKY, "3"),
        "{\"schema\":\"motech.atmosphere/1\",\"sky\":" SKY ",\"sampling\":\"nearest\"}",
    };
    for (size_t i = 0; i < sizeof bad_air / sizeof *bad_air; ++i)
        CHECK(air_of(bad_air[i], &rig) == MOTECH_ERR_FORMAT);
}

/** Every arena carries a whole pair, and a level past the arenas has none. The rigs hold a shadow casting sun and a fill and no
 * lamp: no arena states where its lights stand, so a lamp would light a wall that shows no source. */
static void test_built_in(void) {
    R_Rig rig;
    for (uint32_t id = 0; id < 36; ++id) {
        CHECK(Pack_OverlayLoad(nullptr, id, &rig) == MOTECH_OK);
        CHECK(rig.light_count == 2 && rig.lights[0].type == R_RIG_DIRECTIONAL && rig.lights[0].shadow &&
              rig.lights[1].type == R_RIG_DIRECTIONAL && !rig.lights[1].shadow);
    }
    CHECK(Pack_OverlayLoad(nullptr, 36, &rig) == MOTECH_ERR_NOT_FOUND);
}

/** A pack's pair takes the built in one's place, and one file of a pair alone or a bad file is refused. */
static void test_pack_pair(void) {
    char root[64];
    fx_tree(root, sizeof root);
    const char *lights = LIGHTS(RIG(LAMP));
    const char *air = AIR(FOG, SKY, "\"three-point\"");
    fx_write(root, "base", "levels/0003/lights.json", lights, strlen(lights));
    fx_write(root, "base", "levels/0003/atmosphere.json", air, strlen(air));
    fx_write(root, "base", "levels/0004/lights.json", lights, strlen(lights));
    fx_write(root, "base", "levels/0040/lights.json", "{}", 2);
    fx_write(root, "base", "levels/0040/atmosphere.json", air, strlen(air));
    MoTechVfs *vfs = fx_mount(root, nullptr);
    R_Rig rig;
    CHECK(Pack_OverlayLoad(vfs, 3, &rig) == MOTECH_OK && rig.light_count == 1); /* the pack's pair is read */
    CHECK(Pack_OverlayLoad(vfs, 4, &rig) == MOTECH_ERR_FORMAT);                 /* half a pair is refused */
    CHECK(Pack_OverlayLoad(vfs, 40, &rig) == MOTECH_ERR_FORMAT);                /* a bad file is refused */
    CHECK(Pack_OverlayLoad(vfs, 5, &rig) == MOTECH_OK && rig.light_count == 2); /* the built in pair stands in */
    motech_vfs_destroy(vfs);
    fx_drop(root);
}

/** A pack arena reads its own directory, keeps its underwater fog and has an authentic rig and no built in pair. */
static void test_pack_arena(void) {
    char root[64];
    fx_tree(root, sizeof root);
    const char *lights = "{\"schema\":\"motech.lights/1\",\"authentic\":" RIG(SUN) ",\"dynamic\":" RIG(LAMP "," LAMP) "}";
    const char *air = "{\"schema\":\"motech.atmosphere/1\",\"fog\":" FOG ",\"underwater\":" FOG ",\"sky\":" SKY
                      ",\"sampling\":\"nearest\"}";
    fx_write(root, "base", "levels/fixture/yard/lights.json", lights, strlen(lights));
    fx_write(root, "base", "levels/fixture/yard/atmosphere.json", air, strlen(air));
    MoTechVfs *vfs = fx_mount(root, nullptr);
    R_Rig rig;
    CHECK(Pack_OverlayLoad(vfs, PACK_LEVEL_FIRST, &rig) == MOTECH_OK && rig.light_count == 2);
    CHECK(rig.underwater && rig.underwater_near == 100.0f && rig.underwater_far == 500.0f &&
          rig.underwater_color[2] == 0.3f);
    CHECK(Pack_OverlayLoadAuthentic(vfs, PACK_LEVEL_FIRST, &rig) == MOTECH_OK && rig.light_count == 1 &&
          rig.lights[0].type == R_RIG_DIRECTIONAL);
    CHECK(Pack_OverlayLoad(vfs, PACK_LEVEL_FIRST + 1, &rig) == MOTECH_ERR_NOT_FOUND);
    CHECK(Pack_OverlayLoadAuthentic(vfs, 3, &rig) == MOTECH_ERR_NOT_FOUND);
    motech_vfs_destroy(vfs);
    fx_drop(root);
}

int main(void) {
    test_parse();
    test_built_in();
    test_pack_pair();
    test_pack_arena();
    return failures ? 1 : 0;
}
