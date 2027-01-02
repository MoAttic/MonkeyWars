/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What a pack character is heard with as it moves: the real watcher and the real voice over a fake match and a fake pack. */
#include <stdarg.h>
#include <string.h>

#include "TYPES.H"
#include "AI/NAV/SIGHT.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/PLAYER_TIME_SCALE.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "PORT/FIGHTER_BODY.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/FIGHTER_SOUND.H"
#include "PORT/GAME_AUDIO.H"
#include "assets/pack_cast.h"
#include "audio/s_events.h"
#include "qcommon/com_rng.h"
#include "test_check.h"

enum { STANDS = 2, WALKS = 3, RISES = 5, FALLS = 6, TREADS = 9, SWIMS = 12, ON_WATER = 0x2004, IN_WATER = 0x1000 };

double g_tickSeconds = 1.0 / 30.0;
float g_playerWalkingStepInterval = 6.0f, g_playerWalkingStepSpeedThreshold = 5.12f;
GameSession g_gameSession;
Shared_Game g_gameSettings;
CollisionResult *g_collisionCurrentActor;

static Pack_Character s_character = {.id = "scout", .pack = "fixture"};
static bool s_speaks, s_spots, s_shoots;
static bool s_walled;     /* a wall stands between the two players */
static float s_angle;     /* where the foe stands to the heading of the player */
static int s_looks;       /* the looks across the arena */
static CollisionResult s_contact;
static char s_heard[256]; /* the names of the cues, each behind a space */

/** Notes the name of a cue behind those heard before. */
static void hear(const char *cue) {
    const size_t at = strlen(s_heard);
    const int length = snprintf(s_heard + at, sizeof s_heard - at, " %s", cue);
    Test_Check(length > 0 && (size_t)length < sizeof s_heard - at, "the names fit");
}

const Pack_Character *Pack_CastByNumber(int number) {
    return number == PACK_CHARACTER_FIRST ? &s_character : NULL;
}
int Fighter_Number(const Shared_PlayerSettingsRecord *record) {
    return PACK_CHARACTER_FIRST + record->look - 1;
}
bool S_PackQuipOf(const char *pack, const char *owner, const char *cue, S_PackQuip *out) {
    Test_Check(strcmp(pack, "fixture") == 0 && strcmp(owner, "scout") == 0, "the quip of the look");
    if (strcmp(cue, "enemy_spot") == 0 ? !s_spots : !s_speaks)
        return false;
    *out = (S_PackQuip){.chance = 1.0f, .cooldown = 60.0f};
    return true;
}
f32 Barrel_GetSignedAngleToPoint(void *actor, CVector3 point) {
    (void)actor;
    (void)point;
    return s_angle;
}
s32 Nav_CanSeePlayer(SharedPlayer *viewer, const SharedPlayer *target) {
    Test_Check(viewer != target, "nobody looks for itself");
    ++s_looks;
    g_collisionCurrentActor->actor = &viewer->actor; /* as a sweep leaves its own contact */
    return !s_walled;
}
uint32_t S_PackCue(const char *pack, S_CueOwner kind, const char *owner, const char *cue) {
    return kind == S_OWNER_CHARACTER && strcmp(cue, "select") == 0 ? 77 : 0;
}
uint32_t G_SoundFlat(uint32_t cue) {
    Test_Check(cue == 77, "the select line of the pack");
    hear("select");
    return 1;
}
bool Fighter_PlayCue(SharedPlayer *player, const char *cue) {
    (void)player;
    hear(cue);
    return true;
}
bool Fighter_Shoots(const SharedPlayer *player) {
    (void)player;
    return s_shoots;
}
static bool s_holdsAttack; /* the battle cry setting holds the attack cue back */
bool MeleeVocals_TakesPackAttack(SharedPlayer *player) {
    (void)player;
    return s_holdsAttack;
}
static const SharedPlayer *s_crier; /* the one melee attacker under COMBAT, or none */
bool MeleeVocals_CriesAtSight(const SharedPlayer *player) {
    return player == s_crier;
}
void MeleeVocals_Cry(SharedPlayer *player) {
    (void)player;
    hear("cry");
}
void MeleeVocals_Step(float seconds) {
    (void)seconds;
}
void MeleeVocals_Reset(void) {
}
int Runner_BotPilot(void) {
    return 0;
}
MoTechRng *Com_RngLocal(Com_RngModule module) {
    static MoTechRng random;
    static bool seeded;
    if (!seeded)
        motech_rng_seed(&random, 1, 2);
    seeded = true;
    Test_Check(module == COM_RNG_QUIP, "a draw of its own, which leaves the match alone");
    return &random;
}
void G_Fatal(const char *format, ...) {
    (void)format;
    Test_Check(0, "no player without a seat");
}

/** Runs ticks and tells whether exactly these cues were heard. */
static bool hears(int ticks, const char *cues) {
    s_heard[0] = '\0';
    while (ticks-- > 0)
        Fighter_SoundStep();
    return strcmp(s_heard, cues) == 0;
}

