/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The registry of the pickups (monkeywars.pickup/1): the set of the game, the reader with every refusal, and which look answers for
 * a theme and a mode. */
#include "assets/pack_pickup.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "qcommon/com_format.h"
#include "tests/test_check.h"

#define MOTION "\"animation\":{\"spin\":90,\"bob_height\":0.2,\"bob_seconds\":2,\"scale\":1.5,\"pulse\":0.1,\"pulse_seconds\":1}"
#define LOOK(model, more) "{\"model\":\"models/fixture/" model ".glb\"," MOTION more "}"
#define LIGHT ",\"light\":{\"color\":[1,0.5,0],\"radius\":4,\"intensity\":2}"
#define ICON ",\"icon\":\"images/fixture/medkit.png\""

static const char document[] =
    "{\"schema\":\"monkeywars.pickup/1\",\"pack\":\"fixture\",\"pickups\":["
    "{\"id\":\"health_25\",\"role\":\"health\",\"base\":" LOOK("base", ICON LIGHT) ",\"singleplayer\":" LOOK("solo", "")
    ",\"multiplayer\":" LOOK("arena", "") "},"
    "{\"id\":\"ammo_bullets\",\"role\":\"ammo\",\"base\":" LOOK("clip", "") ",\"singleplayer\":" LOOK("solo", "") "},"
    "{\"id\":\"vest\",\"role\":\"armor\",\"base\":" LOOK("base", "") "}]}";

static const char *served; /* pickups.json of the pack, nullptr for a pack without one */
static Pack_Additive packs[] = {{.id = "fixture"}, {.id = "spare"}};

/**
 * Holds every file of the pack but those named gone.
 * @param vfs Where the pack is mounted.
 * @param path The path.
 * @return True for a file that is there.
 */
bool motech_vfs_exists(const MoTechVfs *vfs, const char *path)
{
    (void)vfs;
    if (!strcmp(path, "data/fixture/pickups.json")) return served != nullptr;
    return strstr(path, "/fixture/") && !strstr(path, "gone");
}

/**
 * Serves the document of the test.
 * @param vfs Where the pack is mounted.
 * @param path The path.
 * @param data Receives a copy.
 * @param size Receives its length.
 * @return MOTECH_OK.
 */
int motech_vfs_read(const MoTechVfs *vfs, const char *path, void **data, size_t *size)
{
    (void)vfs;
    Test_Check(!strcmp(path, "data/fixture/pickups.json"), "only the document of the pack is read");
    *size = strlen(served);
    *data = malloc(*size);
    Test_Check(*data != nullptr, "the document is copied");
    memcpy(*data, served, *size);
    return MOTECH_OK;
}

/**
 * Releases a copy.
 * @param data The copy.
 */
void motech_vfs_free(void *data)
{
    free(data);
}

/**
 * Counts the packs of the test.
 * @return The count.
 */
size_t Pack_AdditiveCount(void)
{
    return sizeof packs / sizeof packs[0];
}

/**
 * Gives a pack of the test.
 * @param index Its place.
 * @return The pack.
 */
const Pack_Additive *Pack_AdditiveAt(size_t index)
{
    return &packs[index];
}

/**
 * Asks the registry and checks the pack and the model that answer.
 * @param theme The theme.
 * @param id The pickup.
 * @param mode The mode.
 * @param pack The pack that has to answer.
 * @param model The model it has to name.
 */
static void expect(const char *theme, const char *id, Pack_PickupMode mode, const char *pack, const char *model)
{
    Pack_PickupView view;
    Test_Check(Pack_PickupResolve(theme, id, mode, &view), "the pickup is known");
    Test_Check(!strcmp(view.pack, pack) && !strcmp(view.def->id, id), "the right pack answers");
    Test_Check(!strcmp(view.look->model, model), "with the look of the mode");
    Test_Check((view.look->native.model != 0) == (pack[0] == '\0'), "only the game names a model by number");
}

/**
 * Checks each pickup of the game against what its tables named before the registry held them.
 */
