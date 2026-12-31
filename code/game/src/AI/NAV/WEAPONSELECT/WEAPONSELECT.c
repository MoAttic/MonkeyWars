#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WORLD.H"
#include <stddef.h>
#include <string.h>
#include "COMMON/NAVIGATION_ACTOR_SEARCH_VIEWS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/S2.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "TYPES.H"
#include "COMMON/SELF.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "PORT/GAMEMODE_BRIDGE.H"
#include "PORT/RUNNER_MATCH.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "WEAPONS/WEAPON_RACK.H"
#include "PORT/PACK_ARMS.H"
#include "PORT/TRIAL_PARTNER.H"
#include "AI/NAV/SWAPRATE.H"

/* Picks a computer player's next weapon: in state 14 defers to Nav_RequestRandomArmedWeapon; otherwise gathers the loaded weapons it carries (slot kinds from 0x4C3, with ammunition and allowed by Nav_IsWeaponAllowed_de), filtering the specials by the record's weapon mode (mode 0 or an unknown mode, reset to 0, skips class-1 weapons and treats kind 6 as 5; modes 0 and 1 skip class-2 weapons; mode 2 allows all), and unless it already holds one of them and should keep it (holding kind 4 in gear 2, Particle_CountOwnerListOneEffects reporting a threat, or a 79 percent roll through Nav_RollRandom_de) chooses one at random into 0x770, clearing the brain's switch timer at 0x2E4 when it changes. */









#include "COMMON/RESOURCELOADSTATE.H"
#include "AI/NAV/WEAPONSELECT/WEAPONSELECT.H"


extern void Nav_RequestRandomArmedWeapon(AiController *);

extern s32 Playerai_PlayerHasAmmoForWeapon(SharedPlayer *, s32);

extern s32 Particle_CountOwnerListOneEffects(char *, SharedPlayer *);


extern void Nav_SelectAvailableWeapon(AiController *, s32 *);

/* The player's ammunition slots (the cartridge keeps seven). */
#define WEAPON_AMMO_SLOTS 7

/* Fills the ammunition slot one of a weapon's ammunition class records names. A record is the slot, the most the slot
 * holds, an id and the cost of one use. The slot ends up holding its most, and at least one use. */
static void Weapon_SupplyAmmoClass(SharedPlayer *actor, const s16 *record) {
    /* Old layout quirk, handled here: the view declares three slots, the cartridge keeps seven (slots 3 to 6 belong to
     * Cerebral Bore, PFM Mine, the Sentry Turret and Iron Claw), so the array is indexed through a pointer. */
    s16 *ammo = actor->ammo;
    s32 slot;
    s32 supply;

    if (record == 0) {
        return;
    }
    slot = record[0];
    if (slot < 0 || slot >= WEAPON_AMMO_SLOTS) {
        return;
    }
    supply = record[1];
    if (supply < record[3]) {
        supply = record[3];
    }
    if (ammo[slot] < supply) {
        ammo[slot] = (s16)supply;
    }
}

/* Supplies every ammunition slot the weapon draws on, whatever its slot (a weapon from 18 up has its own slot above 2,
 * and its viewmodel is not drawn and it cannot fire while that slot is empty). */
void Weapon_SupplyAmmoClasses(SharedPlayer *actor, s32 weapon) {
    WeaponRecord *info;

    info = Weapon_Info(actor, weapon);
    Weapon_SupplyAmmoClass(actor, ((const s16 *)(info->classes.weaponClass)));
    Weapon_SupplyAmmoClass(actor, ((const s16 *)(info->classes.alternateClass)));
    Weapon_SupplyAmmoClass(actor, ((const s16 *)(info->classes.thirdClass)));
}

/* The condition of the weapon check a runner scenario runs, and the play mode to go back to after it. */
static s32 armsCondition = RUNNER_ARMS_NONE;
static s32 armsPlayMode;

extern s32 Player_GetProfileAchievementFlag(void *, int);

extern s32 Actor_RequestActorState(void *actor, void *stateController, s32 action);
extern int Cinema_IsSequenceActive(void);
extern s32 Player_GetMaxHealth(void *);

/* The state ids and flags a weapon shows while it waits and while it fires. */
enum {
    ARMS_STATE_IDLE = 2,
    ARMS_STATE_WALK = 3,
    ARMS_STATE_PRIMARY = 4,
    ARMS_STATE_WIND_UP = 5,
    ARMS_STATE_ALTERNATE = 8,
    ARMS_STATE_HELD = 11,
    ARMS_SHIELD = 0x10000,       /* the energy shield of the minigun */
    ARMS_SHIELD_FLAGS = 0x18400, /* and every flag that starts with it */
    ARMS_MINIGUN = 6,
    ARMS_ENERGY = 1 /* the ammunition slot the shield draws on */
};