/** Makes a player a person or a bot. */
static void drive(SharedPlayer *player, bool bot) {
    player->computerControlled = bot;
    player->record->locked = bot;
}

/** The line at the sight of an enemy: who counts as one, and when. */
static void check_sight(SharedPlayer *player, SharedPlayer *foe) {
    LevelActor *const touched = &foe->actor;
    s_contact.actor = touched;
    s_angle = 0.0f;
    foe->record->rank = 0;
    g_gameSettings.counters.teams = 0;
    s_spots = true;
    s_looks = 0;
    Fighter_SoundReset();
    Test_Check(hears(30, "") && s_looks == 0, "a fighter alone spots nobody");
    player->next = foe;

    s_walled = true;
    Test_Check(hears(30, "") && s_looks == 15, "a wall hides the foe, and a tick looks at one player alone");
    s_walled = false;
    s_angle = -1.0f;
    Test_Check(hears(30, ""), "one beside the fighter is not in view");
    s_angle = -0.5f;
    foe->fxFlags = PLAYER_FX_CLOAKED;
    Test_Check(hears(30, ""), "nor is a cloaked one");
    foe->fxFlags = 0;
    foe->health = 0;
    Test_Check(hears(30, ""), "nor a dead one");
    foe->health = 100;
    g_gameSettings.counters.teams = 1;
    Test_Check(hears(30, ""), "a player of the same team is no enemy");
    foe->record->rank = 1;
    Test_Check(hears(2, " enemy_spot"), "one of the other team is spotted as it comes into view");
    Test_Check(hears(3000, ""), "and never again while it stays there, even after the cooldown");
    Test_Check(s_contact.actor == touched, "a look leaves the last contact of the match as it was");
    s_walled = true;
    Test_Check(hears(90, ""), "a wall comes between");
    s_walled = false;
    Test_Check(hears(2, " enemy_spot"), "and the foe is spotted anew");
    s_walled = true;
    Test_Check(hears(90, ""), "it hides again");
    s_walled = false;
    Test_Check(hears(90, ""), "and is back before the cooldown is over");
    Fighter_SoundReset();
    s_spots = false;
    s_looks = 0;
    Test_Check(hears(30, "") && s_looks == 0, "a fighter without the line does not look");
    player->next = NULL;
}

/** The quip, by the same view, walls and cooldown: once as a fight begins. */
static void check_quip(SharedPlayer *player, SharedPlayer *foe) {
    s_speaks = true;
    s_angle = 0.0f;
    s_walled = true;
    player->next = foe;
    Fighter_SoundReset();
    Test_Check(hears(30, ""), "a wall hides the foe from the quip too");
    s_walled = false;
    s_angle = -1.0f;
    Test_Check(hears(30, ""), "and one beside the fighter starts no fight");
    s_angle = -0.5f;
    Test_Check(hears(2, " quip"), "a fighter says its quip as a foe comes into view");
    Test_Check(hears(3000, ""), "and not again while the foe stays there");
    s_walled = true;
    Test_Check(hears(90, ""), "the fight ends");
    s_walled = false;
    Test_Check(hears(2, " quip"), "and a new one begins after the cooldown");
    s_walled = true;
    Test_Check(hears(90, ""), "it ends too");
    s_walled = false;
    Test_Check(hears(90, ""), "and the next begins before the cooldown is over");
    s_spots = true;
    Fighter_SoundReset();
    const bool spotted = hears(90, " enemy_spot"), quipped = strcmp(s_heard, " quip") == 0; /* as the draw falls */
    Test_Check(spotted || quipped, "a fighter with both lines says one of them, once");
    s_spots = false;
    s_speaks = false;
    Fighter_SoundReset();
    Test_Check(hears(30, ""), "a fighter without a line says none");
    player->next = NULL;
}

/** The battle cry goes by the same view as enemy_spot, with its own chance and pause, with and without a look. The draw of the
 * fake is random, so many fresh sights are counted. */
static void check_cries(SharedPlayer *player, SharedPlayer *foe) {
    const int look = player->record->look;
    s_angle = 0.0f;
    s_crier = player;
    player->next = foe;
    for (int looks = 0; looks < 2; ++looks) {
        player->record->look = looks;
        Fighter_SoundReset();
        int cried = 0;
        for (int sight = 0; sight < 200; ++sight) {
            s_walled = false;
            s_heard[0] = '\0';
            Fighter_SoundStep();
            Fighter_SoundStep();
            cried += strstr(s_heard, " cry") != NULL;
            s_walled = true;
            for (int tick = 0; tick < 150; ++tick) /* out of view past the gap and the pause */
                Fighter_SoundStep();
        }
        Test_Check(cried > 50 && cried < 110, "about two sights in five bring a cry");
    }
    s_crier = NULL;
    s_walled = false;
    s_looks = 0;
    player->record->look = 0;
    Fighter_SoundReset();
    Test_Check(hears(3000, "") && s_looks == 0, "no cry and no look without a melee attack under COMBAT");
    player->record->look = look;
    player->next = NULL;
}

