/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Pickup_ApplySpecialPickup reads the game root g_gamePlayerAndMenuState, which is guest memory laid out with 32 bit
   pointers. The 64 bit view of the root held host pointer members, so every later offset moved and the active player list
   was read as a host pointer built from two guest words (fault address 0x16dc80692b7c). The test lays the
   root out the way guest code does and runs two pickup commands against it. The pickup object is the game's own, the
   resolver and the sound, message and track calls are faked here. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit path"
#endif

enum {
    ROOT_ENTRIES = 0x0, ROOT_COUNT = 0x4, ROOT_PLAYERS = 0x1C, ROOT_MODES = 0x44 + 0x1818,
    MODE_FLAG_DROPPED = 0x84, MODE_FLAG_CARRIED = 0x80,
    PLAYER_STRIDE = 0x16E8, PLAYER_OPTIONS = 0x5D8, PLAYER_CAMERA = 0x5DC, PLAYER_HEALTH = 0x5E4,
    PLAYER_REACTION_FLAGS = 0x122C, PLAYER_BONUS_DURATION = 0x11DC, PLAYER_NEXT = 0x16E0,
    OPTIONS_CARRYING_FLAG = 0x8F, OPTIONS_TEAM = 0x92,
    PICKUP_FLAG_ID = 3031, PICKUP_REACTION_ID = 3032
};

extern int Pickup_ApplySpecialPickup(void *recipient, void *pickup);

unsigned char g_gamePlayerAndMenuState[0x2000] __attribute__((aligned(16)));
unsigned char g_frontendScreenStatus[0x2000] __attribute__((aligned(16)));
s32 g_pickupSavedMusicPlaybackEnabled;
unsigned char g_localPlayerProfiles[8][0x190];
unsigned char g_playerFirstBonusProfileCounters[8][0x190];
unsigned char g_playerSecondBonusProfileCounters[8][0x190];
unsigned char g_playerPickupProfileCounters[8][0x190];
unsigned char g_characterHealthBonuses[8][0x190];
unsigned char g_playerAmmoBonusProfileCounters[8][0x190];

#define TEXT_TABLE(name) unsigned int name[4]
TEXT_TABLE(g_pickupFlagCarriedText);
TEXT_TABLE(g_pickupReactionOneText);
TEXT_TABLE(g_pickupReactionTwoText);
TEXT_TABLE(g_pickupReactionFourText);
TEXT_TABLE(g_pickupReactionEightText);
TEXT_TABLE(g_pickupReactionSixteenText);
TEXT_TABLE(g_pickupReactionThirtyTwoText);
TEXT_TABLE(g_pickupReactionSixtyFourText);
TEXT_TABLE(g_pickupReactionOneTwentyEightText);
TEXT_TABLE(g_pickupReactionTwoFiftySixText);
TEXT_TABLE(g_pickupReactionFiveTwelveText);
TEXT_TABLE(g_pickupReactionOneThousandTwentyFourText);
TEXT_TABLE(g_pickupReactionTwoThousandFortyEightText);
TEXT_TABLE(g_pickupReactionFourThousandNinetySixText);
TEXT_TABLE(g_pickupReactionDefaultText);
TEXT_TABLE(g_pickupEffectClearedText);

static unsigned char players[2][PLAYER_STRIDE] __attribute__((aligned(16)));
static unsigned char options[2][0x100] __attribute__((aligned(16)));
static const void *guest_table[16];
static unsigned guest_table_count;
static const void *messages_to[8];
static int messages;
static char cameras[2];

static unsigned word_of(const void *host) {
    unsigned i;
    if (!host) return 0u;
    for (i = 0; i < guest_table_count; ++i)
        if (guest_table[i] == host) return 0x80010000u + (i << 2);
    assert(guest_table_count < sizeof guest_table / sizeof guest_table[0]);
    guest_table[guest_table_count] = host;
    return 0x80010000u + (guest_table_count++ << 2);
}
void *n64c_guest_pointer(unsigned int word) {
    unsigned idx;
    if (word < 0x80010000u || (word & 3u)) return NULL;
    idx = (word - 0x80010000u) >> 2;
    return idx < guest_table_count ? (void *)guest_table[idx] : NULL;
}
unsigned int n64c_guest_word(const void *host) { return word_of(host); }
void (*n64c_callback_resolve(unsigned int token))(void) { (void)token; return 0; }

