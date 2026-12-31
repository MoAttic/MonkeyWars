/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Layer 1: the reader of monkeywars.weapon/1 (assets/pack_weapon.h) on a document in memory, and the pose of its clips
 * (assets/pack_weapon_view.h) on tracks that a file system in memory serves.
 */
#include <math.h>
#include <string.h>

#include "assets/pack_weapon.h"
#include "assets/pack_weapon_view.h"
#include "motech/fs.h"
#include "motech/pack.h"
#include "motech/status.h"
#include "pack_weapon_fixture.h"
#include "qcommon/com_format.h"
#include "tests/test_check.h"

enum { TEXT = 8192, KEYS = 4, KEY_BYTES = 28, TRACK_BYTES = 16 + KEYS * KEY_BYTES };

/**
 * Says whether the pack of the test holds a file.
 * @param user Unused.
 * @param path The pack path.
 * @return Whether the fixture names it.
 */
static bool holds(void *user, const char *path) {
    static const char *const files[] = FX_ARMS_NAMED;
    (void)user;
    for (size_t i = 0; i < sizeof files / sizeof *files; ++i)
        if (strcmp(files[i], path) == 0)
            return true;
    return false;
}

/**
 * Reads one document against the files of the fixture.
 * @param text The document.
 * @param spec Receives the weapon.
 * @param why Receives the reason of a refusal.
 * @return The result of the reader.
 */
static int parse(const char *text, Pack_WeaponSpec *spec, char why[256]) {
    static const Pack_AmmoPool pools[] = {
        FX_ARMS_POOL,
        {.id = "sun", .title = "Sun", .kind = PACK_POOL_POWER_PICKUP, .max = 3, .start = 1, .pickup_amount = 1}};
    static const Pack_WeaponSource source = {.has = holds, .pools = pools, .pool_count = sizeof pools / sizeof *pools};
    return Pack_WeaponParse(text, strlen(text), "zapper", &source, spec, why, 256);
}

/**
 * Every field of the whole document arrives.
 */
static void whole(void) {
    Pack_WeaponSpec spec;
    char why[256];
    const int status = parse(FX_ARMS, &spec, why);
    Test_Check(status == MOTECH_OK, why);
    Test_Check(strcmp(spec.slot_group, "cells") == 0 && spec.rank == PACK_RANK_POOL && spec.keys == PACK_KEYS_BULLETS &&
                   !spec.suppressed && !Pack_WeaponReturns(&spec),
               "the group with the keys of the fallback of its pool");
    const Pack_WeaponView *high = &spec.views[PACK_DETAIL_HIGH];
    Test_Check(high->joint_count == 2 && high->joints[1].parent == 0 && strcmp(high->joints[1].name, "barrel") == 0,
               "the joints");
    Test_Check(high->tags[PACK_VIEW_MUZZLE].joint == 1 && high->tags[PACK_VIEW_MUZZLE].position[2] == 0.5f &&
                   high->tags[PACK_VIEW_EJECT].joint == 0,
               "the tags stand on their joints");
    Test_Check(strcmp(high->model, "models/zest/view.glb") == 0 && strcmp(spec.model_world, "models/zest/held.glb") == 0 &&
                   spec.muzzle_world[2] == 0.6f && spec.views[PACK_DETAIL_LOW].joint_count == 0 &&
                   Pack_WeaponDetail(&spec, false) == PACK_DETAIL_HIGH,
               "the models, and the high detail alone");
    Test_Check(strcmp(spec.menu_model, "models/zest/held.glb") == 0 && strcmp(spec.alt_icon, "images/zest/icon.png") == 0 &&
                   strcmp(spec.ammo_icon, "images/zest/icon.png") == 0 && spec.crosshair[0] == '\0',
               "the named stand-ins of the missing files");
    Test_Check(spec.preview.scale == 1.5f && spec.preview.yaw == 30 && spec.preview.pitch == -10 && spec.preview.spin_speed == 90,
               "the menu preview");
    Test_Check(high->clips[PACK_VIEW_IDLE].frames == 2 && high->clips[PACK_VIEW_IDLE].loop && high->clips[PACK_VIEW_ALT_FIRE].frames == 0,
               "the clips, and none for a name that is not there");
    Test_Check(spec.ammo.store == PACK_AMMO_POOL && strcmp(spec.ammo.pool->id, "cells") == 0 && spec.ammo.pool->max == 60 &&
                   spec.ammo.magazine == 12 && spec.ammo.start == 0,
               "the ammunition");
    Test_Check(spec.mode_count == 2 && spec.modes[0].kind == PACK_FIRE_HITSCAN && spec.modes[0].trigger == PACK_TRIGGER_AUTO &&
                   spec.modes[0].beam.seconds == 0.05f && spec.modes[0].splash_radius == 0,
               "the first mode");
    Test_Check(spec.modes[1].kind == PACK_FIRE_EXPLOSIVE && spec.modes[1].projectile.bounces == 2 &&
                   spec.modes[1].splash_damage == 50 && spec.modes[1].projectile.trail.color[1] == 0.5f &&
                   spec.modes[1].projectile.light.radius == 4,
               "the second mode");
    Test_Check(spec.bot.range_max == 60 && spec.bot.lead == 0.8f, "the bot");
    Pack_WeaponFree(&spec);
    Test_Check(high->joints == nullptr, "a freed weapon is empty");
}