/** A person and a bot who see each other both speak. */
static void check_pair(SharedPlayer *player, SharedPlayer *foe) {
    drive(player, false);
    drive(foe, true);
    foe->record->look = 1;
    player->next = foe;
    s_speaks = true;
    Fighter_SoundReset();
    Test_Check(hears(30, " quip quip"), "each says its quip at the other");
    s_speaks = false;
    s_spots = true;
    Fighter_SoundReset();
    Test_Check(hears(30, " enemy_spot enemy_spot"), "each spots the other");
    s_spots = false;
    foe->record->look = 0;
    player->next = NULL;
}

/** The voice runs at the pace of its player at any tick rate: a quarter of it in slow motion, a third more in haste. */
static void check_pace(SharedPlayer *player) {
    static const int rates[] = {30, 60, 120, 144};
    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; ++i) {
        const int second = rates[i];
        g_tickSeconds = 1.0 / second;
        player->actionState = WALKS;
        player->fxFlags = 0;
        Fighter_SoundReset();
        Test_Check(hears(second, " footstep footstep"), "a step each 0.4 seconds at any tick rate");
        player->fxFlags = PLAYER_FX_SLOWMO;
        Fighter_SoundReset();
        Test_Check(hears(second, "") && hears(3 * second, " footstep footstep"), "a slowed walk steps each 1.6 seconds");
        player->fxFlags = PLAYER_FX_HASTE;
        Fighter_SoundReset();
        Test_Check(hears(second, " footstep footstep footstep"), "a hasty walk steps each 0.3 seconds");

        player->actionState = STANDS;
        player->fxFlags = PLAYER_FX_SLOWMO;
        Fighter_SoundReset();
        s_shoots = true;
        Test_Check(hears(1, " attack"), "a slowed player attacks");
        s_shoots = false;
        Test_Check(hears(2 * second, ""), "and rests for half a second of its own");
        s_shoots = true;
        Test_Check(hears(1, ""), "so the next shot goes on with the attack");
        s_shoots = false;
        Test_Check(hears(4 * second, ""), "a whole second of its own ends it");
        s_shoots = true;
        Test_Check(hears(1, " attack"), "and the next shot is a new one");
        s_shoots = false;
    }
    g_tickSeconds = 1.0 / 30.0;
    player->fxFlags = 0;
    Fighter_SoundReset();
}

int main(void) {
    static SharedPlayer player, foe;
    static Shared_PlayerSettingsRecord foe_record;
    static Shared_PlayerSettingsRecord record;
    player.record = &record;
    player.health = 100;
    player.onGround = 1;
    player.actionState = WALKS;
    player.verticalSpeed = 10.0f;
    g_gameSession.menu[0].m_ActiveList.head = &player;
    g_collisionCurrentActor = &s_contact;
    foe.record = &foe_record;
    foe.health = 100;
    foe.playerIndex = 1;

    Test_Check(hears(60, ""), "a base character makes the sounds of the game alone");
    record.look = 1;
    Test_Check(hears(30, " footstep footstep"), "a step each 0.4 seconds, the pace of the cartridge");
    check_pace(&player);
    player.actionState = WALKS;
    player.verticalSpeed = 1.0f;
    Test_Check(hears(60, ""), "a creep is silent");
    player.actionState = RISES;
    Test_Check(hears(1, " jump"), "a jump");
    player.actionState = FALLS;
    Test_Check(hears(20, ""), "and its fall");
    player.actionState = STANDS;
    Test_Check(hears(20, " land"), "a landing");
    player.actionState = RISES;
    Test_Check(hears(5, " jump"), "a jump into the water");
    player.actionState = SWIMS;
    player.actor.motionState = IN_WATER;
    Test_Check(hears(20, ""), "ends in the splash that its state plays");
    player.actionState = FALLS;
    player.actor.motionState = 0;
    Test_Check(hears(5, " jump"), "a leap out of the water");
    player.actionState = TREADS;
    player.actor.motionState = ON_WATER;
    Test_Check(hears(20, ""), "ends without a thump on top of it");
    player.actor.motionState = 0;
    player.actionState = STANDS;
    s_shoots = true;
    Test_Check(hears(30, " attack"), "a burst is one attack");
    s_shoots = false;
    Fighter_SoundReset();
    s_holdsAttack = true;
    s_shoots = true;
    Test_Check(hears(30, ""), "the battle cry setting holds the attack line back");
    s_holdsAttack = s_shoots = false;
    Fighter_SoundReset();
    for (int bot = 0; bot < 2; ++bot) {
        drive(&player, bot != 0);
        check_sight(&player, &foe);
        check_quip(&player, &foe);
    }
    check_pair(&player, &foe);
    check_cries(&player, &foe);

    s_heard[0] = '\0';
    Fighter_PlaySelect(PACK_CHARACTER_FIRST);
    Test_Check(strcmp(s_heard, " select") == 0, "the line of a chosen fighter");
    puts("fighter_sound ok");
    return 0;
}
