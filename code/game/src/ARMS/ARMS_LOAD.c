/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The loaded pack weapons: their models, first person keys and records, and which of them each player holds. A weapon
 * that does not load is hidden with its reason, and nobody gets it.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/PACK_ARMS.H"
#include "PORT/RUNNER_MATCH.H"
#include "PORT/TRIAL_PARTNER.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "WEAPONS/WEAPON_POOLS.H"
#include "pack_arms.h"
#include "audio/s_events.h"
#include "motech/status.h"
#include "qcommon/com_format.h"

extern uintptr_t g_packWeaponStates[];

/* Model keys, above those of the characters, the menu and the parts of the dead. */
static constexpr uint32_t ARMS_KEY = GEOMETRY_PACK_KEY + 0x400000u;
static_assert((uint64_t)ARMS_KEY + (uint64_t)PACK_WEAPON_LAST * ARMS_PARTS < UINT32_MAX, "every model has a key");
enum { AIM_ICON = 730, WHY_BYTES = 256, STORE_MOST = INT16_MAX };

static Arm **s_arms; /* by place in the row, grown as weapons are asked for */
static size_t s_arm_places;

/**
 * Gives the model key of a part.
 * @param number The weapon number.
 * @param part The part.
 * @return The key.
 */
static uint32_t key_of(int number, ArmsPart part) {
    return ARMS_KEY + (uint32_t)(number - PACK_WEAPON_FIRST) * ARMS_PARTS + (uint32_t)part;
}

/**
 * Finds the file of a part.
 * @param spec The weapon.
 * @param part The part.
 * @return The path, empty when the weapon has no such model.
 */
static const char *path_of(const Pack_WeaponSpec *spec, ArmsPart part) {
    switch (part) {
    case ARMS_PART_VIEW: return spec->views[PACK_DETAIL_HIGH].model;
    case ARMS_PART_VIEW_LOW: return spec->views[PACK_DETAIL_LOW].model;
    case ARMS_PART_HELD: return spec->model_world;
    case ARMS_PART_MENU: return spec->menu_model;
    case ARMS_PART_SHOT: return spec->modes[0].projectile.model;
    case ARMS_PART_SHOT_ALT: return spec->modes[1].projectile.model;
    case ARMS_PART_MUZZLE: return spec->modes[0].muzzle_fx.model;
    case ARMS_PART_MUZZLE_ALT: return spec->modes[1].muzzle_fx.model;
    case ARMS_PART_IMPACT: return spec->modes[0].impact_fx.model;
    case ARMS_PART_IMPACT_ALT: return spec->modes[1].impact_fx.model;
    case ARMS_PARTS:
    default: return "";
    }
}

/**
 * Stands the turning model about its own middle, in the axes of the menu models: x turned over, y forward and z up.
 * @param model The model.
 * @return Its longest side.
 */
static float centre(Pack_Model *model) {
    float low[3] = {INFINITY, INFINITY, INFINITY}, high[3] = {-INFINITY, -INFINITY, -INFINITY}, longest = 0.0f;
    for (uint32_t v = 0; v < model->vertex_count; ++v) {
        for (size_t c = 0; c < 3; ++c) {
            low[c] = fminf(low[c], model->vertices[v].position[c]);
            high[c] = fmaxf(high[c], model->vertices[v].position[c]);
        }
    }
    for (size_t c = 0; c < 3; ++c)
        longest = fmaxf(longest, high[c] - low[c]);
    for (uint32_t v = 0; v < model->vertex_count; ++v) {
        float *at = model->vertices[v].position;
        const float place[3] = {at[0] - 0.5f * (low[0] + high[0]), at[1] - 0.5f * (low[1] + high[1]), at[2] - 0.5f * (low[2] + high[2])};
        at[0] = -place[0];
        at[1] = place[2];
        at[2] = place[1];
        if (model->normals == NULL)
            continue;
        float *way = model->normals[v];
        const float normal[3] = {way[0], way[1], way[2]};
        way[0] = -normal[0];
        way[1] = normal[2];
        way[2] = normal[1];
    }
    return longest;
}

/**
 * Checks and prepares a model that was read.
 * @param arm The weapon.
 * @param part The part.
 * @param model The model.
 * @return NULL for a good one, else the reason.
 */