/**
 * Copies the document with one piece in place of another.
 * @param out Receives the copy.
 * @param old The piece to replace.
 * @param new The piece in its place.
 */
static void swap(char out[TEXT], const char *old, const char *new) {
    static const char text[] = FX_ARMS;
    const char *at = strstr(text, old);
    Test_Check(at != nullptr, old);
    Test_Check(Com_Format(out, TEXT, "%.*s%s%s", (int)(at - text), text, new, at + strlen(old)), "the document fits");
}

#define USE FX_ARMS_USE("cells")
#define USED(pool, group, suppressed)                                                                       \
    "\"ammo_pool\":\"" pool "\",\"slot_group\":\"" group "\",\"suppressed\":" suppressed ","
#define FREE "\"ammo\":{\"magazine\":0,\"reload_seconds\":0},"
#define TURNS "\"second_button\":\"mode_swap\","

/**
 * Reads the document with another use and one mode that costs nothing.
 * @param use The fields ammo_pool, slot_group and suppressed.
 * @param ammo The field ammo.
 * @param mode The mode.
 * @param spec Receives the weapon.
 * @param why Receives the reason of a refusal.
 * @return The result of the reader.
 */
static int parse_use(const char *use, const char *ammo, const char *mode, Pack_WeaponSpec *spec, char why[256]) {
    char text[TEXT];
    Test_Check(Com_Format(text, sizeof text, "{%s%s%s%s\"modes\":[%s],%s}", FX_ARMS_HEAD("zapper"), use,
                          FX_ARMS_FILES FX_ARMS_HIGH FX_ARMS_PLACES, ammo, mode, FX_ARMS_BOT),
               "the document fits");
    return parse(text, spec, why);
}

#define COSTS(kind, cost, turn)                                                                                        \
    "{\"kind\":\"" kind "\",\"trigger\":\"single\",\"damage\":12,\"head_multiplier\":2,\"limb_multiplier\":1,"               \
    "\"interval\":0.5,\"windup\":0,\"pellets\":1,\"spread\":0,\"range\":4,\"cost\":" cost ","                              \
    "\"recoil\":{\"pitch\":0,\"yaw\":0,\"kick\":0}" turn "}"
#define ATTACK(word) ",\"attack\":\"" word "\""
#define SWING COSTS("melee", "0", ATTACK("swing"))
#define STAB COSTS("melee", "0", ATTACK("stab"))
#define THROW COSTS("projectile", "0", FX_ARMS_SHOT("720") ATTACK("throw"))
#define LOB COSTS("projectile", "0", FX_ARMS_SHOT("0") ATTACK("throw"))
#define SHOOT COSTS("hitscan", "1", "")
#define FED "\"ammo\":{\"magazine\":0,\"reload_seconds\":0,\"start\":50,\"pickup\":25},"

/**
 * Each group gives its keys and takes the first modes that fit it alone.
 */