static void test_game_set(void)
{
    static const struct {
        uint32_t first, last, sound, announce;
        Pack_PickupRole role;
    } spans[] = {
        {2123, 2125, 3596, 0, PACK_ROLE_WEAPON},  {2127, 2127, 3596, 0, PACK_ROLE_WEAPON},
        {3012, 3013, 3510, 0, PACK_ROLE_AMMO},    {3014, 3015, 3500, 0, PACK_ROLE_AMMO},
        {3016, 3017, 3520, 0, PACK_ROLE_AMMO},    {1701, 1702, 1, 0, PACK_ROLE_HEALTH},
        {1703, 1704, 1, 299, PACK_ROLE_HEALTH},   {1720, 1720, 1, 0, PACK_ROLE_HEALTH},
        {1721, 1722, 3560, 0, PACK_ROLE_HEALTH},  {1723, 1723, 3570, 0, PACK_ROLE_HEALTH},
        {1705, 1706, 1, 0, PACK_ROLE_POWERUP},    {3033, 3048, 3580, 0, PACK_ROLE_AMMO},
        {1800, 1803, 1, 299, PACK_ROLE_POWERUP},  {1807, 1807, 1, 299, PACK_ROLE_POWERUP},
        {4380, 4384, 1, 299, PACK_ROLE_POWERUP},  {4400, 4404, 1, 299, PACK_ROLE_KEY},
        {4500, 4500, 1, 299, PACK_ROLE_KEY},      {3030, 3030, 3598, 0, PACK_ROLE_POWERUP},
        {3031, 3031, 710, 0, PACK_ROLE_FLAG},     {3032, 3032, 3530, 0, PACK_ROLE_POWERUP},
    };
    size_t count = 0;
    for (size_t i = 0; i < sizeof spans / sizeof spans[0]; ++i) {
        for (uint32_t item = spans[i].first; item <= spans[i].last; ++item, ++count) {
            const Pack_PickupDef *def = Pack_PickupByItem(item);
            Test_Check(def != nullptr && def->role == spans[i].role, "each item of the game is registered by its role");
            const Pack_PickupLook *look = &def->looks[PACK_PICKUP_BASE];
            Test_Check(look->native.model == item && look->native.sound == spans[i].sound &&
                           look->native.announce == spans[i].announce && look->native.effect == 285,
                       "with the model and the sounds it always had");
            Test_Check(look->motion.spin == PACK_PICKUP_GAME_SPIN && look->motion.scale == 1 && look->motion.bob_height == 0 &&
                           look->motion.pulse == 0 && look->light.radius == 0,
                       "and it only turns");
            for (int mode = 0; mode < PACK_PICKUP_MODES; ++mode) expect("", def->id, (Pack_PickupMode)mode, "", "");
        }
    }
    Test_Check(count == 55 && Pack_PickupsOf("")->count == count, "the set of the game holds these pickups and no other");
    Test_Check(!Pack_PickupByItem(0) && !Pack_PickupByItem(5000) && !Pack_PickupByItem(2126), "any other item is no pickup");
}

/**
 * Checks which look answers for each theme and mode.
 */
