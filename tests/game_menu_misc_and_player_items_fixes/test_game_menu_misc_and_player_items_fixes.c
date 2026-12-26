/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The player item and profile state menu handlers: scores stay inside their four characters, and an
 * absent or out of range player, controller port or character writes nothing outside its tables.
 * Each case runs in its own process, so a crash in one is reported and the others still run. A case
 * name as the argument runs that case alone, in this process. */
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "COMMON/ACTORRECAT260.H"
#include "COMMON/CONTROLLER_MENU_OPERATIONS.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/MENURECAT20V1.H"
#include "COMMON/MENU_ITEM_METRICS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "audio/s_events.h"
#include "motech/status.h"
#include "test_check.h"

extern s32 Player_FormatPlayerResultScore(LayeredText *field, struct MenuRules *holder);
extern s32 Player_FormatPlayerResultHalfword(LayeredText *field, struct MenuRules *holder);
extern s32 Player_FormatPlayerRewardScore(LayeredText *field, MenuBuildState *holder);
extern s32 Player_OpenPlayerDialog(void *unused, MenuBuildState *holder);
extern s32 Player_UpdatePlayerRespawnDelay(MenuBuildState *menu, MessageList *unused);
extern s32 Player_RespawnItemPlayer(MenuBuildEntry *unused, MenuBuildState *menu,
                                    MessageList *unusedList);
extern s32 CMenuProfile_OpenTimedPlayerDialog(void *unused, MenuBuildState *menu);
extern s32 CMenuProfile_ToggleProfileMode(void *item, MenuBuildState *menu);
extern s32 CMenuProfile_UpdateProfileModeLabel(MenuBuildEntry *label, MenuBuildState *menu);
extern void CMenuProfile_EnableOwnerControllerPak(MenuBuildState *menu);
extern void CMenuProfile_EnableControllerPakAndClearState(MenuBuildState *menu);
extern s32 CMenuProfile_UpdatePlayerAnimationChoice(void *widget, MenuBuildState *menu,
                                                    void *context);
extern s32 g_pakPlayerMessagePending;
extern s32 g_screenImageResourcesEnabled;
extern void Player_DrawPulsingMenuSprite(MenuBuildEntry *sprite, CItemInfo *caption,
                                         CItemInfo *unused, MenuBuildState *style);

enum { PLAYERS = COM_SEAT_MAX, CHARACTERS = 19, ENTRIES = 16, DEATH_ENTRIES = 3, SHOWN = 0x01800000 };

/** One past the players of every seat, so that a pointer to it is a real address with an index out of
 * range. */
static SharedPlayer s_players[PLAYERS + 1];
static Shared_PlayerSettingsRecord s_record;
static ControllerProfile s_input;

/** The sound of each character. The game holds no definition of this table. */
Clip g_profilePlayerAnimationChoices[CHARACTERS];

/* The menu resources and labels of the profile pages, which the game holds no definition of either.
 */
s32 g_profilePrimaryMenuResource, g_profileSecondaryMenuResource, g_pakProfileActionDialogResource;
char g_profileModeZeroLabel, g_profileModeOneLabel, g_characterPreviewMenuRomResource[1];

static int s_enabled, s_enabled_port, s_probed, s_probed_port, s_placed, s_dialogs, s_started,
    s_started_character;

void Control_EnableControllerPak(int port) {
    s_enabled++;
    s_enabled_port = port;
}

void Note_ProbeStatus(s32 port) {
    s_probed++;
    s_probed_port = port;
}

void Player_PlacePlayerForRound(SharedPlayer *player) {
    Test_Check(player != NULL, "only a player is placed");
    s_placed++;
}

s32 Playerai_IsPlayerInactive(void *player) {
    (void)player;
    return 1;
}

void *Menu_OpenDialog(void *owner, MenuBuildDefinition *list, intptr_t player, intptr_t controller,
                      intptr_t d) {
    (void)owner, (void)list, (void)player, (void)controller, (void)d;
    s_dialogs++;
    return NULL;
}

