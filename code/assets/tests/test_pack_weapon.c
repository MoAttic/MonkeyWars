/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Layer 1: the reader of motech.weapon/1 (assets/pack_weapon.h) on a document in memory, and the pose of its clips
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
    return Pack_WeaponParse(text, strlen(text), "zapper", holds, nullptr, spec, why, 256);
}

/**
 * Every field of the whole document arrives.
 */
static void whole(void) {
    Pack_WeaponSpec spec;
    char why[256];
    const int status = parse(FX_ARMS, &spec, why);
    Test_Check(status == MOTECH_OK, why);
    Test_Check(spec.slot == PACK_SLOT_MAIN && spec.joint_count == 2 && spec.joints[1].parent == 0 &&
                   strcmp(spec.joints[1].name, "barrel") == 0,
               "the slot and the joints");
    Test_Check(spec.tags[PACK_VIEW_MUZZLE].joint == 1 && spec.tags[PACK_VIEW_MUZZLE].position[2] == 0.5f &&
                   spec.tags[PACK_VIEW_EJECT].joint == 0,
               "the tags stand on their joints");
    Test_Check(strcmp(spec.menu_model, "models/zest/held.glb") == 0 && strcmp(spec.alt_icon, "images/zest/icon.png") == 0 &&
                   strcmp(spec.ammo_icon, "images/zest/icon.png") == 0 && spec.crosshair[0] == '\0',
               "the named stand-ins of the missing files");
    Test_Check(spec.preview.scale == 1.5f && spec.preview.yaw == 30 && spec.preview.pitch == -10 && spec.preview.spin_speed == 90,
               "the menu preview");
    Test_Check(spec.clips[PACK_VIEW_IDLE].frames == 2 && spec.clips[PACK_VIEW_IDLE].loop && spec.clips[PACK_VIEW_ALT_FIRE].frames == 0,
               "the clips, and none for a name that is not there");
    Test_Check(spec.ammo.store == PACK_AMMO_OWN && spec.ammo.capacity == 60 && spec.ammo.magazine == 12, "the ammunition");
    Test_Check(spec.mode_count == 2 && spec.modes[0].kind == PACK_FIRE_HITSCAN && spec.modes[0].trigger == PACK_TRIGGER_AUTO &&
                   spec.modes[0].beam.seconds == 0.05f && spec.modes[0].splash_radius == 0,
               "the first mode");
    Test_Check(spec.modes[1].kind == PACK_FIRE_EXPLOSIVE && spec.modes[1].projectile.bounces == 2 &&
                   spec.modes[1].splash_damage == 50 && spec.modes[1].projectile.trail.color[1] == 0.5f &&
                   spec.modes[1].projectile.light.radius == 4,
               "the second mode");
    Test_Check(spec.bot.range_max == 60 && spec.bot.lead == 0.8f, "the bot");
    Pack_WeaponFree(&spec);
    Test_Check(spec.joints == nullptr, "a freed weapon is empty");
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

/**
 * One wrong piece refuses the document, and the reason names it.
 */
static void refused(void) {
    static const struct { const char *old, *new, *why; } bad[] = {
        {"motech.weapon/1", "motech.weapon/2", "motech.weapon/1"},
        {"\"id\":\"zapper\"", "\"id\":\"other\"", "zapper"},
        {"\"slot\":\"main\"", "\"slot\":\"pocket\"", "slot"},
        {"\"slot\":\"main\",", "", "slot"},
        {"\"slot\":\"main\"", "\"slot\":\"main\",\"note\":1", "unknown"},
        {"\"slot\":\"main\"", "\"slot\":\"main\",\"menu_model\":null", "menu_model"},
        {"\"slot\":\"main\"", "\"slot\":\"main\",\"crosshair\":null", "crosshair"},
        {FX_ARMS_AMMO, "\"ammo\":null,", "ammo is missing or no object"},
        {"\"interval\":0.1", "\"interval\":null", "interval"},
        {"models/zest/view.glb", "models/zest/gone.glb", "gone.glb"},
        {"images/zest/icon.png", "models/zest/held.glb", "icon"},
        {"\"parent\":0", "\"parent\":1", "joints[1]"},
        {"\"name\":\"barrel\"", "\"name\":\"root\"", "joints[1]"},
        {"tag_eject", "tag_muzzle", "tags[1]"},
        {"\"joint\":\"barrel\"", "\"joint\":\"stock\"", "tags[0]"},
        {"\"rotation\":[0,0,0,1],\"scale\":1}", "\"rotation\":[0,0,0,0.5],\"scale\":1}", "rig_1p"},
        {"\"name\":\"empty\"", "\"name\":\"charge\"", "empty"},
        {"\"name\":\"empty\"", "\"name\":\"idle\"", "clips[5]"},
        {"\"rate\":10", "\"rate\":0", "rate"},
        {"\"scale\":1.5", "\"scale\":11", "menu_preview.scale"},
        {"\"class\":\"own\"", "\"class\":\"energy\"", "capacity"},
        {"\"class\":\"own\"", "\"class\":\"water\"", "class"},
        {"\"start\":24", "\"start\":61", "start"},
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
        Test_Check(spec.joints == nullptr && spec.mode_count == 0, "a refused weapon is empty");
    }
    Pack_WeaponSpec spec;
    char why[256];
    Test_Check(parse("[", &spec, why) == MOTECH_ERR_FORMAT, "a text that is no JSON");
    Test_Check(Pack_WeaponParse(nullptr, 0, "zapper", holds, nullptr, &spec, why, sizeof why) == MOTECH_ERR_INVALID, "no text");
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
    fill_track();
    Test_Check(Pack_WeaponTracksLoad(vfs, &spec, &tracks, why, sizeof why) == MOTECH_OK, why);
    Test_Check(tracks.keys[PACK_VIEW_IDLE] && !tracks.keys[PACK_VIEW_CHARGE], "keys for each clip that is there");
    float at[2][16];
    Pack_WeaponPoseAt(&spec, &tracks, PACK_VIEW_IDLE, 0.05f, at); /* half a frame of a loop */
    Test_Check(close_to(at[0][12], 1) && close_to(at[1][12], 1) && close_to(at[1][13], 1), "the joints between two frames");
    Test_Check(close_to(at[1][0], cosf(0.785398f)) && close_to(at[1][1], sinf(0.785398f)), "and their turn");
    Pack_WeaponPoseAt(&spec, &tracks, PACK_VIEW_IDLE, 0.15f, at);
    Test_Check(close_to(at[0][12], 1), "a loop runs back to its first frame");
    Pack_WeaponPoseAt(&spec, &tracks, PACK_VIEW_FIRE, 9, at);
    Test_Check(close_to(at[0][12], 2), "any other clip holds its last frame");
    Test_Check(close_to(Pack_WeaponClipSeconds(&spec, PACK_VIEW_IDLE), 0.2f) && Pack_WeaponClipSeconds(&spec, PACK_VIEW_CHARGE) == 0,
               "the length of a clip");
    Pack_WeaponTracksFree(&tracks);

    track_size = TRACK_BYTES - 1;
    Test_Check(Pack_WeaponTracksLoad(vfs, &spec, &tracks, why, sizeof why) == MOTECH_ERR_FORMAT && strstr(why, "past the file"), why);
    track_size = TRACK_BYTES;
    track[8] = 3;
    Test_Check(Pack_WeaponTracksLoad(vfs, &spec, &tracks, why, sizeof why) == MOTECH_ERR_FORMAT && strstr(why, "MTCL"), why);
    fill_track();
    memset(track + 16 + 12, 0, 16);
    Test_Check(Pack_WeaponTracksLoad(vfs, &spec, &tracks, why, sizeof why) == MOTECH_ERR_FORMAT && strstr(why, "unit length"), why);
    Test_Check(tracks.storage == nullptr, "refused tracks are empty");
    Pack_WeaponFree(&spec);
    motech_vfs_destroy(vfs);
}

/**
 * Runs every check.
 * @return 0 when all hold.
 */
int main(void) {
    whole();
    refused();
    poses();
    return 0;
}