static void uses(void) {
    static const struct { const char *use, *ammo, *mode; Pack_Keys keys; Pack_GroupRank rank; Pack_AmmoStore store; } good[] = {
        {USED("none", "melee", "false"), FREE, SWING, PACK_KEYS_MELEE, PACK_RANK_MELEE, PACK_AMMO_NONE},
        {USED("none", "thrown", "false"), FREE, THROW, PACK_KEYS_ENERGY, PACK_RANK_THROWN, PACK_AMMO_NONE},
        {USED("bullets", "bullets", "true"), FED, SHOOT, PACK_KEYS_BULLETS, PACK_RANK_GAME, PACK_AMMO_BULLETS},
        {USED("energy", "explosives", "false"), FED, SHOOT, PACK_KEYS_EXPLOSIVES, PACK_RANK_GAME, PACK_AMMO_ENERGY},
        {USED("cells", "power", "false"), FREE, SHOOT, PACK_KEYS_POWER, PACK_RANK_GAME, PACK_AMMO_POOL},
        {USED("sun", "sun", "false"), FREE, SHOOT, PACK_KEYS_POWER, PACK_RANK_POOL, PACK_AMMO_POOL},
    };
    static const struct { const char *use, *ammo, *mode, *why; } bad[] = {
        {USED("none", "melee", "false"), FREE, COSTS("hitscan", "0", ""), "of the kind melee"},
        {USED("none", "thrown", "false"), FREE, SWING, "thrown"},
        {USED("none", "melee", "false") TURNS, FREE, SWING "," COSTS("hitscan", "0", ""), "all melee"},
        {USED("none", "thrown", "false") TURNS, FREE, THROW "," COSTS("homing", "0", FX_ARMS_SHOT("720") ATTACK("throw")), "all projectile"},
        {USED("none", "thrown", "false") TURNS, FREE, THROW "," LOB, "turn_rate"},
        {USED("none", "melee", "false"), FREE, COSTS("melee", "0", ""), "attack is missing"},
        {USED("none", "melee", "false"), FREE, COSTS("melee", "0", ATTACK("kick")), "attack is no shot"},
        {USED("none", "thrown", "false"), FREE, COSTS("projectile", "0", FX_ARMS_SHOT("720")), "attack is missing"},
        {USED("none", "melee", "true"), FREE, SWING, "suppressed"},
        {USED("none", "melee", "false"), FED, SWING, "ammo holds an unknown field"},
        {USED("cells", "cells", "false"), FED, SHOOT, "ammo holds an unknown field"},
        {USED("bullets", "bullets", "false"), FREE, SHOOT, "ammo has no start"},
        {USED("sun", "energy", "false"), FREE, SHOOT, "power_pickup"},
        {USED("sun", "sun", "false"), FREE, COSTS("hitscan", "4", ""), "ammo_pool holds"},
        {USED("none", "melee", "false"), FREE, COSTS("melee", "1", ATTACK("swing")), "without ammunition"},
    };
    Pack_WeaponSpec spec;
    char why[256];
    for (size_t i = 0; i < sizeof good / sizeof *good; ++i) {
        Test_Check(parse_use(good[i].use, good[i].ammo, good[i].mode, &spec, why) == MOTECH_OK, why);
        Test_Check(spec.keys == good[i].keys && spec.rank == good[i].rank && spec.ammo.store == good[i].store, good[i].use);
        Test_Check(Pack_WeaponReturns(&spec) == (spec.rank == PACK_RANK_THROWN), "what turns comes back");
        Test_Check(spec.suppressed == (i == 2) && spec.ammo.start == (strcmp(good[i].ammo, FED) == 0 ? 50 : 0), good[i].use);
        Pack_WeaponFree(&spec);
    }
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        Test_Check(parse_use(bad[i].use, bad[i].ammo, bad[i].mode, &spec, why) == MOTECH_ERR_FORMAT, bad[i].why);
        if (!strstr(why, bad[i].why))
            (void)fprintf(stderr, "the reason is: %s\n", why);
        Test_Check(strstr(why, bad[i].why) != nullptr, bad[i].why);
    }
    Test_Check(Pack_ViewClipOf("fire", 4) == PACK_VIEW_FIRE && Pack_ViewClipOf("charge!", 6) == PACK_VIEW_CHARGE &&
                   Pack_ViewClipOf("fir", 3) == PACK_VIEW_CLIPS,
               "a clip is found by its whole word");
    Test_Check(Pack_AmmoReserved("none") && Pack_AmmoReserved("melee") && Pack_AmmoReserved("power") && !Pack_AmmoReserved("cells"),
               "the contract keeps its own words");
    Test_Check(Pack_AmmoStoreOf("explosives") == PACK_AMMO_EXPLOSIVES && Pack_AmmoStoreOf("none") == PACK_AMMO_NONE &&
                   Pack_AmmoStoreOf("cells") == PACK_AMMO_NONE,
               "a pool falls back to a store of the game alone");
}

/**
 * A mode of every kind takes every class of attack, and is a shot without one where it may leave it out.
 */