unsigned int Control_IsAButtonPressed(struct ControllerProfile *profile) {
    return profile->pressedButtons != 0;
}

int Menu_StepValue(MenuBuildState *menu, s32 value, s32 step, s32 minimum, s32 maximum, s32 wrap) {
    (void)menu, (void)step, (void)minimum, (void)maximum, (void)wrap;
    return value;
}

void Player_StartPlayerAnimation(SharedPlayer *player, s32 character) {
    s_started++;
    s_started_character = character;
    player->slot = character;
}

void Menu_SelectPreviewModel(void *widget, s32 kind, s32 character) {
    (void)widget, (void)kind, (void)character;
}

void Menu_AllocateMenu(void *owner, void *params, void *list) {
    (void)owner, (void)params, (void)list;
}

int S_EventPlay(uint32_t cue, const S_EventSource *source, uint32_t *voice) {
    (void)cue, (void)source, (void)voice;
    return MOTECH_OK;
}

static GameplayCamera s_camera;
static s32 s_alpha;

void *Menu_GetListContext(s8 *list) {
    (void)list;
    return &s_camera;
}

void OnScreen_SetupTextRendering(void) {}

void OnScreen_LoadTextTileModeOne(void) {}

void OnScreen_LoadTextTileModeTwo(void) {}

void OnScreen_SetTextColors(int red, int green, int blue, int shadowRed, int shadowGreen,
                            int shadowBlue) {
    (void)red, (void)green, (void)blue, (void)shadowRed, (void)shadowGreen, (void)shadowBlue;
}

void OnScreen_SetTextScale(float scaleX, float scaleY) {
    (void)scaleX, (void)scaleY;
}

void Onscrn_DrawText(void *text, s32 x, s32 y, s32 alpha, s32 centred, s32 shadow, f32 scaleX,
                     f32 scaleY) {
    (void)text, (void)x, (void)y, (void)centred, (void)shadow, (void)scaleX, (void)scaleY;
    s_alpha = alpha;
}

/** Puts the eight players in the menu pool and gives the first one a record and a pad. */
static void seat_players(void) {
    g_gameSession.menu[0].m_Players = s_players;
    s_players[0].record = &s_record;
    s_players[0].controller = &s_input;
}

typedef enum { RESULT_SCORE, HALFWORD, REWARD, FORMATTERS } Formatter;

/** A text line between two guards, and the field that points at it. */
typedef struct {
    char bytes[32];
    char *text;
    MenuBuildEntry entry;
} Line;

/** Formats the score of one player into a line and checks that nothing around the line changed. */
static void format_line(Formatter formatter, const char *text, SharedPlayer *player,
                        const char *expected) {
    enum { AT = 8 };
    Line line;
    char wanted[sizeof line.bytes];

    memset(&line, 0, sizeof line);
    memset(line.bytes, '#', sizeof line.bytes);
    memcpy(line.bytes + AT, text, strlen(text) + 1);
    memcpy(wanted, line.bytes, sizeof wanted);
    memcpy(wanted + AT, expected, strlen(expected) + 1);
    line.text = line.bytes + AT;
    line.entry.resource = (intptr_t)&line.text;
    if (formatter == REWARD) {
        MenuBuildState holder = {.selectionPlayer = player};
        Player_FormatPlayerRewardScore((LayeredText *)&line.entry, &holder);
    } else {
        struct MenuRules holder = {0};
        holder.player = player;
        if (formatter == RESULT_SCORE) {
            Player_FormatPlayerResultScore((LayeredText *)&line.entry, &holder);
        } else {
            Player_FormatPlayerResultHalfword((LayeredText *)&line.entry, &holder);
        }
    }
    Test_Check(memcmp(line.bytes, wanted, sizeof wanted) == 0, expected);
}

/** Sets the three scores the formatters read for the first player. */
static void set_scores(int value) {
    g_gameSettings.playerSettings[0].resultScore = (s16)value;
    g_gameSettings.playerSettings[0].unknown02 = (s16)value;
    g_gameSettings.playerSettings[0].score = (s16)value;
}