/* The rounds one alternate use of a weapon takes, as Player_HasAmmoForMode asks for them. */
static s32 Weapon_AlternateNeed(s32 weapon, const s16 *record) {
    switch (weapon) {
    case 3:
        return 25;
    case 4:
        return 48;
    default:
        return record[3];
    }
}

/* Gives a pinned seat exactly the ammunition of the check's condition. */
static void Weapon_ArmPinned(SharedPlayer *actor, s32 weapon) {
    const s16 *alternate = Weapon_Info(actor, weapon)->classes.alternateClass;
    s32 i;

    for (i = 0; i < AMMO_CLASS_COUNT; i++) {
        actor->ammo[i] = 0;
    }
    if (armsCondition == RUNNER_ARMS_EMPTY) {
        return;
    }
    Weapon_SupplyAmmoClasses(actor, weapon);
    if (weapon == ARMS_MINIGUN) {
        actor->ammo[ARMS_ENERGY] = armsCondition == RUNNER_ARMS_SHORT ? 0 : 100;
    } else if (armsCondition == RUNNER_ARMS_SHORT && alternate != 0) {
        actor->ammo[alternate[0]] = (s16)(Weapon_AlternateNeed(weapon, alternate) - 1);
    }
}

/* Whether the profile of a seat holds the alternate mode of its pinned weapon. No profile holds one of a pack weapon. */
static int Weapon_AlternateUnlocked(const SharedPlayer *actor, s32 weapon) {
    return weapon < WEAPON_COUNT && Player_GetProfileAchievementFlag(&g_localPlayerProfiles[actor->playerIndex], weapon) != 0;
}

/* Gives a pinned seat of a check its ammunition, and counts the shots of a pack weapon. */
static void Weapon_ArmChecked(SharedPlayer *actor, s32 weapon, int restart, RunnerArms *seat) {
    if (weapon >= WEAPON_COUNT) {
        PackArms_Check(actor, weapon, armsCondition, restart, seat);
    } else {
        Weapon_ArmPinned(actor, weapon);
    }
}

/* Counts what a pinned seat did in one tick of a check: which mode it fired, what it spent and whether it fell. */
static void Weapon_CountArms(const SharedPlayer *actor, s32 weapon, const s16 given[AMMO_CLASS_COUNT], RunnerArms *seat) {
    const struct Dest *state = &actor->weapon.behavior;
    const bool winds = state->state == ARMS_STATE_WIND_UP || state->state == ARMS_STATE_ALTERNATE || state->state == ARMS_STATE_HELD;
    const bool second = state->fireMode == 2 || state->triggered != 0 || (actor->fxFlags & (u32)ARMS_SHIELD) != 0;
    s32 i;

    seat->held += actor->selectedWeapon == weapon;
    seat->primary += state->state == ARMS_STATE_PRIMARY;
    seat->alternate += winds || second;
    for (i = 0; i < AMMO_CLASS_COUNT && actor->ammo[i] >= given[i]; i++) {
    }
    seat->spent += i < AMMO_CLASS_COUNT;
    seat->down += actor->health <= 0 || actor->jumpCooldown > 0.0f;
}

/* Puts the held weapon of a seat back to its first mode for a new run of a check. */
static void Weapon_RestartArms(SharedPlayer *actor, struct Dest *state) {
    if (state->state == ARMS_STATE_WIND_UP) {
        Actor_RequestActorState(&actor->weapon, state, ARMS_STATE_IDLE);
    }
    state->fireMode = 1;
    state->triggered = 0;
    state->alternate = 0;
    actor->zoomed = 0;
    actor->zoom = 0;
    actor->fxFlags &= ~(u32)ARMS_SHIELD_FLAGS;
}

/* Gives back the play mode that a check took. */
static void Weapon_EndArmsCheck(void) {
    if (armsCondition != RUNNER_ARMS_NONE) {
        g_gameSettings.controllerMode = (u8)armsPlayMode;
        armsCondition = RUNNER_ARMS_NONE;
    }
}