static void attacks(void) {
    static const struct { const char *use, *head, *tail; bool owed; } kinds[] = {
        {USED("none", "energy", "false"), "hitscan", "", false},
        {USED("none", "energy", "false"), "beam", ",\"beam\":{\"color\":[1,1,0,1],\"width\":0.02,\"seconds\":0.05}", false},
        {USED("none", "thrown", "false"), "projectile", FX_ARMS_SHOT("0"), false},
        {USED("none", "thrown", "false"), "homing", FX_ARMS_SHOT("720"), false},
        {USED("none", "thrown", "false"), "explosive", FX_ARMS_SHOT("0"), false},
        {USED("none", "melee", "false"), "melee", "", true},
        {USED("none", "thrown", "false"), "projectile", FX_ARMS_SHOT("720"), true}, /* a boomerang */
    };
    static const struct { const char *field; Pack_Attack attack; } classes[] = {
        {ATTACK("shot"), PACK_ATTACK_SHOT},   {ATTACK("swing"), PACK_ATTACK_SWING}, {ATTACK("stab"), PACK_ATTACK_STAB},
        {ATTACK("throw"), PACK_ATTACK_THROW}, {"", PACK_ATTACK_SHOT},
    };
    Pack_WeaponSpec spec;
    char why[256];
    for (size_t k = 0; k < sizeof kinds / sizeof *kinds; ++k) {
        for (size_t c = 0; c < sizeof classes / sizeof *classes; ++c) {
            char mode[TEXT];
            Test_Check(Com_Format(mode, sizeof mode, COSTS("%s", "0", "%s%s"), kinds[k].head, kinds[k].tail, classes[c].field),
                       "the mode fits");
            const bool refuses = kinds[k].owed && classes[c].field[0] == '\0';
            const int status = parse_use(kinds[k].use, FREE, mode, &spec, why);
            Test_Check(status == (refuses ? MOTECH_ERR_FORMAT : MOTECH_OK), mode);
            Test_Check(refuses ? strstr(why, "attack is missing") != nullptr : spec.modes[0].attack == classes[c].attack,
                       "a mode says how the body uses it");
            Pack_WeaponFree(&spec);
        }
    }
    static const struct { const char *use, *modes; Pack_Attack first, second; } pairs[] = {
        {USED("none", "melee", "false") TURNS, SWING "," STAB, PACK_ATTACK_SWING, PACK_ATTACK_STAB},
        {USED("none", "energy", "false") TURNS, COSTS("hitscan", "0", ATTACK("stab")) "," COSTS("hitscan", "0", ATTACK("throw")),
         PACK_ATTACK_STAB, PACK_ATTACK_THROW},
    };
    for (size_t i = 0; i < sizeof pairs / sizeof *pairs; ++i) {
        Test_Check(parse_use(pairs[i].use, FREE, pairs[i].modes, &spec, why) == MOTECH_OK, why);
        Test_Check(spec.modes[0].attack == pairs[i].first && spec.modes[1].attack == pairs[i].second, "each mode names its own");
        Pack_WeaponFree(&spec);
    }
}

/**
 * One wrong piece refuses the document, and the reason names it.
 */
static void refused(void) {
    static const struct { const char *old, *new, *why; } bad[] = {
        {"monkeywars.weapon/1", "monkeywars.weapon/2", "monkeywars.weapon/1"},
        {"monkeywars.weapon/1", "motech.weapon/1", "monkeywars.weapon/1"},
        {"\"id\":\"zapper\"", "\"id\":\"other\"", "zapper"},
        {"\"slot_group\":\"cells\"", "\"slot_group\":\"pocket\"", "slot_group"},
        {"\"slot_group\":\"cells\",", "", "slot_group"},
        {USE, "\"slot\":\"main\",", "ammo_pool"}, /* the form before is refused, never read as it was */
        {USE, USE "\"slot\":\"main\",", "unknown"},
        {USE, USE "\"menu_model\":null,", "menu_model"},
        {USE, USE "\"crosshair\":null,", "crosshair"},
        {"\"ammo_pool\":\"cells\"", "\"ammo_pool\":\"water\"", "ammo_pool"},
        {USE, USE "\"archetype\":\"hitscan\",", "unknown"},
        {USE, USE "\"model_1p\":\"models/zest/view.glb\",", "unknown"},
        {"\"high\":", "\"low\":", "has no high"},
        {"\"model_world\":", "\"held\":", "has no model_world"},
        {USE, USE "\"low\":null,", "low is missing or no object"},
        {USE, USE FX_ARMS_VIEW("low", "models/zest/gone.glb"), "gone.glb"},
        {USE, USE "\"low\":{\"model\":\"models/zest/view_low.glb\"},", "low has no rig"},
        {"\"suppressed\":false", "\"suppressed\":true", "muzzle_light"},
        {"\"suppressed\":false", "\"suppressed\":0", "suppressed"},
        {FX_ARMS_AMMO, "\"ammo\":null,", "ammo is missing or no object"},
        {"\"interval\":0.1", "\"interval\":null", "interval"},
        {"models/zest/view.glb", "models/zest/gone.glb", "gone.glb"},
        {"images/zest/icon.png", "models/zest/held.glb", "icon"},
        {"\"parent\":0", "\"parent\":1", "joints[1]"},
        {"\"name\":\"barrel\"", "\"name\":\"root\"", "joints[1]"},
        {"tag_eject", "tag_muzzle", "tags[1]"},
        {"\"joint\":\"barrel\"", "\"joint\":\"stock\"", "tags[0]"},
        {"\"rotation\":[0,0,0,1],\"scale\":1}", "\"rotation\":[0,0,0,0.5],\"scale\":1}", "high.rig"},
        {"\"name\":\"empty\"", "\"name\":\"charge\"", "empty"},
        {"\"name\":\"empty\"", "\"name\":\"idle\"", "clips[5]"},
        {"\"rate\":10", "\"rate\":0", "rate"},
        {"\"scale\":1.5", "\"scale\":11", "menu_preview.scale"},
        {"\"magazine\":12", "\"magazine\":61", "magazine"},
        {"\"reload_seconds\":1.5", "\"reload_seconds\":0", "reload_seconds"},
        {"\"trigger\":\"auto\"", "\"trigger\":\"spin\"", "windup"},
        {"\"kind\":\"hitscan\"", "\"kind\":\"projectile\"", "projectile"},
        {"\"kind\":\"hitscan\"", "\"kind\":\"laser\"", "kind"},
        {"\"kind\":\"explosive\"", "\"kind\":\"homing\"", "turn_rate"},
        {"\"turn_rate\":0", "\"turn_rate\":90", "turn_rate"},
        {"\"splash\":{\"damage\":50,\"radius\":4},", "", "splash"},
        {"\"cost\":1", "\"cost\":1.5", "cost"},
        {"\"cost\":1", "\"cost\":13", "magazine"},
        {"\"pellets\":1", "\"pellets\":65", "pellets"},
        {"\"color\":[1,1,0,1]", "\"color\":[1,1,0]", "color"},
        {"\"range_max\":60", "\"range_max\":2", "range_max"},
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        char text[TEXT], why[256];
        Pack_WeaponSpec spec;
        swap(text, bad[i].old, bad[i].new);
        Test_Check(parse(text, &spec, why) == MOTECH_ERR_FORMAT, bad[i].new);
        if (!strstr(why, bad[i].why))
            (void)fprintf(stderr, "the reason is: %s\n", why);
        Test_Check(strstr(why, bad[i].why) != nullptr, bad[i].why);
        Test_Check(spec.views[PACK_DETAIL_HIGH].joints == nullptr && spec.views[PACK_DETAIL_LOW].joints == nullptr && spec.mode_count == 0,
                   "a refused weapon is empty");
    }
    Pack_WeaponSpec spec;
    char why[256];
    Test_Check(parse("[", &spec, why) == MOTECH_ERR_FORMAT, "a text that is no JSON");
    Test_Check(Pack_WeaponParse("{}", 2, "zapper", nullptr, &spec, why, sizeof why) == MOTECH_ERR_INVALID, "no source");
}

