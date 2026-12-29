#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/PLAYER_TIME_SCALE.H"
#include "include_asm.h"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/VIEWFLAGS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "TYPES.H"
#include "COMMON/MENU_ABBDC_VERSIONS.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "COMMON/OBJRECV5.H"
#include "COMMON/ENTRYRECATE.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/MUSIC_TRACKS.H"
#include "COMMON/CHANNEL.H"
#include "COMMON/PICKUP_VIEWS.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "WEAPONS/WEAPON_POOLS.H"

extern void *g_pickupFlagCarriedText[];
extern void *g_pickupReactionOneText[];
extern void *g_pickupReactionTwoText[];
extern void *g_pickupReactionFourText[];
extern void *g_pickupReactionEightText[];
extern void *g_pickupReactionSixteenText[];
extern void *g_pickupReactionThirtyTwoText[];
extern void *g_pickupReactionSixtyFourText[];
extern void *g_pickupReactionOneTwentyEightText[];
extern void *g_pickupReactionTwoFiftySixText[];
extern void *g_pickupReactionFiveTwelveText[];
extern void *g_pickupReactionOneThousandTwentyFourText[];
extern void *g_pickupReactionTwoThousandFortyEightText[];
extern void *g_pickupReactionFourThousandNinetySixText[];
extern void *g_pickupEffectClearedText[];

extern void Player_IncrementLevelProgress(void *, int);
extern s32 Track_RequestTrackByKey(s32);
extern s32 Graphu64_NextEventRandom(void);
extern int Player_AddAmmo(void *, int, int);

/** Item ids the special handler acts on. */
enum {
    SPECIAL_RETALIATION = 3030,
    SPECIAL_FLAG_CLAIMED = 3031,
    SPECIAL_RANDOM_POWER = 3032,
    SPECIAL_LEVEL_PROGRESS_DOUBLE = 5001,
    SPECIAL_LEVEL_PROGRESS = 5002,
    SPECIAL_EXPLOSIVE_AMMO = 5016,
    SPECIAL_ENERGY_AMMO = 5023,
    SPECIAL_BULLET_AMMO = 5024,
    SPECIAL_PROFILE_COUNT = 5053,
    SPECIAL_HEALTH_BONUS = 5057
};

enum {
    REACTION_COUNT = 13,
    /** Effect bits that a new random power keeps. */
    REACTION_KEPT_FLAGS = PLAYER_FX_SLOWMO | 0x4000,
    SPECIAL_PROFILES = sizeof g_localPlayerProfiles / sizeof g_localPlayerProfiles[0],
    SPECIAL_PLAYER_WEAPONS = sizeof((SharedPlayer *)0)->slots / sizeof((SharedPlayer *)0)->slots[0],
    HEALTH_BONUS = 1280
};

/** One random power: its duration, sound, message and view flash. A flash with no color and no level is none. */
typedef struct Reaction {
    void **text;
    f32 duration;
    s16 sound;
    u8 color[3];
    u8 flash;
} Reaction;

static const Reaction k_reactions[REACTION_COUNT] = {
    {g_pickupReactionOneText, 105.0f, 350, {0, 0, 0}, 0},
    {g_pickupReactionTwoText, 300.0f, 356, {0xFF, 0, 0}, 1},
    {g_pickupReactionFourText, 225.0f, 351, {0, 0, 0}, 0},
    {g_pickupReactionEightText, 150.0f, 357, {0xFF, 0xFF, 0}, 1},
    {g_pickupReactionSixteenText, 150.0f, 352, {0xFF, 0, 0xFF}, 1},
    {g_pickupReactionThirtyTwoText, 180.0f, 358, {0, 0, 0}, 0},
    {g_pickupReactionSixtyFourText, 225.0f, 353, {0, 0, 0}, 0},
    {g_pickupReactionOneTwentyEightText, 225.0f, 361, {0, 0, 0}, 0},
    {g_pickupReactionTwoFiftySixText, 450.0f, 354, {0, 0, 0}, 0},
    {g_pickupReactionFiveTwelveText, 270.0f, 362, {0, 0, 0}, 1},
    {g_pickupReactionOneThousandTwentyFourText, 180.0f, 355, {0xFF, 0xFF, 0xFF}, 1},
    {g_pickupReactionTwoThousandFortyEightText, 300.0f, 360, {0, 0, 0xFF}, 1},
    {g_pickupReactionFourThousandNinetySixText, 300.0f, 351, {0, 0xFF, 0}, 1},
};

/** Posts a message on a player's view, when the player has one. */
static void post_message(const SharedPlayer *player, void *const *text) {
    if (player->view != nullptr) {
        Camera_PostScreenMessage(g_gameSession.players, (void *)player->view, (u8 *)text[0]);
    }
}