static const char *fit(Arm *arm, ArmsPart part, Pack_Model *model) {
    const bool viewed = part == ARMS_PART_VIEW || part == ARMS_PART_VIEW_LOW;
    if (!viewed && model->bone_count != 0)
        return "has a skin and is no first person model";
    if (viewed) {
        const Pack_ViewDetail detail = part == ARMS_PART_VIEW ? PACK_DETAIL_HIGH : PACK_DETAIL_LOW;
        float (**inverse)[16] = &arm->inverse[detail];
        if (model->bone_count != arm->spec->views[detail].joint_count)
            return "has another number of joints than its rig";
        if (*inverse == NULL && model->bone_count > 0) {
            *inverse = malloc((size_t)model->bone_count * sizeof **inverse);
            if (*inverse == NULL)
                G_Fatal("Arms: no memory for %s", arm->weapon->name);
            memcpy(*inverse, model->bind, (size_t)model->bone_count * sizeof **inverse);
        }
    }
    if (part == ARMS_PART_MENU) {
        arm->menu_size = centre(model);
        if (!(arm->menu_size > 0.0f))
            return "has no size";
    }
    return NULL;
}

/**
 * Finds the detail that the game draws the weapon before the eye in now, by the option and the number of views.
 * @param arm The weapon.
 * @return The detail.
 */
Pack_ViewDetail Arms_Detail(const Arm *arm) {
    return Pack_WeaponDetail(arm->spec, use_hd_weapon_models(g_gameSession.players->active.count) != 0);
}

/**
 * Loads a model of a weapon unless it is held.
 * @param arm The weapon.
 * @param part The part.
 * @return Its key, 0 when the weapon has no such model or it does not load. The weapon is hidden then.
 */
uint32_t Arms_Model(Arm *arm, ArmsPart part) {
    const char *path = path_of(arm->spec, part);
    const uint32_t key = key_of(arm->number, part);
    if (path[0] == '\0')
        return 0;
    if (Geometry_ModelHeld(key))
        return key;
    Pack_Model model;
    char why[WHY_BYTES];
    const int status = Pack_ModelLoadPath(Geometry_ModelsVfs(), path, &model);
    if (status == MOTECH_ERR_NOMEM)
        G_Fatal("Arms: no memory for %s", path);
    const char *fault = status == MOTECH_OK ? fit(arm, part, &model) : motech_status_name(status);
    R_ModelHandle handle = R_MODEL_INVALID;
    if (fault == NULL) {
        handle = R_ModelRegister(&model);
        if (handle == R_MODEL_INVALID)
            fault = "is refused by the renderer";
    }
    if (fault != NULL) {
        Com_Text(why, sizeof why, "%s: %s", path, fault);
        Pack_ModelFree(&model);
        Pack_ArsenalHide(arm->number, why);
        return 0;
    }
    Geometry_ModelAdopt(key, handle, &model);
    return key;
}

/**
 * Points a node at the model of a key.
 * @param node The node.
 * @param key The key of a held model.
 */
void Arms_NodeSet(ArmsNode *node, uint32_t key) {
    Geometry_ModelBlockWrite(node->block, key);
    node->node = (CacheResourceNode){.data = node->block, .references = 1, .flags = ARMS_NODE_IN_USE};
}

/**
 * Finds the number of a store of the game.
 * @param store Where a weapon draws its rounds from.
 * @return 0 to 2, or -1 for a pool and for none.
 */
static s32 shared_store(Pack_AmmoStore store) {
    switch (store) {
    case PACK_AMMO_BULLETS: return 0;
    case PACK_AMMO_ENERGY: return 1;
    case PACK_AMMO_EXPLOSIVES: return 2;
    case PACK_AMMO_NONE:
    case PACK_AMMO_POOL:
    default: return -1;
    }
}

/**
 * Finds the weapon of a record.
 * @param record A record of a pack weapon.
 * @return The weapon.
 */
static const Arm *arm_of(const WeaponRecord *record) {
    return (const Arm *)(const void *)((const char *)record - offsetof(Arm, record));
}

/**
 * Finds a mode of a weapon.
 * @param arm The weapon.
 * @param mode 1 for the first mode, 2 for the second.
 * @return The mode, the first one for a weapon without a second.
 */
static const Pack_WeaponMode *mode_of(const Arm *arm, s32 mode) {
    return &arm->spec->modes[mode == 2 && arm->spec->mode_count == 2 ? 1 : 0];
}