/**
 * A weapon of two modes says what its second button does, and only an ammunition swap names a second pool and its picture.
 */
static void buttons(void) {
    static const char swapped[] = "\"second_button\":\"ammo_swap\",\"alt_ammo_icon\":\"images/zest/icon.png\",";
#define SHOT(rest) COSTS("hitscan", "1", rest)
#define OTHER ",\"ammo_pool\":\"sun\""
#define BOW "{\"kind\":\"projectile\",\"trigger\":\"draw\",\"damage\":30,\"head_multiplier\":2,\"limb_multiplier\":1,"            \
    "\"interval\":0.5,\"windup\":1,\"pellets\":1,\"spread\":0,\"range\":40,\"cost\":1,"                                          \
    "\"recoil\":{\"pitch\":0,\"yaw\":0,\"kick\":0}" FX_ARMS_SHOT("0") "}"
    static const struct { const char *head, *ammo, *modes, *why; } rows[] = {
        {"\"second_button\":\"fire\",", FREE, SHOT("") "," SHOT(""), nullptr},
        {swapped, FREE, BOW "," SHOT(OTHER), nullptr},
        {"", FREE, SHOT("") "," SHOT(""), "second_button stands with two modes"},
        {"\"second_button\":\"fire\",", FREE, SHOT(""), "second_button stands with two modes"},
        {"\"second_button\":\"reload\",", FREE, SHOT("") "," SHOT(""), "no ammo_swap"},
        {"\"second_button\":\"ammo_swap\",", FREE, SHOT("") "," SHOT(OTHER), "alt_ammo_icon stands"},
        {"\"second_button\":\"fire\",\"alt_ammo_icon\":\"images/zest/icon.png\",", FREE, SHOT("") "," SHOT(""), "alt_ammo_icon stands"},
        {swapped, FX_ARMS_AMMO, SHOT("") "," SHOT(OTHER), "no magazine"},
        {swapped, FREE, SHOT("") "," SHOT(""), "second mode of an ammo_swap"},
        {swapped, FREE, SHOT(OTHER) "," SHOT(OTHER), "second mode of an ammo_swap"},
        {swapped, FREE, SHOT("") "," SHOT(",\"ammo_pool\":\"cells\""), "no other pool"},
        {swapped, FREE, SHOT("") "," COSTS("hitscan", "4", OTHER), "ammo_pool holds"},
        {"", FREE, COSTS("hitscan", "1", "") , nullptr},
    };
    for (size_t i = 0; i < sizeof rows / sizeof *rows; ++i) {
        Pack_WeaponSpec spec;
        char use[256], why[256];
        Test_Check(Com_Format(use, sizeof use, "%s%s", USE, rows[i].head), "the fields fit");
        const int status = parse_use(use, rows[i].ammo, rows[i].modes, &spec, why);
        if (rows[i].why == nullptr) {
            Test_Check(status == MOTECH_OK, why);
        } else {
            Test_Check(status == MOTECH_ERR_FORMAT && strstr(why, rows[i].why) != nullptr, rows[i].why);
        }
        if (i == 1) {
            Test_Check(spec.second_button == PACK_SECOND_AMMO_SWAP && spec.modes[0].trigger == PACK_TRIGGER_DRAW &&
                           strcmp(spec.modes[0].pool->id, "cells") == 0 && strcmp(spec.modes[1].pool->id, "sun") == 0 &&
                           spec.modes[1].store == PACK_AMMO_POOL && strcmp(spec.alt_ammo_icon, "images/zest/icon.png") == 0,
                       "a bow with a second ammunition");
        }
        Pack_WeaponFree(&spec);
    }
    Pack_WeaponSpec spec;
    char why[256];
    Test_Check(parse_use(USE, FREE, COSTS("hitscan", "1", ""), &spec, why) == MOTECH_OK && spec.second_button == PACK_SECOND_NONE &&
                   spec.modes[0].pool == spec.ammo.pool,
               "one mode has no second button and draws on the pool of the weapon");
    Pack_WeaponFree(&spec);
    Test_Check(parse_use(USE, FREE,
                         "{\"kind\":\"hitscan\",\"trigger\":\"draw\",\"damage\":1,\"head_multiplier\":1,\"limb_multiplier\":1,"
                         "\"interval\":0.5,\"windup\":1,\"pellets\":1,\"spread\":0,\"range\":4,\"cost\":1,"
                         "\"recoil\":{\"pitch\":0,\"yaw\":0,\"kick\":0}}",
                         &spec, why) == MOTECH_ERR_FORMAT && strstr(why, "throws a projectile") != nullptr,
               "a bow throws its arrow");
#undef SHOT
#undef OTHER
#undef BOW
}