void Weapon_CheckArms(int condition, int restart, RunnerArms arms[RUNNER_SEATS]) {
    static s16 given[RUNNER_SEATS][AMMO_CLASS_COUNT];
    SharedPlayer *actor;
    struct Dest *state;
    RunnerArms *seat;
    s32 weapon;
    s32 slot;

    if (condition == RUNNER_ARMS_NONE) {
        Weapon_EndArmsCheck();
        return;
    }
    if (armsCondition == RUNNER_ARMS_NONE) {
        armsPlayMode = g_gameSettings.controllerMode;
    }
    armsCondition = condition;
    g_gameSettings.controllerMode = condition == RUNNER_ARMS_LOCKED ? 1 : (u8)armsPlayMode;
    if (restart) {
        memset(arms, 0, sizeof arms[0] * RUNNER_SEATS);
    }
    for (actor = g_transientPlayerList; actor != 0; actor = actor->next) {
        slot = (s32)(actor->record - g_gameSettings.playerSettings);
        weapon = Runner_PinnedWeapon(actor->record);
        if (slot < 0 || slot >= RUNNER_HUMANS || weapon < 0) {
            continue;
        }
        seat = &arms[slot];
        state = &actor->weapon.behavior;
        seat->seated = 1;
        seat->unlocked = Weapon_AlternateUnlocked(actor, weapon);
        /* An empty weapon is put away and raised over and over, so each seat counts its own idle ticks. */
        const bool live = Cinema_IsSequenceActive() == 0 && actor->health > 0;
        const bool resting = state->state == ARMS_STATE_IDLE || state->state == ARMS_STATE_WALK;
        seat->ready += live && actor->selectedWeapon == weapon && resting;
        if (restart) {
            Weapon_RestartArms(actor, state);
        } else {
            Weapon_CountArms(actor, weapon, given[slot], seat);
        }
        if (actor->health > 0) {
            actor->health = Player_GetMaxHealth(actor);
        }
        Weapon_ArmChecked(actor, weapon, restart, seat);
        memcpy(given[slot], actor->ammo, sizeof given[slot]);
    }
}

/* Holds a seat to a pack weapon on key 1, with a full store. */
static int hold_pinned_pack(SharedPlayer *actor, s32 weapon) {
    enum { PINNED_PLACE = 1 };
    if (Weapon_PlaceOf(actor, weapon) != PINNED_PLACE && !PackArms_Give(actor, weapon, PINNED_PLACE)) {
        return 0;
    }
    if (armsCondition == RUNNER_ARMS_NONE) {
        PackArms_Supply(actor, weapon);
    }
    actor->requestedWeapon = (s16)weapon;
    Random_NoteRunnerWeapon(actor->record, actor->selectedWeapon, *(const char *const *)Weapon_Info(actor, weapon)->name);
    return 1;
}

/* A runner match can pin a seat to one weapon (Runner_PinnedWeapon): the seat owns it, keeps it supplied with
 * ammunition and always selects it. A weapon check gives the ammunition itself. Answers 1 for a pinned seat, which the
 * callers then leave alone. A mode that chooses the weapons holds a seat the same way. */
int Weapon_HoldPinned(void *player) {
    SharedPlayer *actor = (SharedPlayer *)player;
    const void *record;
    const char *name;
    s32 weapon;

    record = ((void *)(actor->record));
    weapon = Runner_PinnedWeapon(record);
    if (weapon < 0) {
        weapon = G_GameModeWeapon(actor->record);
    }
    if (weapon >= WEAPON_COUNT) {
        return hold_pinned_pack(actor, weapon);
    }
    if (weapon < 0) {
        return 0;
    }
    actor->slots[weapon].kind = 1;
    actor->slots[weapon].category = 0;
    if (armsCondition == RUNNER_ARMS_NONE) {
        Weapon_SupplyAmmoClasses(actor, weapon);
    }
    actor->requestedWeapon = (s16)weapon;
    name = ((const char *)(*((void **)(*((void **)(Weapon_Info(actor, weapon)))))));
    Random_NoteRunnerWeapon(record, actor->selectedWeapon, name);
    return 1;
}

int Nav_HoldPinnedWeapon(AiController *brain) {
    SharedPlayer *actor;

    actor = (SharedPlayer *)((SharedPlayer *)(brain->player));
    if (!Weapon_HoldPinned(actor)) {
        return 0;
    }
    if (actor->selectedWeapon != actor->requestedWeapon) {
        brain->actionDelay = 0;
    }
    return 1;
}

/** The authored frames a bot stays with a weapon it swapped to, five seconds. */
enum { SWAP_WAIT = 150 };

/** Of 100 choices, those in which a bot of the console draws again with a loaded weapon in its hand. */
enum { SWAP_PERCENT = 21 };