/**
 * Finds the store of the game that feeds a mode.
 * @param record The record.
 * @param mode 1 or 2.
 * @return 0 to 2, or -1 for a pool and for none.
 */
static s32 store_of(const WeaponRecord *record, s32 mode) {
    return shared_store(mode_of(arm_of(record), mode)->store);
}

/**
 * Counts the rounds a player has for a mode of a weapon.
 * @param player The player.
 * @param record The record.
 * @param mode 1 or 2.
 * @return The rounds, -1 for a mode that needs none.
 */
static s32 rounds_of(const SharedPlayer *player, const WeaponRecord *record, s32 mode) {
    const Pack_WeaponMode *fed = mode_of(arm_of(record), mode);
    const s32 store = shared_store(fed->store);
    if (store >= 0)
        return player->ammo[store];
    const s32 place = fed->pool == NULL ? -1 : Weapon_PoolPlace(player, fed->pool);
    return place < 0 ? -1 : player->pools[place].rounds;
}

/**
 * Tells whether the rounds are there for one shot of a mode.
 * @param player The player.
 * @param record The record.
 * @param mode 1 for the first mode, 2 for the second.
 * @return True when the weapon is held, has the mode and has the rounds.
 */
static bool armed(const SharedPlayer *player, const WeaponRecord *record, s32 mode) {
    const Arm *arm = arm_of(record);
    const bool has = mode >= 1 && mode <= (s32)arm->spec->mode_count;
    return has && Weapon_PlaceOf(player, arm->number) >= 0 &&
           Arms_Armed(&arm->spec->ammo, &arm->spec->modes[mode - 1], rounds_of(player, record, mode));
}

/**
 * Fills the record by which the game knows a weapon.
 * @param arm The weapon.
 */
static void make_record(Arm *arm) {
    const Pack_WeaponSpec *spec = arm->spec;
    void *classes[PACK_WEAPON_MODES] = {NULL, NULL};
    for (uint32_t m = 0; m < spec->mode_count; ++m) {
        const s32 store = shared_store(spec->modes[m].store);
        if (store < 0)
            continue;
        arm->shared[m].store = (s16)store;
        arm->shared[m].most = STORE_MOST;
        arm->shared[m].effect = -1;
        arm->shared[m].cost = (s16)spec->modes[m].cost;
        classes[m] = &arm->shared[m];
    }
    arm->title = arm->weapon->title;
    arm->operations = (WeaponOperations){
        .rounds = rounds_of,
        .store = store_of,
        .armed = armed,
        .drawView = Arms_DrawView,
        .drawHeld = Arms_DrawHeld,
        .icon = Pack_ArsenalPictureOf(arm->number, PACK_PICTURE_ICON),
        .altIcon = Pack_ArsenalPictureOf(arm->number, PACK_PICTURE_ALT_ICON),
        .ammoIcons = {Pack_ArsenalPictureOf(arm->number, PACK_PICTURE_AMMO), Pack_ArsenalPictureOf(arm->number, PACK_PICTURE_ALT_AMMO)},
        .crosshair = spec->crosshair[0] != '\0' ? Pack_ArsenalPictureOf(arm->number, PACK_PICTURE_CROSSHAIR) : -1,
        .rangeMin = spec->bot.range_min * LEVEL_UNITS_PER_METRE,
        .rangeMax = spec->bot.range_max * LEVEL_UNITS_PER_METRE,
        .weight = spec->bot.weight,
        .lead = spec->bot.lead,
        .pools = {spec->modes[0].pool, spec->modes[1].pool},
    };
    const WeaponRecord *carrier = g_weaponInfoByType[PACK_ARMS_CARRIER];
    arm->record = (WeaponRecord){
        .name = (void *)&arm->title,
        .fields = {.model = carrier->fields.model, .ammunition = -1, .alternate = -1, .angleIndex = AIM_ICON, .idle = AIM_ICON},
        .flags = carrier->flags,
        .classes = {classes[0], classes[1], NULL, {classes[0], classes[1], NULL}},
        .bounds = carrier->bounds,
        .states = g_packWeaponStates,
        .operations = &arm->operations,
    };
    for (uint32_t m = 0; m < spec->mode_count; ++m)
        arm->record.attacks[m] = (WeaponAttack){.move = (s32)spec->modes[m].attack, .seconds = spec->modes[m].interval};
}