static void test_looks(void)
{
    char why[320] = "";
    served = document;
    Test_Check(Pack_PickupsOpen(nullptr, why, sizeof why) == MOTECH_OK && !why[0], "the packs are read");
    Test_Check(Pack_PickupsOpen(nullptr, why, sizeof why) == MOTECH_OK, "and read again at a second start");
    Test_Check(Pack_PickupsOf("fixture")->count == 3 && !Pack_PickupsOf("spare"), "a pack may bring no pickups");

    expect("fixture", "health_25", PACK_PICKUP_SINGLEPLAYER, "fixture", "models/fixture/solo.glb");
    expect("fixture", "health_25", PACK_PICKUP_MULTIPLAYER, "fixture", "models/fixture/arena.glb");
    expect("fixture", "health_25", PACK_PICKUP_BASE, "fixture", "models/fixture/base.glb");
    /* a mode without a look of its own takes the base one of the same pack */
    expect("fixture", "ammo_bullets", PACK_PICKUP_SINGLEPLAYER, "fixture", "models/fixture/solo.glb");
    expect("fixture", "ammo_bullets", PACK_PICKUP_MULTIPLAYER, "fixture", "models/fixture/clip.glb");
    /* what the pack leaves out, a pack without pickups and no theme keep the look of the game */
    expect("fixture", "health_50", PACK_PICKUP_SINGLEPLAYER, "", "");
    expect("spare", "health_25", PACK_PICKUP_SINGLEPLAYER, "", "");
    expect("", "health_25", PACK_PICKUP_SINGLEPLAYER, "", "");

    Pack_PickupView view;
    Test_Check(Pack_PickupResolve("fixture", "vest", PACK_PICKUP_MULTIPLAYER, &view) && view.def->role == PACK_ROLE_ARMOR &&
                   !strcmp(Pack_PickupRoleName(view.def->role), "armor") && view.def->item == 0,
               "a pack may name a pickup that the game does not place");
    Test_Check(!Pack_PickupResolve("spare", "vest", PACK_PICKUP_MULTIPLAYER, &view), "which no other pack knows");

    Test_Check(Pack_PickupResolve("fixture", "health_25", PACK_PICKUP_BASE, &view), "the look is read whole");
    const Pack_PickupLook *look = view.look;
    Test_Check(look->motion.spin == 90 && look->motion.bob_height == 0.2f && look->motion.bob_seconds == 2 &&
                   look->motion.scale == 1.5f && look->motion.pulse == 0.1f && look->motion.pulse_seconds == 1,
               "with its motion");
    Test_Check(!strcmp(look->icon, "images/fixture/medkit.png") && look->light.color[1] == 0.5f && look->light.radius == 4 &&
                   look->light.intensity == 2,
               "its icon and its light");
    Test_Check(!strcmp(look->voice, "health_25") && !strcmp(view.def->looks[1].voice, "health_25.singleplayer") &&
                   !strcmp(view.def->looks[2].voice, "health_25.multiplayer"),
               "and each look has a voice of its own");
    Test_Check(look->number != view.def->looks[1].number && view.def->looks[1].number != view.def->looks[2].number,
               "and a number of its own");

    Pack_PickupHide(&view, "broken");
    expect("fixture", "health_25", PACK_PICKUP_SINGLEPLAYER, "", "");
    expect("fixture", "ammo_bullets", PACK_PICKUP_SINGLEPLAYER, "fixture", "models/fixture/solo.glb");
    Test_Check(Pack_PickupResolve("", "health_25", PACK_PICKUP_BASE, &view), "the game answers");
    Pack_PickupHide(&view, "broken");
    expect("", "health_25", PACK_PICKUP_BASE, "", "");

    Pack_PickupSet twice;
    Test_Check(Pack_PickupsRead(nullptr, "fixture", &twice, why, sizeof why) == MOTECH_OK &&
                   Pack_PickupsRegister(&twice, why, sizeof why) == MOTECH_ERR_EXISTS && twice.count == 3,
               "a pack is registered once");
    Pack_PickupsFree(&twice);
    Pack_PickupsClose();
    Test_Check(Pack_PickupsOf("")->count == 55 && !Pack_PickupsOf("fixture"), "a closed registry starts with the game again");
}

/**
 * Checks that each slip in the document is refused with its reason.
 */