/**
 * A weapon may bring a view in low detail beside the high one, with the same clips.
 */
static void low_detail(void) {
    static const char low[] = FX_ARMS_VIEW("low", "models/zest/view_low.glb");
    static const char last[] = FX_ARMS_CLIP("empty", "1", "true", "16");
    char text[TEXT], uneven[TEXT], why[256];
    Pack_WeaponSpec spec;
    swap(text, USE, USE FX_ARMS_VIEW("low", "models/zest/view_low.glb"));
    Test_Check(parse(text, &spec, why) == MOTECH_OK, why);
    Test_Check(strcmp(spec.views[PACK_DETAIL_LOW].model, "models/zest/view_low.glb") == 0 && spec.views[PACK_DETAIL_LOW].joint_count == 2 &&
                   strcmp(spec.views[PACK_DETAIL_HIGH].model, "models/zest/view.glb") == 0,
               "both details");
    Test_Check(Pack_WeaponDetail(&spec, false) == PACK_DETAIL_LOW && Pack_WeaponDetail(&spec, true) == PACK_DETAIL_HIGH, "each when it is asked for");
    Pack_WeaponFree(&spec);
    Test_Check(spec.views[PACK_DETAIL_LOW].joints == nullptr, "and both are freed");
    const char *start = strstr(text, low), *at = start ? strstr(start, last) : nullptr; /* one more clip in the low detail alone */
    Test_Check(at != nullptr, "the last clip of the low detail");
    Test_Check(Com_Format(uneven, sizeof uneven, "%.*s%s,%s", (int)(at - text), text, FX_ARMS_CLIP("charge", "1", "true", "16"), at),
               "the document fits");
    Test_Check(parse(uneven, &spec, why) == MOTECH_ERR_FORMAT && strstr(why, "the clip charge is not in both"), why);
}

/* ---- the tracks, from a file system in memory ---- */

static uint8_t track[TRACK_BYTES];
static size_t track_size = TRACK_BYTES;

/**
 * Names the kind of a path of the faked file system.
 * @param self Unused.
 * @param path The path.
 * @return The kind.
 */
static MoTechFsKind kind_of(void *self, const char *path) {
    (void)self;
    if (strcmp(path, "@test/data/zest/zapper/view.bin") == 0)
        return MOTECH_FS_FILE;
    return strcmp(path, "@test") == 0 ? MOTECH_FS_DIR : MOTECH_FS_MISSING;
}

/**
 * Hands out a copy of the track file.
 * @param self Unused.
 * @param path The path.
 * @param max The most bytes to read.
 * @param data Receives the bytes.
 * @param size Receives their count.
 * @return 0 when the file was read.
 */