/**
 * Makes room for a weapon in the row of the loaded ones.
 * @param place The place of the weapon in the arsenal.
 */
static void make_place(size_t place) {
    if (place < s_arm_places)
        return;
    Arm **grown = (Arm **)realloc((void *)s_arms, (place + 1) * sizeof *grown);
    if (grown == NULL)
        G_Fatal("Arms: no memory for %zu weapons", place + 1);
    while (s_arm_places <= place)
        grown[s_arm_places++] = NULL;
    s_arms = grown;
}

/**
 * Finds a weapon and loads what a match needs of it.
 * @param number The weapon number.
 * @return The weapon, NULL when it does not load.
 */
Arm *Arms_Of(int number) {
    const Pack_Weapon *weapon = Pack_ArsenalByNumber(number);
    if (weapon == NULL || weapon->hidden)
        return NULL;
    const size_t place = (size_t)(number - PACK_WEAPON_FIRST);
    make_place(place);
    Arm *arm = s_arms[place];
    if (arm == NULL) {
        arm = calloc(1, sizeof *arm);
        if (arm == NULL)
            G_Fatal("Arms: no memory for %s", weapon->name);
        arm->number = number;
        arm->weapon = weapon;
        arm->spec = &weapon->spec;
        make_record(arm);
        s_arms[place] = arm;
    }
    for (size_t detail = 0; detail < PACK_DETAILS; ++detail) {
        const Pack_WeaponView *view = &arm->spec->views[detail];
        if (view->joint_count == 0 || arm->tracks[detail].storage != NULL)
            continue;
        char why[WHY_BYTES];
        const int status = Pack_WeaponTracksLoad(Geometry_ModelsVfs(), view, &arm->tracks[detail], why, sizeof why);
        if (status == MOTECH_ERR_NOMEM)
            G_Fatal("Arms: no memory for %s", weapon->name);
        if (status != MOTECH_OK) {
            Pack_ArsenalHide(number, why);
            return NULL;
        }
    }
    for (int part = 0; part < ARMS_PARTS; ++part) {
        const bool wanted = part != ARMS_PART_MENU && path_of(arm->spec, (ArmsPart)part)[0] != '\0';
        if (wanted && Arms_Model(arm, (ArmsPart)part) == 0)
            return NULL;
    }
    return arm;
}

/**
 * Starts a sound of a weapon.
 * @param arm The weapon.
 * @param cue The cue name.
 * @param place Where it sounds.
 * @return Its voice, 0 for a cue the pack lists as missing.
 */
uint32_t Arms_Cue(const Arm *arm, const char *cue, CVector3 place) {
    const uint32_t sound = S_PackCue(arm->weapon->pack, S_OWNER_WEAPON, arm->weapon->id, cue);
    return sound == 0 ? 0 : G_SoundAt(sound, place, -1);
}

uint32_t Arms_HandCue(const Arm *arm, const char *cue, const SharedPlayer *player) {
    return Arms_ShotCue(arm, cue, player, player->actor.position0);
}

uint32_t Arms_ShotCue(const Arm *arm, const char *cue, const SharedPlayer *player, CVector3 place) {
    const uint32_t sound = S_PackCue(arm->weapon->pack, S_OWNER_WEAPON, arm->weapon->id, cue);
    return sound == 0 ? 0 : G_SoundShot(sound, place, -1, player);
}

/**
 * Opens a row for the pool of a weapon that a player just got. A pool that another weapon of the player uses keeps its rounds.
 * @param player The player, who holds the weapon.
 * @param pool The pool.
 * @param used Whether the player held a weapon of the pool before.
 */
static void join_pool(SharedPlayer *player, const Pack_AmmoPool *pool, bool used) {
    s32 place = Weapon_PoolPlace(player, pool);
    if (used && place >= 0)
        return;
    for (s32 i = 0; place < 0 && i < WEAPON_POOL_ROWS; ++i) {
        if (!Weapon_PoolUsed(player, player->pools[i].pool))
            place = i;
    }
    if (place < 0)
        G_Fatal("Arms: no row for the ammo pool %s", pool->id); /* a wheel of 8 places uses 16 pools at most */
    player->pools[place] = (PoolHeld){.pool = pool, .rounds = (s16)pool->start};
}

