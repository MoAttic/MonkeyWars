/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The reader of motech.sky/1: the values it takes, every refusal and the file of an arena. */
#include "assets/pack_sky.h"

#include "pack_fixture.h"

/* The document of the importer for a Turok 1 arena. */
static const char document[] =
    "{\"schema\":\"motech.sky/1\",\"texture\":\"textures/turok1/sky_0004.png\",\"rise\":0.5,\"slide\":0.25,"
    "\"drift\":[0.2304,-0.4608],\"fade\":[0.768,3.072],\"reach\":20.48,"
    "\"layers\":[{\"height\":6.8403,\"tile\":13.6533,\"opacity\":0.7843},"
    "{\"height\":4.1779,\"tile\":27.3067,\"opacity\":0.498}]}";

static void test_whole_document(void) {
    Pack_Sky sky;
    char why[200];
    CHECK(Pack_SkyParse(document, strlen(document), &sky, why, sizeof why) == MOTECH_OK);
    CHECK(!why[0]);
    CHECK(strcmp(sky.texture, "textures/turok1/sky_0004.png") == 0);
    CHECK(sky.rise == 0.5f && sky.slide == 0.25f && sky.reach == 20.48f);
    CHECK(sky.drift[0] == 0.2304f && sky.drift[1] == -0.4608f);
    CHECK(sky.fade[0] == 0.768f && sky.fade[1] == 3.072f);
    CHECK(sky.layer_count == 2);
    CHECK(sky.layers[0].height == 6.8403f && sky.layers[0].tile == 13.6533f && sky.layers[0].opacity == 0.7843f);
    CHECK(sky.layers[1].height == 4.1779f && sky.layers[1].tile == 27.3067f && sky.layers[1].opacity == 0.498f);
}

static void test_refusals(void) {
    static const struct {
        const char *from, *to;
    } rows[] = {{"{\"schema\"", "{{\"schema\""},
                {"motech.sky/1", "motech.sky/2"},
                {"\"schema\":\"motech.sky/1\",", ""},
                {"\"reach\":20.48", "\"reach\":20.48,\"glow\":1"},
                {"\"texture\":\"textures/turok1/sky_0004.png\"", "\"texture\":\"\""},
                {"textures/turok1", "/textures/turok1"},
                {"textures/turok1", "textures/.."},
                {"\"rise\":0.5", "\"rise\":1.5"},
                {"\"rise\":0.5", "\"rise\":\"0.5\""},
                {"\"slide\":0.25", "\"slide\":-0.1"},
                {"[0.2304,-0.4608]", "[0.2304]"},
                {"[0.768,3.072]", "[3.072,0.768]"},
                {"[0.768,3.072]", "[-1,3.072]"},
                {"\"reach\":20.48", "\"reach\":0"},
                {"\"tile\":13.6533", "\"tile\":0"},
                {"\"opacity\":0.498", "\"opacity\":1.5"},
                {",\"opacity\":0.498", ""},
                {"\"height\":4.1779", "\"height\":4.1779,\"wind\":1"},
                {"\"layers\":[", "\"layers\":[],\"spare\":["},
                {"\"layers\":[", "\"layers\":[{\"height\":1,\"tile\":1,\"opacity\":1},{\"height\":1,\"tile\":1,"
                                 "\"opacity\":1},{\"height\":1,\"tile\":1,\"opacity\":1},"}};
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        char text[2048], why[200];
        const char *at = strstr(document, rows[i].from);
        CHECK(at != nullptr);
        if (!at)
            continue;
        CHECK(snprintf(text, sizeof text, "%.*s%s%s", (int)(at - document), document, rows[i].to,
                       at + strlen(rows[i].from)) < (int)sizeof text);
        Pack_Sky sky;
        const int status = Pack_SkyParse(text, strlen(text), &sky, why, sizeof why);
        if (status != MOTECH_ERR_FORMAT)
            (void)fprintf(stderr, "row %zu gave %d\n", i, status);
        CHECK(status == MOTECH_ERR_FORMAT && why[0] && sky.layer_count == 0 && !sky.texture[0]);
    }
    Pack_Sky sky;
    CHECK(Pack_SkyParse(nullptr, 0, &sky, nullptr, 0) == MOTECH_ERR_INVALID);
}

static void test_file(void) {
    char root[64], why[200];
    fx_tree(root, sizeof root);
    fx_write(root, "base", "levels/turok1/l01-pools/sky.json", document, strlen(document));
    fx_write(root, "base", "levels/turok1/l02/sky.json", "{}", 2);
    MoTechVfs *vfs = fx_mount(root, nullptr);
    Pack_Sky sky;
    CHECK(Pack_SkyLoad(vfs, "levels/turok1/l01-pools", &sky, why, sizeof why) == MOTECH_OK && sky.layer_count == 2);
    CHECK(Pack_SkyLoad(vfs, "levels/turok1/l01", &sky, why, sizeof why) == MOTECH_ERR_NOT_FOUND && !why[0]);
    CHECK(Pack_SkyLoad(vfs, "levels/turok1/l02", &sky, why, sizeof why) == MOTECH_ERR_FORMAT && why[0]);
    CHECK(Pack_SkyLoad(nullptr, "levels/turok1/l01", &sky, why, sizeof why) == MOTECH_ERR_INVALID);
    motech_vfs_destroy(vfs);
    fx_drop(root);
}

int main(void) {
    test_whole_document();
    test_refusals();
    test_file();
    if (failures)
        (void)fprintf(stderr, "%d checks failed\n", failures);
    return failures ? 1 : 0;
}
