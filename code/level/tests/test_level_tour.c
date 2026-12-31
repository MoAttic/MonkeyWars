/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The camera tour: no file, the flight with its cut and its loop, and each refusal. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <math.h>
#include <string.h>

#include "../../assets/tests/pack_fixture.h"
#include "level/level_tour.h"

#define YARD "levels/fixture/yard"
#define TOUR(loop, keys) "{\"schema\":\"motech.camera-tour/1\",\"loop\":" loop ",\"keys\":[" keys "]}"
#define AT(seconds, x) "{\"seconds\":" seconds ",\"position\":[" x ",2,0],\"target\":[" x ",1,-4]}"
#define CUT(seconds, x) "{\"cut\":true,\"seconds\":" seconds ",\"position\":[" x ",2,0],\"target\":[" x ",1,-4]}"
#define FLIGHT AT("0", "0") "," AT("2", "4") "," CUT("2", "10") "," AT("4", "20")

/** Writes one tour, or none for null, and loads it. */
static int load(const char *text, LevelTour **tour, char *why, size_t capacity) {
    char root[64];
    fx_tree(root, sizeof root);
    if (text)
        fx_write(root, "base", YARD "/camera-tour.json", text, strlen(text));
    MoTechVfs *vfs = fx_mount(root, nullptr);
    const int status = LevelTour_Load(vfs, YARD, tour, why, capacity);
    motech_vfs_destroy(vfs);
    fx_drop(root);
    return status;
}

/** The camera x in metres of the pack, held at -x by the game, after some seconds. Eye and target move as one. */
static float x_at(const LevelTour *tour, float seconds) {
    float eye[3] = {0}, target[3] = {0};
    CHECK(LevelTour_At(tour, seconds, eye, target));
    CHECK(eye[0] == target[0] && eye[1] == 100.0f && target[1] == 50.0f && target[2] == -200.0f);
    return eye[0] / -50.0f;
}

static void test_flight(void) {
    LevelTour *tour = nullptr;
    char why[256] = "";
    CHECK(load(TOUR("false", FLIGHT), &tour, why, sizeof why) == MOTECH_OK && tour);
    if (!tour)
        return;
    CHECK(LevelTour_Seconds(tour) == 4.0f && !LevelTour_Loops(tour));
    CHECK(x_at(tour, -1.0f) == 0.0f && x_at(tour, 1.0f) == 2.0f);
    CHECK(fabsf(x_at(tour, 1.999f) - 3.998f) < 0.001f);
    CHECK(x_at(tour, 2.0f) == 10.0f && x_at(tour, 3.0f) == 15.0f && x_at(tour, 4.0f) == 20.0f);
    float eye[3], target[3];
    CHECK(!LevelTour_At(tour, 4.5f, eye, target));
    LevelTour_Free(tour);

    CHECK(load(TOUR("true", FLIGHT), &tour, why, sizeof why) == MOTECH_OK && tour);
    if (!tour)
        return;
    CHECK(x_at(tour, 5.0f) == 2.0f && LevelTour_Loops(tour));
    LevelTour_Free(tour);
}

static void test_refusals(void) {
    static const char *const bad[] = {
        "",
        "{}",
        "{\"schema\":\"motech.camera-tour/2\",\"loop\":true,\"keys\":[" FLIGHT "]}",
        "{\"schema\":\"motech.camera-tour/1\",\"loop\":true,\"extra\":1,\"keys\":[" FLIGHT "]}",
        TOUR("1", FLIGHT),
        TOUR("true", AT("0", "0")),
        TOUR("true", AT("1", "0") "," AT("2", "1")),
        TOUR("true", AT("0", "0") "," AT("0", "1")),
        TOUR("true", AT("0", "0") "," CUT("0", "1")),
        TOUR("true", AT("0", "0") "," AT("2", "1") "," CUT("3", "2")),
        TOUR("true", CUT("0", "0") "," AT("2", "1")),
        TOUR("true", AT("0", "0") ",{\"seconds\":1,\"position\":[0,0],\"target\":[0,0,1]}"),
        TOUR("true", AT("0", "0") ",{\"seconds\":1,\"position\":[0,0,0],\"target\":[0,0,\"1\"]}"),
        TOUR("true", AT("0", "0") ",{\"cut\":false,\"seconds\":1,\"position\":[0,0,0],\"target\":[0,0,1]}"),
        TOUR("true", AT("0", "0") ",{\"seconds\":1,\"position\":[0,0,0],\"target\":[0,0,1],\"roll\":1}"),
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        LevelTour *tour = nullptr;
        char why[256] = "";
        CHECK(load(bad[i], &tour, why, sizeof why) == MOTECH_ERR_FORMAT && !tour);
        CHECK(strstr(why, YARD "/camera-tour.json: ") == why);
    }
}

int main(void) {
    LevelTour *tour = nullptr;
    char why[256] = "";
    CHECK(load(nullptr, &tour, why, sizeof why) == MOTECH_OK && !tour && !why[0]);
    test_flight();
    test_refusals();
    return failures ? 1 : 0;
}