/**
 * Gives a player a pack weapon.
 * @param player The player.
 * @param number The weapon number.
 * @param place The place of the wheel, 0 to 7.
 * @return False when the place holds the weapon in hand or the weapon does not load.
 */
bool PackArms_Give(SharedPlayer *player, s32 number, s32 place) {
    if (place < 0 || place >= WEAPON_PLACES)
        G_Fatal("Arms: the wheel has no place %d", (int)place);
    WeaponHeld *held = &player->packs[place];
    const bool in_use = held->number == player->selectedWeapon || held->number == player->requestedWeapon;
    if (held->record != NULL && in_use && held->number != number)
        return false;
    Arm *arm = Arms_Of((int)number);
    if (arm == NULL)
        return false;
    const Pack_AmmoPool *const pools[PACK_WEAPON_MODES] = {arm->spec->modes[0].pool, arm->spec->modes[1].pool};
    const bool used[PACK_WEAPON_MODES] = {Weapon_PoolUsed(player, pools[0]), Weapon_PoolUsed(player, pools[1])};
    *held = (WeaponHeld){.record = &arm->record, .number = (s16)number, .loaded = 0, .owned = 1};
    for (size_t m = 0; m < PACK_WEAPON_MODES; ++m) {
        const bool first = m == 0 || pools[m] != pools[0];
        if (pools[m] != NULL && first)
            join_pool(player, pools[m], used[m]);
    }
    return true;
}

/**
 * Lets a player hold a weapon that the snapshot of another machine shows.
 * @param player The player.
 * @param number The weapon number.
 */
void PackArms_Show(SharedPlayer *player, s32 number) {
    if (number < PACK_WEAPON_FIRST || Weapon_Info(player, number) != NULL)
        return;
    for (s32 place = WEAPON_PLACES - 1; place >= 0; --place) {
        if (Weapon_InPlace(player, place) < 0 && PackArms_Give(player, number, place))
            return;
    }
}

/**
 * Counts the rounds of a store that a player carries at most. The first reset of a round runs before the body has its character.
 * Its spawn has filled the stores already, so what is there is the most.
 * @param player The player.
 * @param store The store of the game.
 * @return The rounds.
 */
static s32 most_rounds(SharedPlayer *player, s32 store) {
    extern int Player_GetAmmoCapacity(SharedPlayer *, int);
    return player->actor.definition == NULL ? player->ammo[store] : Player_GetAmmoCapacity(player, store);
}

/**
 * Adds the rounds a spawn brings to a shared store, up to what the character carries.
 * @param player The player.
 * @param arm The weapon.
 */
static void supply_shared(SharedPlayer *player, const Arm *arm) {
    const s32 store = shared_store(arm->spec->ammo.store);
    if (store < 0)
        return;
    const s32 most = most_rounds(player, store), start = (s32)arm->spec->ammo.start;
    const s32 wanted = start < most ? start : most;
    if (player->ammo[store] < wanted)
        player->ammo[store] = (s16)wanted;
}

/**
 * Fills the stores a held pack weapon draws on.
 * @param player The player.
 * @param number The weapon number.
 */
void PackArms_Supply(SharedPlayer *player, s32 number) {
    const WeaponHeld *held = Weapon_Held(player, number);
    if (held == NULL)
        return;
    const Arm *arm = arm_of(held->record);
    for (uint32_t m = 0; m < arm->spec->mode_count; ++m) {
        const s32 store = shared_store(arm->spec->modes[m].store);
        const Pack_AmmoPool *pool = arm->spec->modes[m].pool;
        const s32 place = pool == NULL ? -1 : Weapon_PoolPlace(player, pool);
        if (store >= 0)
            player->ammo[store] = (s16)most_rounds(player, store);
        else if (place >= 0)
            player->pools[place].rounds = (s16)pool->max;
    }
}

/**
 * Gives a player a pack weapon at a spawn, with the rounds it brings. At the melee place it takes the Warhammer away.
 * @param player The player.
 * @param number The weapon number.
 * @param place The place of the wheel.
 */
static void arm_place(SharedPlayer *player, s32 number, s32 place) {
    if (!PackArms_Give(player, number, place))
        return;
    if (place == WEAPON_PLACE_MELEE)
        Weapon_Drop(player, WEAPON_MELEE_WARHAMMER);
    supply_shared(player, Arms_Of((int)number));
}