static void case_scores_in_range(void) {
    seat_players();
    for (Formatter f = 0; f < FORMATTERS; f++) {
        set_scores(0);
        format_line(f, "KILLS 0000", &s_players[0], "KILLS 0000");
        set_scores(9999);
        format_line(f, "KILLS 0000", &s_players[0], "KILLS 9999");
        set_scores(-999);
        format_line(f, "0000", &s_players[0], "-999");
    }
}

static void case_scores_too_wide(void) {
    seat_players();
    for (Formatter f = 0; f < FORMATTERS; f++) {
        set_scores(32767);
        format_line(f, "KILLS 0000", &s_players[0], "KILLS 9999");
        set_scores(-32768);
        format_line(f, "KILLS 0000", &s_players[0], "KILLS -999");
    }
}

static void case_short_line(void) {
    seat_players();
    set_scores(7);
    for (Formatter f = 0; f < FORMATTERS; f++) {
        format_line(f, "000", &s_players[0], "000");
        format_line(f, "", &s_players[0], "");
    }
}

static void case_format_without_player(void) {
    seat_players();
    set_scores(7);
    for (Formatter f = 0; f < FORMATTERS; f++) {
        format_line(f, "0000", NULL, "0000");
    }
}

static void case_format_player_out_of_range(void) {
    seat_players();
    for (Formatter f = 0; f < FORMATTERS; f++) {
        format_line(f, "1234", &s_players[PLAYERS], "1234");
    }
}

/** A menu of the death dialog's three entries, in room for sixteen. */
typedef struct {
    MenuBuildState menu;
    MenuBuildEntry entries[ENTRIES];
} Menu;

static void open_menu(Menu *menu, int count, SharedPlayer *player) {
    memset(menu, 0, sizeof *menu);
    menu->menu.entries = menu->entries;
    menu->menu.count = count;
    menu->menu.selectionPlayer = player;
}

typedef void PakSetup(MenuBuildState *);

static void case_pak_menu_flags(void) {
    PakSetup *setups[] = {Player_ConfigureAndProbeControllerPak, Player_ConfigureControllerPakMenu};
    Menu menu;

    seat_players();
    for (int i = 0; i < 2; i++) {
        open_menu(&menu, ENTRIES, &s_players[3]);
        g_gameSettings.counters.m_bFragTagOn = 1;
        setups[i](&menu.menu);
        Test_Check(menu.entries[14].flags == SHOWN && menu.entries[15].flags == SHOWN,
                   "the pak entries are set");
        Test_Check(menu.entries[7].flags == 0x01000000u, "frag tag sets its entry");
        Test_Check(s_enabled_port == 3, "the pak of the player's port is enabled");
    }
    Test_Check(s_probed == 1 && s_probed_port == 3, "one setup probes the port");
    open_menu(&menu, ENTRIES, NULL);
    Player_ConfigureControllerPakMenu(&menu.menu);
    Test_Check(s_enabled_port == 0, "no player means the first port");
}

static void case_pak_short_menu(void) {
    PakSetup *setups[] = {Player_ConfigureAndProbeControllerPak, Player_ConfigureControllerPakMenu};
    Menu menu;

    seat_players();
    for (int i = 0; i < 2; i++) {
        for (int frag = 0; frag < 2; frag++) {
            open_menu(&menu, DEATH_ENTRIES, &s_players[0]);
            for (int e = DEATH_ENTRIES; e < ENTRIES; e++) {
                menu.entries[e].flags = 0x5A5A5A5Au;
            }
            g_gameSettings.counters.m_bFragTagOn = frag;
            setups[i](&menu.menu);
            for (int e = DEATH_ENTRIES; e < ENTRIES; e++) {
                Test_Check(menu.entries[e].flags == 0x5A5A5A5Au,
                           "nothing past the menu's entries is written");
            }
        }
    }
}