static int read_file(void *self, const char *path, size_t max, void **data, size_t *size) {
    if (kind_of(self, path) != MOTECH_FS_FILE || track_size > max)
        return MOTECH_ERR_NOT_FOUND;
    char *copy = malloc(track_size + 1);
    if (!copy)
        return MOTECH_ERR_NOMEM;
    memcpy(copy, track, track_size);
    copy[track_size] = '\0';
    *data = copy;
    *size = track_size;
    return MOTECH_OK;
}

/**
 * Lists nothing, for the track reader lists no folder.
 * @param self Unused.
 * @param dir The folder.
 * @param fn Unused.
 * @param user Unused.
 * @return The result of an empty folder.
 */
static int list_dir(void *self, const char *dir, MoTechFsNameFn fn, void *user) {
    (void)self;
    (void)dir;
    (void)fn;
    (void)user;
    return MOTECH_OK;
}

/**
 * Writes two frames of two joints. The root moves 2 along x. The barrel stands 1 up from it and turns a quarter about z.
 */
static void fill_track(void) {
    const uint32_t words[3] = {1, 2, 6};
    const float half = sqrtf(0.5f);
    const float keys[KEYS][7] = {{0, 0, 0, 0, 0, 0, 1}, {0, 1, 0, 0, 0, 0, 1}, {2, 0, 0, 0, 0, 0, 1}, {0, 1, 0, 0, 0, half, half}};
    static const uint8_t magic[4] = {'M', 'T', 'C', 'L'};
    memcpy(track, magic, sizeof magic);
    memcpy(track + 4, words, sizeof words); /* the test machines are little endian, as the file is */
    memcpy(track + 16, keys, sizeof keys);
    track_size = TRACK_BYTES;
}

/**
 * Compares two numbers with a small slack.
 * @param a One number.
 * @param b The other.
 * @return Whether they are as good as equal.
 */
static bool close_to(float a, float b) {
    return fabsf(a - b) < 1e-4f;
}

/**
 * The clips of a weapon pose its joints and tags between the keys.
 */
static void poses(void) {
    static const MoTechFs fs = {.kind = kind_of, .read = read_file, .list = list_dir};
    MoTechVfs *vfs = motech_vfs_create();
    Pack_WeaponSpec spec;
    Pack_WeaponTracks tracks;
    char why[256];
    motech_vfs_set_fs(vfs, &fs);
    Test_Check(motech_vfs_add_layer(vfs, "test", "@test") == MOTECH_OK, "the layer in memory");
    Test_Check(parse(FX_ARMS, &spec, why) == MOTECH_OK, why);
    const Pack_WeaponView *view = &spec.views[PACK_DETAIL_HIGH];
    fill_track();
    Test_Check(Pack_WeaponTracksLoad(vfs, view, &tracks, why, sizeof why) == MOTECH_OK, why);
    Test_Check(tracks.keys[PACK_VIEW_IDLE] && !tracks.keys[PACK_VIEW_CHARGE], "keys for each clip that is there");
    float at[2][16];
    Pack_WeaponPoseAt(view, &tracks, PACK_VIEW_IDLE, 0.05f, at); /* half a frame of a loop */
    Test_Check(close_to(at[0][12], 1) && close_to(at[1][12], 1) && close_to(at[1][13], 1), "the joints between two frames");
    Test_Check(close_to(at[1][0], cosf(0.785398f)) && close_to(at[1][1], sinf(0.785398f)), "and their turn");
    Pack_WeaponPoseAt(view, &tracks, PACK_VIEW_IDLE, 0.15f, at);
    Test_Check(close_to(at[0][12], 1), "a loop runs back to its first frame");
    Pack_WeaponPoseAt(view, &tracks, PACK_VIEW_FIRE, 9, at);
    Test_Check(close_to(at[0][12], 2), "any other clip holds its last frame");
    Test_Check(close_to(Pack_WeaponClipSeconds(view, PACK_VIEW_IDLE), 0.2f) && Pack_WeaponClipSeconds(view, PACK_VIEW_CHARGE) == 0,
               "the length of a clip");
    Pack_WeaponTracksFree(&tracks);

    track_size = TRACK_BYTES - 1;
    Test_Check(Pack_WeaponTracksLoad(vfs, view, &tracks, why, sizeof why) == MOTECH_ERR_FORMAT && strstr(why, "past the file"), why);
    track_size = TRACK_BYTES;
    track[8] = 3;
    Test_Check(Pack_WeaponTracksLoad(vfs, view, &tracks, why, sizeof why) == MOTECH_ERR_FORMAT && strstr(why, "MTCL"), why);
    fill_track();
    memset(track + 16 + 12, 0, 16);
    Test_Check(Pack_WeaponTracksLoad(vfs, view, &tracks, why, sizeof why) == MOTECH_ERR_FORMAT && strstr(why, "unit length"), why);
    Test_Check(tracks.storage == nullptr, "refused tracks are empty");
    Pack_WeaponFree(&spec);
    motech_vfs_destroy(vfs);
}