void *Camera_PostScreenMessage(void *owner, void *camera, void *text) {
    (void)owner; (void)text;
    assert(messages < 8);
    messages_to[messages++] = camera;
    return 0;
}
void Gsky_StartFade(void *view, s32 a, s32 b, s32 c, s32 d, s32 e, s32 f, s32 g) {
    (void)view; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g;
}
s32 SoundElement_PlaySoundAtPosition(s16 sound, CVector3 position, s32 a, s32 b) {
    (void)sound; (void)position; (void)a; (void)b; return 0;
}
void SoundElement_PlayDialogGroup(s32 group) { (void)group; }
s32 SoundElement_GetMusicPlaybackEnabled(void) { return 0; }
void SoundElement_SetMusicPlaybackEnabled(s32 value) { (void)value; }
s32 XPlus_NextRandomInteger(void) { return 0; } /* reaction 1: every other player is slowed */
s32 Track_RequestTrackByKey(s32 key) { (void)key; return 0; }
void Player_IncrementLevelProgress(void *profile, int id) { (void)profile; (void)id; }

static void put32(void *base, unsigned offset, unsigned value) { memcpy((char *)base + offset, &value, sizeof value); }
static unsigned get32(const void *base, unsigned offset) { unsigned value; memcpy(&value, (const char *)base + offset, sizeof value); return value; }
static float get_float(const void *base, unsigned offset) { float value; memcpy(&value, (const char *)base + offset, sizeof value); return value; }

static void lay_out(void) {
    int i;
    memset(g_gamePlayerAndMenuState, 0, sizeof g_gamePlayerAndMenuState);
    memset(players, 0, sizeof players);
    memset(options, 0, sizeof options);
    messages = 0;
    for (i = 0; i < 2; ++i) {
        put32(players[i], PLAYER_HEALTH, 100);
        put32(players[i], PLAYER_OPTIONS, word_of(options[i]));
        put32(players[i], PLAYER_CAMERA, word_of(&cameras[i]));
        options[i][OPTIONS_TEAM] = (unsigned char)i;
    }
    put32(players[0], PLAYER_NEXT, word_of(players[1]));
    /* the root as guest code lays it out: the record array at +0, the count at +4, the active list head at +0x1C */
    put32(g_gamePlayerAndMenuState, ROOT_ENTRIES, word_of(players[0]));
    put32(g_gamePlayerAndMenuState, ROOT_COUNT, 2);
    put32(g_gamePlayerAndMenuState, ROOT_PLAYERS, word_of(players[0]));
    /* the 64 bit view of the same root must not read a word here as a host pointer */
    put32(g_gamePlayerAndMenuState, 0x20, 0x80692B7Cu);
    put32(g_gamePlayerAndMenuState, 0x24, 0x16DCu);
}

int main(void) {
    unsigned char pickup[16];
    unsigned char *modes = g_gamePlayerAndMenuState + ROOT_MODES;

    /* the flag pickup: carrying set, the other player told through the active list */
    lay_out();
    memset(pickup, 0, sizeof pickup);
    pickup[4] = PICKUP_FLAG_ID & 0xFF;
    pickup[5] = PICKUP_FLAG_ID >> 8;
    assert(Pickup_ApplySpecialPickup(players[0], pickup) == 1 && "the flag pickup is handled");
    assert(options[0][OPTIONS_CARRYING_FLAG] == 1 && "the taker carries the flag");
    assert(get32(modes, MODE_FLAG_CARRIED) == 1 && "the match mode records the flag as carried");
    assert(get32(modes, MODE_FLAG_DROPPED) == 0);
    assert(messages == 1 && "the other player on the active list is told");
    assert(messages_to[0] == &cameras[1] && "the message goes to the other player's view");

    /* the random reaction, reaction 1: every other player in the record array is slowed */
    lay_out();
    memset(pickup, 0, sizeof pickup);
    pickup[4] = PICKUP_REACTION_ID & 0xFF;
    pickup[5] = PICKUP_REACTION_ID >> 8;
    assert(Pickup_ApplySpecialPickup(players[0], pickup) == 1 && "the reaction pickup is handled");
    assert((get32(players[1], PLAYER_REACTION_FLAGS) & 0x2000u) != 0 && "the other player is slowed");
    assert(get_float(players[1], PLAYER_BONUS_DURATION) == 195.0f && "the other player gets the bonus time");
    assert((get32(players[0], PLAYER_REACTION_FLAGS) & 0x2000u) == 0 && "the taker is not slowed");

    puts("pickup special guest64: ok");
    return 0;
}