/** Ends a running Frag Tag of the recipient with the switch music. Returns 1 when the switch applied. */
static s32 apply_retaliation(SharedPlayer *recipient) {
    Shared_PlayerSettingsRecord *options = recipient->record;
    CGameStatus *match = &g_gameSettings.counters;

    if (options == nullptr || options->fragTagEnabled != 1 || match->m_bFragTagOn == 0) {
        return 0;
    }
    options->fragTagEnabled = 0U;
    options->assigned = 1;
    match->m_FragTagMode = 2;
    const uint32_t music = G_MusicCurrent();
    /* A second retaliation before the tag is back keeps the music the first one saved. */
    if (music != MUSIC_TRACK_RETALIATION) {
        g_pickupSavedMusicPlaybackEnabled = (s32)music;
    }
    if (music != 0) {
        G_MusicPlay(MUSIC_TRACK_RETALIATION);
    }
    return 1;
}

/** Gives the recipient the free flag and tells every other player. Returns 0, changing nothing, while a player has the
 * flag: a capture, a dead carrier or a new match frees it. */
static s32 apply_flag_claim(SharedPlayer *recipient) {
    CGameStatus *match = &g_gameSettings.counters;

    if (match->m_CTFPlayerWithFlag != 0) {
        return 0;
    }
    match->m_CTFMode = 0;
    match->m_CTFPlayerWithFlag = 1;
    if (recipient->record != nullptr) {
        recipient->record->fragTagEnabled = 1U;
    }
    for (SharedPlayer *other = (SharedPlayer *)g_gameSession.menu[0].m_ActiveList.head; other != nullptr;
         other = other->next) {
        if (other != recipient) {
            post_message(other, g_pickupFlagCarriedText);
        }
    }
    return 1;
}

/** Slows every opponent of the recipient. Every player, the recipient included, is told. */
static void apply_slow_opponents(const SharedPlayer *recipient) {
    SharedPlayer *players = g_gameSession.menu[0].m_Players;

    if (players == nullptr) {
        return;
    }
    for (s32 i = 0; i < g_gameSession.menu[0].count; i++) {
        SharedPlayer *other = &players[i];
        if (other != recipient &&
            (g_gameSettings.counters.teams == 0 ||
             (other->record != nullptr && recipient->record != nullptr && other->record->rank != recipient->record->rank))) {
            other->fxFlags = (s32)((u32)other->fxFlags | PLAYER_FX_SLOWMO);
            other->timeScaleCountdown += 195.0f;
        }
        post_message(other, g_pickupReactionOneText);
    }
}

/** Clears a running random power, or else starts one of the thirteen. */
static void apply_random_power(SharedPlayer *recipient) {
    const f32 pending = recipient->pendingTime;

    recipient->fxLevel = 0.0f;
    recipient->fxColor[0] = 0;
    recipient->fxColor[1] = 0;
    recipient->fxColor[2] = 0;
    if (pending != 0.0f) {
        recipient->pendingTime = 0.0f;
        recipient->parent = 0;
        post_message(recipient, g_pickupEffectClearedText);
        return;
    }
    const u32 kept = (u32)recipient->fxFlags & (u32)REACTION_KEPT_FLAGS;
    const u32 choice = (u32)Graphu64_NextEventRandom() % REACTION_COUNT;
    const Reaction *reaction = &k_reactions[choice];

    recipient->fxFlags = (s32)(1U << choice);
    if (choice == 5) {
        recipient->fxStage = -1;
    }
    recipient->fxTime = reaction->duration;
    G_SoundFlat(reaction->sound);
    if (choice == 0) {
        apply_slow_opponents(recipient);
    } else {
        post_message(recipient, reaction->text);
    }
    if (reaction->flash != 0) {
        for (s32 i = 0; i < 3; i++) {
            recipient->fxColor[i] = reaction->color[i];
        }
        recipient->fxLevel = 255.0f;
        recipient->rightAxisValue = 255.0f / reaction->duration;
    }
    recipient->fxFlags = (s32)((u32)recipient->fxFlags | kept);
}

/** The profile of the recipient, or null for a seat that holds none. */
static Profile *recipient_profile(const SharedPlayer *recipient) {
    if (recipient->playerIndex < 0 || recipient->playerIndex >= SPECIAL_PROFILES) {
        return nullptr;
    }
    return &g_localPlayerProfiles[recipient->playerIndex];
}

/** Adds one of the three ammunition bonuses and counts it in the profile. */
static void apply_ammo_bonus(SharedPlayer *recipient, s32 id) {
    Profile *profile = recipient_profile(recipient);

    if (id == SPECIAL_EXPLOSIVE_AMMO) {
        if (profile != nullptr) {
            profile->bonus2 = (u8)(profile->bonus2 + 10);
        }
        recipient->ammo[2] = (s16)(recipient->ammo[2] + 10);
        Weapon_PoolsRefill(recipient, 2);
        Track_RequestTrackByKey(501);
    } else if (id == SPECIAL_BULLET_AMMO) {
        if (profile != nullptr) {
            profile->bonus0 = (u8)(profile->bonus0 + 50);
        }
        recipient->ammo[0] = (s16)(recipient->ammo[0] + 50);
        Weapon_PoolsRefill(recipient, 0);
        Track_RequestTrackByKey(503);
    } else {
        if (profile != nullptr) {
            profile->bonus1 = (u8)(profile->bonus1 + 50);
        }
        recipient->ammo[1] = (s16)(recipient->ammo[1] + 50);
        Weapon_PoolsRefill(recipient, 1);
        Track_RequestTrackByKey(502);
    }
}