/* Lets a bot reach for a weapon, at once when it is another one than it holds. */
static void Nav_RequestWeapon(AiController *brain, s32 weapon) {
    SharedPlayer *const player = brain->player;
    player->requestedWeapon = (s16)weapon;
    if (weapon != player->selectedWeapon) {
        brain->actionDelay = 0;
        brain->swapWait = SWAP_WAIT;
    }
}

/**
 * Tells whether a bot swapped a short while ago and is to stay with a weapon while that is loaded. A melee weapon hits nobody
 * from afar, so it is no reason to stay.
 * @param brain The bot.
 * @param weapon The weapon number.
 * @return False at the rate of the console, which knows no wait.
 */
static bool swap_waits(const AiController *brain, s32 weapon) {
    return brain->swapWait > 0 && !Weapon_IsMelee(weapon) && !Nav_SwapsRapidly();
}

/**
 * Tells whether a bot stays with the weapon it last reached for, in hand or on its way there. The range groups of its character
 * do not count, for a bot changes its way to fight more often than it may swap.
 * @param brain The bot.
 * @return True for a loaded weapon while the wait lasts.
 */
static bool commits(const AiController *brain) {
    SharedPlayer *const player = brain->player;
    const s32 asked = player->requestedWeapon;

    if (asked < 0 || !swap_waits(brain, asked)) {
        return false;
    }
    if (asked >= WEAPON_COUNT) {
        return PackArms_BotHolds(brain, asked);
    }
    return Playerai_PlayerHasAmmoForWeapon(player, asked) != 0;
}

/**
 * Tells whether a bot keeps the loaded weapon in its hand this time.
 * @param brain The bot.
 * @return True while the wait lasts, while weapon 4 runs its second mode or a shot is in flight, and in 79 of 100 choices.
 */
static bool keeps_held(const AiController *brain) {
    SharedPlayer *const player = brain->player;

    if (swap_waits(brain, player->selectedWeapon)) {
        return true;
    }
    if (player->selectedWeapon == 4 && player->weapon.behavior.fireMode == 2) {
        return true;
    }
    if (Particle_CountOwnerListOneEffects((char *)&g_world.batchSlotPool, player) > 0) {
        return true;
    }
    return Graphu64_NextRandom() % 100 >= SWAP_PERCENT;
}

/**
 * Lets a bot in state 14 draw any armed weapon. A new one starts the wait.
 * @param brain The bot.
 */
static void request_any(AiController *brain) {
    const SharedPlayer *const player = brain->player;
    const s32 asked = player->requestedWeapon;

    Nav_RequestRandomArmedWeapon(brain);
    if (player->requestedWeapon != asked) {
        brain->swapWait = SWAP_WAIT;
    }
}

/**
 * Tells whether nothing is left to choose for a bot.
 * @param brain The bot.
 * @return True for a pinned seat, which reaches for its weapon here, and for a bot that stays with its weapon.
 */
static bool is_settled(AiController *brain) {
    return Nav_HoldPinnedWeapon(brain) || commits(brain);
}

/**
 * Draws the next weapon of a bot, from its pack weapons first.
 * @param brain The bot.
 * @param choices The loaded weapons of the cartridge it may take.
 * @param count How many there are.
 */
static void draw_weapon(AiController *brain, const s32 *choices, u32 count) {
    const s32 arms = PackArms_BotChoice(brain, count);

    if (arms >= 0) {
        Nav_RequestWeapon(brain, arms);
    } else if (count > 0) {
        Nav_RequestWeapon(brain, choices[(u32)Graphu64_NextRandom() % count]);
    }
}

static s16 Nav_WeaponClass(s32 weapon) {
    return *((s16 *)(Weapon_Info(NULL, weapon)->classes.weaponClass));
}

/* The weapon a bot of its record's team takes for one of its list, or -1. The third team takes any; the others pass
 * over a class of weapons, and the first also draws weapon 5 in place of 6. */
static s32 Nav_TeamChoice(SharedPlayer *bot, s32 weapon) {
    if (bot->record->team == 2) {
        return weapon;
    }
    if (bot->record->team != 1) {
        bot->record->team = 0;
        if (Nav_WeaponClass(weapon) == 1) {
            return -1;
        }
        if (weapon == 6) {
            weapon = 5;
        }
    }
    return Nav_WeaponClass(weapon) == 2 ? -1 : weapon;
}