static void case_pak_player_without_port(void) {
    PakSetup *setups[] = {Player_ConfigureAndProbeControllerPak, Player_ConfigureControllerPakMenu};
    Menu menu;

    seat_players();
    for (int i = 0; i < 2; i++) {
        open_menu(&menu, ENTRIES, &s_players[4]);
        setups[i](&menu.menu);
        open_menu(&menu, ENTRIES, &s_players[PLAYERS]);
        setups[i](&menu.menu);
    }
    Test_Check(s_enabled == 0 && s_probed == 0,
               "a player with no pad port enables and probes nothing");
}

static void case_owner_pak(void) {
    MenuBuildState menu = {.input = &s_input};

    s_input.port = 2;
    g_pakPlayerMessagePending = 1;
    CMenuProfile_EnableOwnerControllerPak(&menu);
    CMenuProfile_EnableControllerPakAndClearState(&menu);
    Test_Check(s_enabled == 2 && s_enabled_port == 2 && g_pakPlayerMessagePending == 0,
               "the owner's port is enabled");
}

static void case_owner_pak_bad_port(void) {
    MenuBuildState menu = {.input = &s_input};
    MenuBuildState none = {0};

    s_input.port = -1;
    CMenuProfile_EnableOwnerControllerPak(&menu);
    s_input.port = 4;
    CMenuProfile_EnableControllerPakAndClearState(&menu);
    g_pakPlayerMessagePending = 1;
    CMenuProfile_EnableOwnerControllerPak(&none);
    CMenuProfile_EnableControllerPakAndClearState(&none);
    Test_Check(s_enabled == 0, "a port outside the four enables nothing");
    Test_Check(g_pakPlayerMessagePending == 0, "the pending message is still cleared");
}

static void case_respawn(void) {
    MenuBuildState menu = {.selectionPlayer = &s_players[0]};

    seat_players();
    Menu setup;
    open_menu(&setup, DEATH_ENTRIES, &s_players[0]);
    Player_ConfigurePlayerMenuFlags(&setup.menu, NULL);
    Test_Check(setup.entries[2].flags == SHOWN && s_players[0].roundResetWordA == 1,
               "the prompt entry is set and the player marked");
    open_menu(&setup, DEATH_ENTRIES, NULL);
    Player_ConfigurePlayerMenuFlags(&setup.menu, NULL);
    Test_Check(setup.entries[2].flags == SHOWN, "no player still shows the prompt");
    s_players[0].computerControlled = 0;
    s_players[0].lapTimer = 74;
    Test_Check(Player_UpdatePlayerRespawnDelay(&menu, NULL) == 0 && s_placed == 0,
               "the player waits");
    Test_Check(Player_UpdatePlayerRespawnDelay(&menu, NULL) == 1 && s_placed == 1,
               "the 76th idle tick places them");
    Test_Check(Player_RespawnItemPlayer(NULL, &menu, NULL) == 1 && s_placed == 2,
               "the prompt places them");
}

static void case_respawn_without_player(void) {
    MenuBuildState menu = {.state = 2, .input = &s_input};

    Test_Check(Player_UpdatePlayerRespawnDelay(&menu, NULL) == 0,
               "no player leaves the dialog open");
    Test_Check(Player_RespawnItemPlayer(NULL, &menu, NULL) == 1 && s_placed == 0,
               "no player is placed");
}

/** The pulse wraps in its 512 steps at any number of draws, and the alpha stays drawable. */
static void case_pulse(void) {
    MenuBuildState owner = {0};
    MenuBuildState style = {.openA = 1.0f, .openB = 1.0f};
    MenuBuildEntry entry = {.selection = -1, .menu = &owner};
    CItemInfo caption = {0};

    g_screenImageResourcesEnabled = 0;
    for (int draw = 0; draw < 984; draw++) {
        Player_DrawPulsingMenuSprite(&entry, &caption, NULL, &style);
        Test_Check(entry.selection >= 0 && entry.selection < 512, "the pulse wraps");
        Test_Check(s_alpha >= 85 && s_alpha <= 255, "the prompt never disappears");
    }
    style.openA = -1.0f;
    Player_DrawPulsingMenuSprite(&entry, &caption, NULL, &style);
    Test_Check(s_alpha == 85, "a negative opening draws the faintest prompt");
}