/** Counts level progress once or twice, as the pickup's definition names it. */
static void apply_level_progress(SharedPlayer *recipient, s32 times) {
    Profile *profile = recipient_profile(recipient);
    const SpecialPickupActorDefinitionView *definition = recipient->actor.definition;

    if (profile != nullptr && definition != nullptr) {
        for (s32 i = 0; i < times; i++) {
            Player_IncrementLevelProgress(profile, definition->levelProgressId);
        }
    }
    Track_RequestTrackByKey(500);
}

/** Ids that are handled with feedback alone. */
static bool is_feedback_only(s32 id) {
    return id == 5000 || (id >= 5003 && id <= 5015) || (id >= 5017 && id <= 5022) || (id >= 5025 && id <= 5031) ||
           id == 5033 || id == 5034 || id == 5037 || id == 5052;
}

/* Special pickup handler. The row id selects the effect: match-mode switches (3030, and 3031 which tells every other
   player), a random power (3032), level progress (5001, 5002) and ammunition, health and count bonuses. A handled
   pickup then gives the row's feedback. Returns 1 when handled. */
s32 Pickup_ApplySpecialPickup(SharedPlayer *recipientActor, const PickupSpecialRow *row) {
    s32 handled = 1;

    if (recipientActor == nullptr || row == nullptr || recipientActor->health <= 0) {
        return 0;
    }
    const s32 pickupId = row->head.id;
    Profile *profile = recipient_profile(recipientActor);

    switch (pickupId) {
    case SPECIAL_RETALIATION:
        handled = apply_retaliation(recipientActor);
        break;
    case SPECIAL_FLAG_CLAIMED:
        handled = apply_flag_claim(recipientActor);
        break;
    case SPECIAL_RANDOM_POWER:
        apply_random_power(recipientActor);
        break;
    case SPECIAL_LEVEL_PROGRESS_DOUBLE:
        apply_level_progress(recipientActor, 2);
        break;
    case SPECIAL_LEVEL_PROGRESS:
        apply_level_progress(recipientActor, 1);
        break;
    case SPECIAL_EXPLOSIVE_AMMO:
    case SPECIAL_ENERGY_AMMO:
    case SPECIAL_BULLET_AMMO:
        apply_ammo_bonus(recipientActor, pickupId);
        break;
    case SPECIAL_HEALTH_BONUS:
        if (profile != nullptr) {
            profile->progress += HEALTH_BONUS;
        }
        recipientActor->health += HEALTH_BONUS;
        Track_RequestTrackByKey(504);
        break;
    case SPECIAL_PROFILE_COUNT:
        if (profile != nullptr) {
            profile->count++;
        }
        break;
    default:
        handled = is_feedback_only(pickupId) ? 1 : 0;
        break;
    }
    if (handled != 0) {
        Pickup_ShowFeedback(recipientActor, &row->head);
    }
    return handled;
}

/* Powerup pickup handler (g_pickupPowerupDefinitions rows). A powerup the player already holds, or any pickup in a tag
   match by a player without one of the first two g_playerSpecialModelIds models, only gives the pickup feedback.
   Otherwise the powerup takes weapon key 3 or 7, whichever no action slot uses yet (none free: refused, returns 0);
   outside tag matches it becomes the pending weapon. Then the feedback plays and the entry's ammunition is added.
   Returns 1 when taken. */
int Pickup_HandlePowerWeaponPickup(SharedPlayer *player, const PickupPowerupRow *row) {
    if (player == nullptr || player->record == nullptr || row == nullptr || row->slot < 0 ||
        row->slot >= SPECIAL_PLAYER_WEAPONS) {
        return 0;
    }
    const bool tagged = player->record->fragTagEnabled != 0 && g_gameSettings.counters.m_bFragTagOn != 0;

    if (player->slots[row->slot].category != -1 && (!tagged || player->actor.type == g_playerSpecialModelIds[0] ||
                                                    player->actor.type == g_playerSpecialModelIds[1])) {
        Pickup_ShowFeedback(player, &row->head);
        return 1;
    }
    const bool key3Free = Weapon_InPlace(player, 3) < 0;
    const bool key7Free = Weapon_InPlace(player, 7) < 0;
    player->slots[row->slot].kind = 1;
    if (!key3Free && !key7Free) {
        return 0;
    }
    if (!tagged) {
        player->weaponWheel.m_DisplaySlot = key3Free ? 3 : 7;
        player->slots[row->slot].category = (s8)(key3Free ? 3 : 7);
    }
    Pickup_ShowFeedback(player, &row->head);
    Player_AddAmmo(player, row->ammoSlot, row->ammoCount);
    return 1;
}
