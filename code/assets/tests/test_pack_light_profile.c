/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The reader of motech.light-profile/2: what the running game takes from a profile, in its own units, and every refusal. */
#include "assets/pack_light_profile.h"

#include <math.h>

#include "assets/pack_additive.h"
#include "pack_fixture.h"
#include "qcommon/com_sha256.h"

const Pack_Arena *Pack_ArenaByLevel(uint32_t level) {
    (void)level;
    return nullptr;
}

#define LAMP(name, live)                                                                                               \
    "{\"name\":\"" name "\",\"at\":{\"list\":\"level\",\"number\":0,\"move\":[1,2,-3]},\"color\":[1,0.5,0.25],"          \
    "\"intensity\":4,\"radius\":0.1,\"range\":10,\"shadow\":true,\"live\":" live "}"
#define SPOT                                                                                                           \
    "{\"name\":\"oil-beam\",\"at\":{\"list\":\"level\",\"number\":0,\"move\":[0,1,0]},\"color\":[0,1,0],\"intensity\":1,"      \
    "\"radius\":0.5,\"range\":20,\"shadow\":false,\"live\":true,\"direction\":[0,-1,0],\"inner\":30,\"outer\":60}"

static const char document[] =
    "{\"schema\":\"motech.light-profile/2\",\"level\":\"ragewars:0000\",\"scene\":{\"suns\":[{\"name\":\"sun\","
    "\"color\":[1,1,0.5],\"intensity\":2,\"direction\":[0,-1,0],\"angle\":0.5}],"
    "\"sky\":{\"color\":[0.5,0.5,1],\"intensity\":0.1,\"reach\":6,\"contact\":1},"
    "\"ground\":{\"color\":[1,0.5,0],\"intensity\":0.02},\"shadow_tint\":{\"color\":[0,0,1],\"intensity\":0.5},"
    "\"rim\":{\"color\":[1,1,1],\"intensity\":0.6,\"direction\":[0,0,1]},"
    "\"points\":[" LAMP("none-still", "false") "," LAMP("caged-live", "true") "],\"spots\":[" SPOT "],"
    "\"glows\":[{\"texture\":\"images/lava.png\",\"color\":[1,0,0],\"intensity\":3}]},"
    "\"baked\":{\"texels_per_metre\":8,\"rays\":256,\"bounces\":2},"
    "\"look\":{\"style\":\"high-contrast\",\"floor\":{\"percentile\":10,\"match\":1},\"ceiling\":0.9,"
    "\"key_to_fill\":{\"least\":2,\"most\":40}}}";

static bool near(float a, float b) { return fabsf(a - b) <= 1e-4f * fmaxf(1.0f, fabsf(b)); }

static void test_whole_profile(void) {
    static constexpr float PI = 3.14159265358979f;
    Pack_LightProfile p;
    char why[200];
    CHECK(Pack_LightProfileParse(document, strlen(document), "ragewars:0000", &p, why, sizeof why) == MOTECH_OK);
    if (why[0])
        (void)fprintf(stderr, "%s\n", why);
    CHECK(p.light_count == 3 && p.baked_light_count == 1);
    CHECK(strcmp(p.names[0], "sun") == 0 && strcmp(p.names[1], "caged-live") == 0 && strcmp(p.names[2], "oil-beam") == 0);

    CHECK(p.lights[0].type == MOTECH_LIGHT_DIRECTIONAL && near(p.lights[0].intensity, 2.0f * PI));
    CHECK((p.lights[0].flags & (uint32_t)MOTECH_LIGHT_NO_SHADOW) == 0);
    CHECK(near(p.lights[0].source_radius, tanf(0.25f * PI / 180.0f)) && near(p.level.exposure, 1.0f));

    /* 50 units a metre: lengths times 50, and a lamp's strength times its square and pi. */
    CHECK(p.lights[1].type == MOTECH_LIGHT_POINT && near(p.lights[1].position.x, 50.0f) &&
          near(p.lights[1].position.z, -150.0f));
    CHECK(near(p.lights[1].intensity, 4.0f * PI * 2500.0f) && near(p.lights[1].attenuation.range, 500.0f) &&
          near(p.lights[1].source_radius, 5.0f));
    CHECK(p.lights[2].type == MOTECH_LIGHT_SPOT && near(p.lights[2].outer_cone, PI / 3.0f) &&
          p.lights[2].flags == MOTECH_LIGHT_NO_SHADOW);

    CHECK(near(p.level.sky.z, 0.1f) && near(p.level.ground.x, 0.02f) && near(p.level.shadow_tint.z, 0.5f * PI));
    CHECK(near(p.level.rim.x, 0.6f) && near(p.level.rim_direction.z, 1.0f) && near(p.level.ceiling, 0.9f));
    MoTechLightStyle style;
    CHECK(motech_light_style_get(MOTECH_LIGHT_STYLE_HIGH_CONTRAST, &style) && near(p.level.style.sky.x, style.sky.x));
    char digest[PACK_LIGHT_DIGEST_BYTES];
    Com_SHA256(document, strlen(document), digest);
    CHECK(strcmp(digest, p.digest) == 0);
}