static void case_dialogs(void) {
    MenuBuildState menu = {.selectionPlayer = &s_players[0], .input = &s_input};

    seat_players();
    Test_Check(Player_OpenPlayerDialog(NULL, &menu) == 1 && s_dialogs == 1,
               "the player dialog opens");
    Test_Check(CMenuProfile_OpenTimedPlayerDialog(NULL, &menu) == 1 && s_dialogs == 2,
               "the timed dialog opens");
}

static void case_dialog_without_player(void) {
    MenuBuildState menu = {0};

    seat_players();
    Test_Check(Player_OpenPlayerDialog(NULL, &menu) == 1 && s_dialogs == 0,
               "no player opens no dialog");
}

static void case_profile_mode_without_player(void) {
    MenuBuildState menu = {0};
    MenuBuildEntry label = {.resource = 5};

    Test_Check(CMenuProfile_ToggleProfileMode(NULL, &menu) == 0, "no player toggles nothing");
    Test_Check(CMenuProfile_UpdateProfileModeLabel(&label, &menu) == 0 && label.resource == 5,
               "the label stays");
}

/** Runs the character choice once with the record's character, stepping or confirming. */
static void choose(int character, int confirm) {
    MenuBuildState menu = {.selectionPlayer = &s_players[0], .input = &s_input};

    seat_players();
    s_record.character = (s8)character;
    s_input.pressedButtons = (u32)confirm;
    Test_Check(CMenuProfile_UpdatePlayerAnimationChoice(NULL, &menu, NULL) == confirm,
               "the choice answers the pad");
}

static void case_character_in_range(void) {
    for (int confirm = 0; confirm < 2; confirm++) {
        choose(0, confirm);
        Test_Check(s_started_character == 0, "the first character is shown");
        choose(CHARACTERS - 1, confirm);
        Test_Check(s_started_character == CHARACTERS - 1, "the last character is shown");
    }
}

static void case_character_out_of_range(void) {
    static const int bad[] = {-128, -1, CHARACTERS, 127};

    for (int confirm = 0; confirm < 2; confirm++) {
        for (int i = 0; i < 4; i++) {
            choose(bad[i], confirm);
            Test_Check(s_started_character == 0 && s_record.character == 0,
                       "an unknown character becomes the first");
        }
    }
}

typedef struct {
    const char *name;
    void (*run)(void);
} Case;

#define CASE(name) {#name, case_##name}

static const Case CASES[] = {
    CASE(scores_in_range),
    CASE(scores_too_wide),
    CASE(short_line),
    CASE(format_without_player),
    CASE(format_player_out_of_range),
    CASE(pak_menu_flags),
    CASE(pak_short_menu),
    CASE(pak_player_without_port),
    CASE(owner_pak),
    CASE(owner_pak_bad_port),
    CASE(respawn),
    CASE(respawn_without_player),
    CASE(pulse),
    CASE(dialogs),
    CASE(dialog_without_player),
    CASE(profile_mode_without_player),
    CASE(character_in_range),
    CASE(character_out_of_range),
};

int main(int argc, char **argv) {
    int failed = 0;

    for (size_t i = 0; i < sizeof CASES / sizeof CASES[0]; i++) {
        if (argc > 1) {
            if (strcmp(argv[1], CASES[i].name) == 0) {
                CASES[i].run();
                return EXIT_SUCCESS;
            }
            continue;
        }
        const pid_t child = fork();
        Test_Check(child >= 0, "fork");
        if (child == 0) {
            CASES[i].run();
            _exit(EXIT_SUCCESS);
        }
        int status = 0;
        Test_Check(waitpid(child, &status, 0) == child, "waitpid");
        if (!WIFEXITED(status) || WEXITSTATUS(status) != EXIT_SUCCESS) {
            (void)fprintf(stderr, "FAILED CASE: %s\n", CASES[i].name);
            failed++;
        }
    }
    return failed == 0 && argc == 1 ? EXIT_SUCCESS : EXIT_FAILURE;
}