/**
 * Arms a bot from the open weapons of the packs: one for each key of a loadout, or the weapon of the cartridge there, each as
 * likely as any other. A match without pack weapons draws nothing.
 * @param player The bot.
 */
static void arm_bot(SharedPlayer *player) {
    extern s32 Graphu64_NextRandom(void);
    static const struct { u8 place; Pack_Keys keys; u32 others; } rows[] = {
        {1, PACK_KEYS_BULLETS, 4}, {2, PACK_KEYS_BULLETS, 4}, {5, PACK_KEYS_ENERGY, 8}, {6, PACK_KEYS_ENERGY, 8}, {4, PACK_KEYS_EXPLOSIVES, 3},
        {WEAPON_PLACE_MELEE, PACK_KEYS_MELEE, 1}};
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        const u32 open = (u32)Pack_ArsenalOpenCount(rows[i].keys);
        if (open == 0)
            continue;
        const u32 drawn = (u32)Graphu64_NextRandom() % (open + rows[i].others);
        const s32 number = drawn < open ? Pack_ArsenalOpen(rows[i].keys, drawn) : -1;
        if (number >= 0 && Weapon_Info(player, number) == NULL)
            arm_place(player, number, rows[i].place);
    }
}

/**
 * Tells whether the pack weapons of a settings record are those of the match in play. A one player trial and a trial of the
 * catalog give their own weapons, and an opponent of a trial has those of its fighter, so what an earlier match left in the
 * record is not theirs.
 * @param record The settings of the player.
 * @return True when the player carries them.
 */
static bool carries_rack(const Shared_PlayerSettingsRecord *record) {
    enum { MODE_MATCH = 0, MODE_ONE_PLAYER = 1, MODE_CATALOG = 4 };
    const int mode = g_gameSettings.controllerMode;
    const bool opponent = mode != MODE_MATCH && record->locked == 1 && !Seat_IsTrialPartner(record);
    return mode != MODE_ONE_PLAYER && mode != MODE_CATALOG && !opponent;
}

/**
 * Takes every pack weapon from a player and gives those of the settings record.
 * @param player The player, whose shared stores hold what the spawn gave.
 */
void PackArms_Arm(SharedPlayer *player) {
    memset(player->packs, 0, sizeof player->packs);
    memset(player->pools, 0, sizeof player->pools);
    const Shared_PlayerSettingsRecord *record = player->record;
    if (record == NULL)
        return;
    const bool plays = g_gameSettings.local != 0 && g_gameSettings.controllerMode == 0;
    if (plays && record->locked == 1 && Runner_PinnedWeapon(record) < 0) {
        arm_bot(player);
        return;
    }
    if (!carries_rack(record))
        return;
    for (s32 place = 0; place < WEAPON_PLACES; ++place) {
        const s32 number = record->packWeapons[place];
        if (number >= PACK_WEAPON_FIRST)
            arm_place(player, number, place);
    }
}

/**
 * Loads the turning model of a weapon for the menus.
 * @param number The weapon number.
 * @param size Receives the longest side of the model.
 * @return Its model key, or 0 for a weapon that does not load.
 */
uint32_t PackArms_MenuModel(s32 number, float *size) {
    const Pack_Weapon *weapon = Pack_ArsenalByNumber((int)number);
    if (weapon == NULL || weapon->hidden)
        return 0;
    Arm *arm = Arms_Of((int)number);
    const uint32_t key = arm == NULL ? 0 : Arms_Model(arm, ARMS_PART_MENU);
    *size = key == 0 ? 0.0f : arm->menu_size;
    return key;
}

/**
 * Releases every pack weapon at the end of the program.
 */
void PackArms_Shutdown(void) {
    PackArms_Reset();
    Arms_SeatsDrop();
    for (size_t i = 0; i < s_arm_places; ++i) {
        Arm *arm = s_arms[i];
        if (arm == NULL)
            continue;
        for (int part = 0; part < ARMS_PARTS; ++part)
            Geometry_ModelDrop(key_of(arm->number, (ArmsPart)part));
        for (size_t detail = 0; detail < PACK_DETAILS; ++detail) {
            Pack_WeaponTracksFree(&arm->tracks[detail]);
            free(arm->inverse[detail]);
        }
        free(arm);
    }
    free((void *)s_arms);
    s_arms = NULL;
    s_arm_places = 0;
}