static void test_refusals(void) {
    static const struct {
        const char *from, *to;
    } rows[] = {{"light-profile/2", "light-profile/1"},
                {"ragewars:0000", "ragewars:0001"},
                {"\"ground\":{", "\"floor\":{"},
                {"\"rim\":{\"color\":[1,1,1]", "\"rim\":{\"color\":[0,0,0]"},
                {"\"direction\":[0,0,1]", "\"direction\":[0,0,2]"},
                {"[0.5,0.5,1]", "[0.5,0.5,1.5]"},
                {"\"name\":\"none-still\"", "\"name\":\"caged-live\""},
                {"\"name\":\"none-still\"", "\"name\":\"none-Still\""},
                {"\"list\":\"level\"", "\"list\":\"starts\""},
                {"\"radius\":0.5,\"range\":20", "\"radius\":0.5,\"range\":0.4"},
                {"\"inner\":30", "\"inner\":60"},
                {"\"shadow\":true", "\"shadow\":1"},
                {"\"intensity\":4", "\"intensity\":0"},
                {"\"intensity\":4", "\"intensity\":4,\"cone\":1"},
                {"\"rays\":256", "\"rays\":8"},
                {"\"ceiling\":0.9", "\"ceiling\":1.2"},
                {"high-contrast", "neon"},
                {"\"least\":2", "\"least\":40"},
                {"{\"schema\"", "{{\"schema\""}};
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        char text[4096], why[200];
        const char *at = strstr(document, rows[i].from);
        CHECK(at != nullptr);
        if (!at)
            continue;
        CHECK(snprintf(text, sizeof text, "%.*s%s%s", (int)(at - document), document, rows[i].to,
                       at + strlen(rows[i].from)) < (int)sizeof text);
        Pack_LightProfile p;
        const int status = Pack_LightProfileParse(text, strlen(text), "ragewars:0000", &p, why, sizeof why);
        if (status != MOTECH_ERR_FORMAT)
            (void)fprintf(stderr, "row %zu gave %d\n", i, status);
        CHECK(status == MOTECH_ERR_FORMAT && why[0] && p.light_count == 0);
    }
    Pack_LightProfile p;
    CHECK(Pack_LightProfileParse(nullptr, 0, "ragewars:0000", &p, nullptr, 0) == MOTECH_ERR_INVALID);
}

/** Nine live lamps are one too many, and eight are not. */
static void test_live_limit(void) {
    const char *from = strstr(document, LAMP("none-still", "false"));
    CHECK(from != nullptr);
    if (!from)
        return;
    for (int extra = 6; extra <= 7; ++extra) {
        char text[8192];
        size_t used = (size_t)snprintf(text, sizeof text, "%.*s", (int)(from - document), document);
        for (int i = 0; i < extra; ++i) {
            char name[16];
            CHECK(snprintf(name, sizeof name, "none-l%d", i) < (int)sizeof name);
            used += (size_t)snprintf(text + used, sizeof text - used,
                                     "{\"name\":\"%s\",\"at\":{\"list\":\"level\",\"number\":0,\"move\":[0,0,0]},"
                                     "\"color\":[1,1,1],\"intensity\":1,\"radius\":0.1,\"range\":5,\"shadow\":true,"
                                     "\"live\":true}%s",
                                     name, i + 1 < extra ? "," : "");
        }
        CHECK(snprintf(text + used, sizeof text - used, "%s", from + strlen(LAMP("none-still", "false"))) <
              (int)(sizeof text - used));
        Pack_LightProfile p;
        char why[200];
        /* The document has two live lamps of its own. */
        const int status = Pack_LightProfileParse(text, strlen(text), "ragewars:0000", &p, why, sizeof why);
        CHECK(status == (extra == 6 ? MOTECH_OK : MOTECH_ERR_FORMAT));
        CHECK(p.light_count == (extra == 6 ? 9u : 0u));
    }
}

static void test_file(void) {
    char root[64], why[200];
    fx_tree(root, sizeof root);
    fx_write(root, "base", "levels/ragewars-light/0000/light_profile.json", document, strlen(document));
    MoTechVfs *vfs = fx_mount(root, nullptr);
    Pack_LightProfile p;
    CHECK(Pack_LightProfileLoad(vfs, 0, &p, why, sizeof why) == MOTECH_OK && p.light_count == 3);
    CHECK(Pack_LightProfileLoad(vfs, 1, &p, why, sizeof why) == MOTECH_ERR_NOT_FOUND);
    CHECK(Pack_LightProfileLoad(vfs, PACK_LEVEL_FIRST, &p, why, sizeof why) == MOTECH_ERR_NOT_FOUND);
    motech_vfs_destroy(vfs);
    fx_drop(root);
}

int main(void) {
    test_whole_profile();
    test_refusals();
    test_live_limit();
    test_file();
    if (failures)
        (void)fprintf(stderr, "%d checks failed\n", failures);
    return failures ? 1 : 0;
}