/* The weapon a bot may draw from one place of its character, or -1. A racked bot takes the weapon of its rack. */
static s32 Nav_PlaceChoice(AiController *brain, const s32 *ammo, u32 place, bool racked) {
    SharedPlayer *const player = (SharedPlayer *)brain->player;
    s32 weapon = ((struct Model *)(player->actor.definition))->slots[place];
#line 50
    weapon -= 1219;
    if (racked) {
        weapon = Weapon_InPlace(player, (s32)place);
    } else if (weapon == WEAPON_MELEE_WARHAMMER && Weapon_Melee(player) != weapon) {
        return -1; /* a melee weapon of a pack took its place */
    }
    if (weapon < 0 || ammo[place] == 0 || Playerai_PlayerHasAmmoForWeapon(player, weapon) == 0) {
#line 52
        return -1;
    }
    if ((u32)weapon >= 2 && !racked) {
        return Nav_TeamChoice(player, weapon);
    }
    return weapon;
}

void Nav_SelectAvailableWeapon(AiController *brain, s32 *ammo) {
    s32 choices[8];
    u32 count;
    s32 holding;
    u32 i;
    s32 weapon;

    if (((SharedPlayer *)(brain->player))->computerControlled == 0) {
#line 41
        return;
    }
    if (is_settled(brain)) {
        return;
    }
    if (((SharedPlayer *)(brain->player))->slot == 14) {
#line 44
        request_any(brain);
        return;
    }
    /* A pack weapon is in no list of the character, so the pack tells whether the bot holds it. */
    holding = PackArms_BotHolds(brain, ((SharedPlayer *)(brain->player))->selectedWeapon);
    count = 0;
    /* A bot on the side of the players of a run fights with its rack alone, and with every weapon of it. */
    const SharedPlayer *const bot = (const SharedPlayer *)brain->player;
    const bool racked = g_gameSettings.controllerMode == PARTNER_MODE_RUN && Seat_IsTrialPartner(bot->record);
    for (i = count; i < 8; i++) {
        weapon = Nav_PlaceChoice(brain, ammo, i, racked);
        if (weapon < 0) {
            continue;
        }
        choices[count++] = weapon;
        if (weapon == ((SharedPlayer *)(brain->player))->selectedWeapon) {
#line 80
            holding = 1;
        }
    }
    if (holding && keeps_held(brain)) {
#line 85
        return;
    }
    draw_weapon(brain, choices, count);
}

int Nav_SelectWeaponFromFirstAmmoGroup(void *controller) {
    AiController *brain = controller;
    char *ammo = ((char *)(((SharedPlayer *)(brain->player))->actor.definition));
#line 107
    Nav_SelectAvailableWeapon(brain, (s32 *)(void *)(ammo + ((ptrdiff_t)offsetof(WeaponSelectionDefinition, ammoGroups[0]))));
    return 1;
}

int Nav_SelectWeaponFromSecondAmmoGroup(void *controller) {
    AiController *brain = controller;
    char *ammo = ((char *)(((SharedPlayer *)(brain->player))->actor.definition));
#line 114
    Nav_SelectAvailableWeapon(brain, (s32 *)(void *)(ammo + ((ptrdiff_t)offsetof(WeaponSelectionDefinition, ammoGroups[1]))));
    return 1;
}

int Nav_SelectWeaponFromThirdAmmoGroup(void *controller) {
    AiController *brain = controller;
    char *ammo = ((char *)(((SharedPlayer *)(brain->player))->actor.definition));
#line 121
    Nav_SelectAvailableWeapon(brain, (s32 *)(void *)(ammo + ((ptrdiff_t)offsetof(WeaponSelectionDefinition, ammoGroups[2]))));
    return 1;
}

int Nav_SelectSecondAmmoGroupVariantOne(void *controller) {
    AiController *brain = controller;
    char *ammo = ((char *)(((SharedPlayer *)(brain->player))->actor.definition));
#line 128
    Nav_SelectAvailableWeapon(brain, (s32 *)(void *)(ammo + ((ptrdiff_t)offsetof(WeaponSelectionDefinition, ammoGroups[1]))));
    return 1;
}

int Nav_SelectSecondAmmoGroupVariantTwo(void *controller) {
    AiController *brain = controller;
    char *ammo = ((char *)(((SharedPlayer *)(brain->player))->actor.definition));
#line 135
    Nav_SelectAvailableWeapon(brain, (s32 *)(void *)(ammo + ((ptrdiff_t)offsetof(WeaponSelectionDefinition, ammoGroups[1]))));
    return 1;
}