static void test_refusals(void)
{
    static const struct {
        const char *from, *to, *word;
    } rows[] = {
        {"monkeywars.pickup/1", "monkeywars.pickup/2", "not a monkeywars.pickup/1"},
        {"monkeywars.pickup/1", "motech.pickup/1", "not a monkeywars.pickup/1"},
        {"\"pack\":\"fixture\"", "\"pack\":\"other\"", "of this pack"},
        {"\"pickups\":[", "\"spare\":1,\"pickups\":[", "of this pack"},
        {"\"id\":\"health_25\"", "\"id\":\"Health 25\"", "the id is malformed"},
        {"\"id\":\"health_25\"", "\"id\":\"_health\"", "the id is malformed"},
        {"\"id\":\"health_25\",", "", "without a valid id"},
        {"\"id\":\"vest\"", "\"id\":\"health_25\"", "the id stands twice"},
        {"\"role\":\"health\"", "\"role\":\"food\"", "the role is unknown"},
        {"\"role\":\"health\"", "\"role\":\"ammo\"", "is not that of this pickup in the game"},
        {"\"base\":", "\"arcade\":", "lacks a member"},
        {"\"singleplayer\":", "\"story\":", "lacks a member"},
        {"models/fixture/solo.glb", "models/fixture/gone.glb", "singleplayer: the model is no .glb"},
        {"models/fixture/base.glb", "images/fixture/base.png", "base: the model is no .glb"},
        {"images/fixture/medkit.png", "images/fixture/gone.png", "the icon is no .png"},
        {"\"spin\":90", "\"spin\":\"fast\"", "the animation is malformed"},
        {"\"spin\":90,", "", "the animation is malformed"},
        {"\"spin\":90", "\"spin\":721", "spin is out of range"},
        {"\"bob_seconds\":2", "\"bob_seconds\":0", "the bob is out of range"},
        {"\"bob_height\":0.2", "\"bob_height\":3", "the bob is out of range"},
        {"\"scale\":1.5", "\"scale\":0", "scale is out of range"},
        {"\"pulse\":0.1", "\"pulse\":1", "the pulse is out of range"},
        {"[1,0.5,0]", "[1,0.5]", "the light is malformed"},
        {"[1,0.5,0]", "[1,2,0]", "the colour of the light"},
        {"\"radius\":4", "\"radius\":0", "the light is malformed"},
        {"\"intensity\":2", "\"intensity\":7", "the light is out of range"},
    };
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        static char text[sizeof document + 64];
        char why[320] = "";
        const char *at = strstr(document, rows[i].from);
        Test_Check(at != nullptr, "the row changes the document");
        const int length = snprintf(text, sizeof text, "%.*s%s%s", (int)(at - document), document, rows[i].to,
                                    at + strlen(rows[i].from));
        Test_Check(length > 0 && (size_t)length < sizeof text, "the changed document fits");
        served = text;
        Pack_PickupSet set;
        const int status = Pack_PickupsRead(nullptr, "fixture", &set, why, sizeof why);
        if (status != MOTECH_ERR_FORMAT || !strstr(why, rows[i].word))
            (void)fprintf(stderr, "row %zu gave %d: %s\n", i, status, why);
        Test_Check(status == MOTECH_ERR_FORMAT && strstr(why, rows[i].word) && strstr(why, "data/fixture/pickups.json"),
                   "a wrong document is refused with its file and the reason");
        Test_Check(!set.defs && !set.count, "and leaves nothing behind");
    }
    served = "[";
    char why[320] = "";
    Pack_PickupSet set;
    Test_Check(Pack_PickupsRead(nullptr, "fixture", &set, why, sizeof why) == MOTECH_ERR_FORMAT, "no JSON is no document");
}

/**
 * Checks that the one check holds for the set of the game too.
 */
static void test_same_contract(void)
{
    char why[320] = "";
    Pack_PickupSet set;
    Pack_PickupsClose();
    Test_Check(Pack_PickupsBase(&set) == MOTECH_OK, "the set of the game is written");
    Com_Text(set.pack, sizeof set.pack, "fixture");
    Test_Check(Pack_PickupsRegister(&set, why, sizeof why) == MOTECH_ERR_FORMAT && strstr(why, "item id"),
               "no pack takes the item ids of the game");
    for (size_t i = 0; i < set.count; ++i) set.defs[i].item = 0;
    Test_Check(Pack_PickupsRegister(&set, why, sizeof why) == MOTECH_ERR_FORMAT && strstr(why, "names no model"),
               "nor its models");
    Pack_PickupsFree(&set);
}

/**
 * Runs the checks.
 * @return 0 when every one passes.
 */
int main(void)
{
    test_game_set();
    test_looks();
    test_refusals();
    test_same_contract();
    Pack_PickupsClose();
    puts("pack_pickup: ok");
    return 0;
}