/**
 * Optional modes[].fx smoke profiles parse cleanly and reject malformed fields or muzzle smoke on a suppressed weapon.
 */
static void fx_profiles(void) {
    char text[TEXT], why[256];
    Pack_WeaponSpec spec;
    const char *with_fx =
        "\"muzzle_light\":{\"color\":[1,1,0],\"intensity\":3,\"radius\":5,\"seconds\":0.1},"
        "\"fx\":{\"muzzle_smoke\":{\"style\":\"wisp\",\"scale\":0.22,\"alpha\":0.3,\"life\":0.6,\"puffs\":3,"
        "\"spread\":0.15,\"rise\":0.35,\"color\":[0.95,0.92,0.86],\"dark_color\":[0.4,0.38,0.35]},"
        "\"impact_smoke\":{\"style\":\"none\"}}";
    swap(text, "\"muzzle_light\":{\"color\":[1,1,0],\"intensity\":3,\"radius\":5,\"seconds\":0.1}", with_fx);
    Test_Check(parse(text, &spec, why) == MOTECH_OK, why);
    Test_Check(spec.modes[0].muzzle_smoke.style == PACK_SMOKE_WISP && spec.modes[0].muzzle_smoke.puffs == 3 &&
                   close_to(spec.modes[0].muzzle_smoke.scale, 0.22f) && spec.modes[0].muzzle_smoke.has_dark_color &&
                   spec.modes[0].muzzle_smoke.has_spread && spec.modes[0].muzzle_smoke.has_rise,
               "authored muzzle smoke profile parses with overrides");
    Test_Check(spec.modes[0].impact_smoke.style == PACK_SMOKE_NONE && spec.modes[1].muzzle_smoke.style == PACK_SMOKE_UNSET,
               "explicit none and omitted fx stay distinct");
    Pack_WeaponFree(&spec);

    /* Unknown style, missing required field and extra fields on style none are refused. */
    swap(text, "\"muzzle_light\":{\"color\":[1,1,0],\"intensity\":3,\"radius\":5,\"seconds\":0.1}",
         "\"fx\":{\"muzzle_smoke\":{\"style\":\"laser\",\"scale\":0.2,\"alpha\":0.3,\"life\":0.5,\"color\":[1,1,1]}}");
    Test_Check(parse(text, &spec, why) == MOTECH_ERR_FORMAT, "unknown smoke style is refused");
    swap(text, "\"muzzle_light\":{\"color\":[1,1,0],\"intensity\":3,\"radius\":5,\"seconds\":0.1}",
         "\"fx\":{\"muzzle_smoke\":{\"style\":\"none\",\"scale\":0.2}}");
    Test_Check(parse(text, &spec, why) == MOTECH_ERR_FORMAT, "style none refuses extra fields");
    swap(text, "\"muzzle_light\":{\"color\":[1,1,0],\"intensity\":3,\"radius\":5,\"seconds\":0.1}",
         "\"fx\":{\"muzzle_smoke\":{\"style\":\"wisp\",\"scale\":0.2,\"alpha\":0.3,\"life\":0.5}}");
    Test_Check(parse(text, &spec, why) == MOTECH_ERR_FORMAT, "smoke without color is refused");

    /* A suppressed weapon may not emit muzzle smoke, though style none is accepted. */
    Test_Check(parse_use(USED("bullets", "bullets", "true"), FED,
                         FX_ARMS_MODE("hitscan", "single", "0",
                                      ",\"fx\":{\"muzzle_smoke\":{\"style\":\"wisp\",\"scale\":0.2,\"alpha\":0.2,"
                                      "\"life\":0.4,\"color\":[1,1,1]}}"),
                         &spec, why) == MOTECH_ERR_FORMAT && strstr(why, "suppressed") != nullptr,
               "suppressed weapon refuses muzzle smoke");
    Test_Check(parse_use(USED("bullets", "bullets", "true"), FED,
                         FX_ARMS_MODE("hitscan", "single", "0",
                                      ",\"fx\":{\"muzzle_smoke\":{\"style\":\"none\"},"
                                      "\"impact_smoke\":{\"style\":\"dust\",\"scale\":0.2,\"alpha\":0.3,"
                                      "\"life\":0.5,\"color\":[0.8,0.8,0.7]}}"),
                         &spec, why) == MOTECH_OK,
               why);
    Pack_WeaponFree(&spec);
}

/**
 * Runs every check.
 * @return 0 when all hold.
 */
int main(void) {
    whole();
    uses();
    attacks();
    refused();
    buttons();
    low_detail();
    fx_profiles();
    poses();
    return 0;
}
