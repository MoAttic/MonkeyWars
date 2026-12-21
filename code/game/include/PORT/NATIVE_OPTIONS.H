#ifndef PORT_NATIVE_OPTIONS_H
#define PORT_NATIVE_OPTIONS_H
/* Options pages the port builds in source instead of reading them
   from the menu archive. A page has a screen id above the archive's pages; the four places that index the archive
   by screen id ask here first (Node_AcquireArchiveEntry, Node_GetScreenData and Node_IsValidScreenIndex,
   Node_ReleaseReferencedBuffer, Level_GetScreenEventTable), and SmXlate_SwitchScreen asks which screen an id
   opens. Defined in code/ui/native_options.c. */
int NativeOptions_IsPage(int id);          /* 1 when id is one of the port's pages */
void NativeOptions_AcquirePage(int id);    /* counts a use; the first use builds the page's nodes */
void *NativeOptions_PageData(int id);      /* the page's root node, 0 while it is not acquired */
void NativeOptions_ReleasePage(int id);    /* drops a use; the last one frees the nodes */
void *NativeOptions_PageDispatcher(int id); /* the page's event dispatcher, as Level_GetScreenEventTable returns one */
int NativeOptions_Gateway(int id);         /* the screen a switch to id opens: a port page in place of a game page, else id */
void SmXlate_SwitchScreenLiteral(int screen); /* a switch to the game's own screen, never to a port page in its place */
void NativeOptions_Stop(const char *what); /* a state that must not happen: says what on stderr and stops */

/* A list widget tells its observer, once, each time the player moves it (left, right or a click): the entry it now
 * shows. A move the page makes itself (SmpButton_SelectListEntry) tells nobody. A page observes the lists it builds, and
 * the widget forgets its observer when it is destroyed. Defined in SMP_BUTTON.c. */
typedef void (*SmpButtonListMoved)(void *list, int index, void *context);
void SmpButton_ObserveList(void *list, SmpButtonListMoved moved, void *context);

enum {
    OPT_PAGE_ROOT = 20001,
    OPT_PAGE_VIDEO = 20002,
    OPT_PAGE_CONTROL = 20004,       /* Player Options: Select Players, Player Settings, Game Bindings, Input Devices */
    OPT_PAGE_GAME = 20005,
    OPT_PAGE_CONTROL_ASSIGN = 20022,   /* Setup inputs */
    OPT_PAGE_CONTROL_SETTINGS = 20023, /* Input Devices */
    OPT_PAGE_PLAYER_SETTINGS = 20031,  /* Player Settings: per-player Field of View and HUD Layout */
    OPT_PAGE_QUICKMATCH_PLAYERS = 20027, /* Quickmatch human player count menu */
    OPT_PAGE_SOUND = 20028,         /* Sound Options: the music and sound volume bars, and the way into the output page */
    OPT_PAGE_SOUND_OUTPUT = 20029,  /* Audio Output: device, speaker layout, spatial audio */
    OPT_PAGE_MULTIPLAYER = 20018,
    OPT_PAGE_TRIALS = 20020,
    OPT_PAGE_TRIAL_INPUT = 20021,
    MAIN_EXIT_ROW = 3201,
    MAIN_QUICK_ROW = 3202,
    MAIN_MENU_TITLE_TARGET = -2,    /* the Main Menu's whoosh target once Back asked for the Title */
    MAIN_MENU_QUIT_TARGET = -3,     /* the Main Menu's whoosh target once Quit Game was chosen */
    GAME_PAGE_SOUND = 6,
    GAME_PAGE_COMPACT_OPTIONS = 11,
    GAME_PAGE_TAB_OPTIONS = 22
};

/* The node ids of the archive screens below are the running cart's, from code/ui/native_options_carts.h: the
 * game names the screen and never an id. */
void NativeOptions_WrapGatewayRows(int page);
void NativeOptions_ApplyArchiveBackCaptions(void *root, int screen); /* every Back row of the screen */
void NativeOptions_ConfigureAcquiredScreen(int screen, void *data);  /* adjust archive screen flags for its parent */
void NativeOptions_CompactOptionsFrame(int choice, int *ready);
/* Widget flag the port sets on a gradient it draws across the whole target instead of inside the 4:3 menu frame: the dim
   backdrop of a pause screen. The screen that owns the gradient tags it; the cartridge never reads the flag. */
enum { WIDGET_FLAG_FULL_TARGET = 0x4000 };
/* Widget flag the port sets on the floating box of an Enhanced Menus page, the panel group of the Main Menu and of
   every native options page: the group draws a soft drop shadow on the backdrop around itself before its clip and its
   children (ui/panel_shadow.h) while Enhanced Menus are on. Panel layout sets it on every panel with a scanline
   pattern. The cartridge never sets or reads the bit, and the 1:1 build never includes this file. */
enum { WIDGET_FLAG_PANEL_SHADOW = 0x8000 };
/* Tags the gradient of the panel with the given id on a screen as that screen's full target backdrop. */
void NativeOptions_TagFullTargetBackdrop(void *screen, int panel_id);
/* Where a root must sit so a panel, at its place in the root, is centred on the menu surface: extent less size, halved,
 * less the position. */
int options_centre_offset(int extent, int size, int position);
/* Centres the pause screen's panel (the child of the screen with this id) on the menu surface by moving the root, so the
 * pause menu is centred at every player count. Returns 0 and moves nothing when the screen or panel is missing or empty. */
int NativeOptions_CentrePauseRoot(void *screen, int panel_id);
void NativeOptions_TabOptionsFrame(int choice); /* hide the TAB pause rows under an Options page, -1 shows them */
/* Metallic console (Screen 22) submenu transition: slide leftTab/rightTab out before switching to a full-screen
 * Options page (Video, Sound, Control, Game) and slide them back in on return while restoring the exited row focus. */
int NativeOptions_IsTabSubmenuTransition(int choice);
void NativeOptions_NoteTabSubmenuFocus(int row_id);
int NativeOptions_TabSubmenuReturnFocus(int fallback_id);
int NativeOptions_BeginTabSubmenuTransition(int choice, int has_tabs);
int NativeOptions_StepTabSubmenuTransition(int *out_target);
int NativeOptions_TakeTabSubmenuReturn(int has_tabs);
int NativeOptions_TabSubmenuTransitionActive(void);
void NativeOptions_ResetTabSubmenuTransition(void);
int NativeOptions_GatewayChoice(int page, int row, int *choice);
static inline int NativeOptions_IsPauseOptionsChoice(int choice)
{
    return choice == OPT_PAGE_ROOT || choice == OPT_PAGE_VIDEO || choice == OPT_PAGE_SOUND || choice == OPT_PAGE_GAME;
}
void NativeOptions_ConfigureMainRows(void *root, int panel, int pattern, int trials, int arcade, int stats,
                                     int options);
void NativeOptions_QuitGame(void);
/* The Rumble Pak notice (Screen 25): a declarative screen the host draws in every flow that opens Screen 25 (Quickmatch,
 * Trials and Multiplayer), over whatever setup scene lies under it. Layout reads the cartridge's lines, takes them out of
 * the guest's draw, raises the host scene and starts its open on the cartridge's fade curve. Step runs one menu tick of
 * that open and is a no-op when no notice is up. On confirm, Screen 25 stays visible and whooshes away directly via the
 * canonical menu image transition without closing the panel first. Release takes the host scene down when Screen 25's
 * archive buffer is released. */
/* The pointer over a host drawn confirmation (an APPLY CHANGES? or reset question): x and y are fractions of the menu page
 * and action is the menu pointer's action. Returns 1 when a confirmation scene took the event, 0 when none is up. */
int NativeOptions_HostPointer(float x, float y, int action);
/* The menu whoosh (the sweep of image 103) is drawn this tick: a declarative scene lies over the game's list, so it waits. */
void NativeOptions_NoteWhoosh(void);
void NativeOptions_LayoutRumbleNotice(void *screen);
void NativeOptions_StepRumbleNotice(void);
void NativeOptions_ReleaseRumbleNotice(void);
int Frontend_RequestMainMenuBack(void);     /* Escape, B or Back on the Main Menu: whoosh out, then Title fade in */
int Frontend_RequestMainMenuQuit(void);     /* Quit Game on the Main Menu: whoosh out, then close the game */
int Frontend_MainMenuWhooshActive(void);    /* 1 while a Main Menu whoosh (Quit Game or Back to Title) is active */
int Frontend_UpdateMainMenuWhoosh(void);    /* frame step: runs Quit or Title fade in once the whoosh completes */
int Frontend_DrawMainMenuWhoosh(void);      /* draw step: sweeps image 103 across Main Menu during whoosh */
void Frontend_ResetMainMenuWhoosh(void);    /* clears Main Menu whoosh state on screen create and destroy */
int Frontend_BeginMainMenuTitleFade(void);  /* mode 20 to Title (mode 8) with standard phase 1 fade in */
void NativeOptions_OpenMultiplayer(void);
void NativeOptions_OpenTrials(void);
/* One Quickmatch match, drawn fresh on every start by code/sys/n64/quick_match.c. The game side only reads it. */
enum {
    NATIVE_QUICK_WEAPON_BYTES = 10,
    NATIVE_QUICK_COMBATANTS = 4,
    NATIVE_QUICK_CHARACTER_ROSTER = 17,
    NATIVE_QUICK_RULE_CAPACITY = 24,
    NATIVE_QUICK_INTRO_LINE_CAPACITY = 40
};
typedef struct NativeQuickMatchSetup {
    int kind;       /* the match type as g_currentResultMode.kind: 1 frag tag, 2 individual deathmatch */
    int arena;      /* the one based entry of that type's arena list */
    int minutes;    /* the time limit in minutes, 0 for none */
    int frag_limit; /* frags that win an individual match, 0 for none */
    int tag_limit;  /* tags that win a frag tag match, 0 for none */
    int bots;       /* 4 minus human players, 0 to 3 */
    int skill;      /* the bot rank, 0 easiest to 4 hardest */
    int characters[NATIVE_QUICK_COMBATANTS]; /* deduplicated character ids from all 17: slot 0 human, 1..3 bots */
    unsigned char weapons[NATIVE_QUICK_WEAPON_BYTES]; /* the multiplayer weapon switches, all on */
    char rule[NATIVE_QUICK_RULE_CAPACITY]; /* the win condition as the log names it */
} NativeQuickMatchSetup;
/* Draws a setup. arena_count(kind) is the number of entries in the kind's arena list. Returns 0 when it is refused. */
int NativeQuickMatch_Roll(NativeQuickMatchSetup *setup, int (*arena_count)(int kind));
/* Registers the reader of the character data the draw weighs: nonzero for a character whose weapon slots hold melee
 * weapons alone. A melee only character is drawn less often. */
void NativeQuickMatch_SetCharacterData(int (*melee_only)(int character));
/* Records how many humans play the running Quickmatch match, so Shuffle Match keeps them. */
void NativeQuickMatch_NoteHumans(int humans);
/* Next Match on the pause menu: draws a whole new setup (map, mode, characters, bots and loadouts) that differs from the running
 * Quickmatch match in its map or mode and in its characters, keeps the human count it was told, and gives the other
 * seats to bots. Returns 1 with the setup and the human count, 0 when no Quickmatch match runs. */
int NativeQuickMatch_Shuffle(NativeQuickMatchSetup *setup, int (*arena_count)(int kind), int *humans);
/* The results screen's NEXT GAME countdown: it starts at 15 and reaches 0 after 15 whole seconds read from the clock
 * (a function of milliseconds, the host's monotonic clock when NULL). Each step writes the row's label, "NEXT GAME (15)"
 * down to "NEXT GAME (0)", and reports NATIVE_QUICK_COUNTDOWN_LAUNCH once, at 0, for the caller to start the next match. */
enum {
    NATIVE_QUICK_NEXT_GAME_SECONDS = 15,
    NATIVE_QUICK_NEXT_GAME_LABEL_CAPACITY = 24,
    NATIVE_QUICK_COUNTDOWN_IDLE = 0,
    NATIVE_QUICK_COUNTDOWN_RUNNING = 1,
    NATIVE_QUICK_COUNTDOWN_LAUNCH = 2
};
void NativeQuickMatch_SetClock(long long (*now_ms)(void));
void NativeQuickMatch_StartNextGameCountdown(void);
void NativeQuickMatch_StopNextGameCountdown(void);
int NativeQuickMatch_NextGameStep(char *label, int capacity);
/* Starts the next Quickmatch match, as the Quickmatch row does. */
void Frontend_StartNextQuickmatch(void);
/* Next Match on the pause menu: starts a reshuffled Quickmatch match with the same human count. Returns 1 when it
 * started. */
int Frontend_ShuffleQuickmatch(void);
/* Nonzero while the running match was started by Quickmatch. */
int Menu_IsQuickmatchMatch(void);
/* The Quickmatch results screen: Save leaves, Continue reads Next Match, and the two rows sit centered with even spacing. */
void NativeOptions_LayoutQuickmatchResults(void *root, int next_id, int save_id, int quit_id);
/* Writes the player's drawn model to the game log, with the rest of the setup. */
void NativeQuickMatch_LogPlayer(int character, int variant, const NativeQuickMatchSetup *setup);
/* Clears the active Quickmatch intro overlay state when starting a non-Quickmatch match. */
void NativeQuickMatch_ClearIntroOverlay(void);
/* Starts the Quickmatch match of a setup for 1 to 4 humans (FRONTEND_INITPLAYMODEMENU.c). level is the level id to play, or
 * -1 for the setup's arena entry of its type's list. */
void Frontend_StartQuickmatchSetup(int humans, NativeQuickMatchSetup *setup, int level);
/* Formats the three intro lines (mode name, short description, frag/tag/time limit) for the active Quickmatch match.
 * Returns 1 when a Quickmatch match is active and all three lines were written, 0 otherwise. */
int NativeQuickMatch_FormatIntroOverlay(char *mode_line, char *desc_line, char *limit_line, int capacity);
/* The Quickmatch exit case. Every match exit that would open the multiplayer screen select (screen 20) passes that id
 * through here. A match Quickmatch started returns screen 3 (the main menu) once and clears the Quickmatch origin, so
 * the next match starts clean. Any other screen, or a normal multiplayer match, returns the id it was given. */
int Menu_ResolveMatchExitScreen(int screen);
int NativeOptions_GetBloodColor(void);
void NativeOptions_SetBloodColor(int value);
int NativeOptions_FragTagBug(void);
/* 1 keeps the N64 run in place during the arena intro flyover, 0 (the default) has the players stand idle. */
int NativeOptions_FlyoverRun(void);
int NativeOptions_GetTwoPlayerLayout(void);
void NativeOptions_SetTwoPlayerLayout(int value);
int NativeOptions_GameMode(void);
int NativeOptions_PointerClick(int owner, int row, float across);
/* A page that tells the cells of a row apart sees the pointer first (row -1: over no row). Nonzero: it took the
 * action, and the menu only moves the focus to the row. */
int NativeOptions_PointerCell(int owner, int row, float across, int action);
int NativeOptions_PointerValueRow(int owner, int row);
/* A slider bar under a held left button. across is a fraction of the row's width and may lie outside 0..1. A press
 * (press nonzero) takes the bar only when it lands on the bar: nonzero when the row is a slider that took it, and the
 * bar is already at that value. A drag (press zero) sets the bar clamped to its ends and returns nonzero for a slider. */
int NativeOptions_PointerSliderRow(int owner, int row); /* nonzero: the row shows a slider bar now */
int NativeOptions_PointerSlide(int owner, int row, float across, int press);
int NativeOptions_PointerFocusLocked(int owner);
int NativeOptions_IsBotSeated(int slot);
/* Active player's character portrait image id and up to max_weapons equipped weapon icon image ids for the
 * Pause Options upper-left console loadout split. Writes *portrait_out >= 0 when available (else -1) and
 * returns the number of weapon icons written (0..max_weapons). */
int NativeOptions_GetPauseLoadout(int *portrait_out, int *weapons_out, int max_weapons);
/* The active player's character for the live 3D model in the pause console's upper-left bay, or -1 when the character has
 * no portrait record. *row_out (may be NULL) receives its g_characterPortraitRecords row, or -1. */
int NativeOptions_GetPauseCharacter(int *row_out);
/* The part of the Pause Tabbed Options upper bay the character model fills, left of the weapon icon column, on a frame of
 * frame_w by frame_h pixels: its rectangle as fractions of the page it was laid out in (its own units, whatever they are),
 * projected onto the frame (left, top, right, bottom, right and bottom exclusive). Returns 1 with a non empty rectangle, 0 when the page has not placed its bay yet or a size is not
 * positive. NativeOptions_ResetPauseBay forgets the bay when the page closes. */
int NativeOptions_PauseBayRect(int frame_w, int frame_h, int out[4]);
void NativeOptions_ResetPauseBay(void);

/* Page 23 uses the parent to choose between editing live bots and editing a match setup. */
static inline int NativeOptions_IsTabBotParent(int owner) {
    return owner == GAME_PAGE_TAB_OPTIONS || owner == OPT_PAGE_GAME;
}

/* Defined in NODE_ACQUIREARCHIVEENTRY.CPP for the port's pages: a private copy of archive entry index, read fresh
   from the file and rebased, that no screen shares. The caller frees it with Cache_FreeMemory. */
void *Node_ReadArchiveEntryCopy(int index);

/* Control Options routing: the pause menu's choice 12 and the player the bindings page edits. */
int NativeControlOptions_Gateway(int id);
int NativeControlOptions_SelectedPlayer(void);
void NativeControlOptions_SetSelectedPlayer(int player);

/* Cheats menu (screen 28): attach ENABLE ALL CHEATS and ENABLE ALL UNLOCKS rows, sync live, and detach on close. The
 * update is given the screen's transition widget: a screen made again under an APPLY CHANGES? answer closes with it. */
void NativeOptions_AttachCheatsRows(void *window);
void NativeOptions_UpdateCheatsRows(void *fade);
void NativeOptions_DetachCheatsRows(void);
/* The Cheats screen's Back fade has ended. Nonzero holds the screen while APPLY CHANGES? is asked and answered, as on
 * every Options page. fade is the screen's transition widget, opened again when the question is put away with B. */
int NativeOptions_HoldCheatsLeave(void *fade);

/* The game's music (0) and sound effects (1) volume, a byte from 0 to 255 in the saved game settings. The setter is
 * live: it plays the effect click and starts or stops the music as the cartridge's own volume screen does. */
int NativeOptions_GetVolume(int which);
void NativeOptions_SetVolume(int which, int value);
/* Puts a saved volume byte back as a start or a Controller Pak load leaves it: the byte alone, no click and no music. */
void NativeOptions_RestoreVolume(int which, int value);
/* The settings of the game's own options record the player chose (Music and Sound volume, Blood Color, 2 Player Layout),
 * as the host archived them, put back into the game: after a Controller Pak session load replaced the record, so the
 * player's choices stand. A setting never chosen keeps the cartridge's value. The Boot form does it once a run, on the
 * first game frame (SetN64_UpdateGameMode), and nothing on later calls. Defined in code/ui/native_options_game.c. */
void NativeOptions_RestoreGameSettings(void);
void NativeOptions_BootGameSettings(void);

/* The volume screen of a match (13): attach centered inverse-shade percent labels inside its two volume bars. */
void NativeOptions_AttachSoundPercentLabels(int screen_id);
void NativeOptions_UpdateSoundPercentLabels(const int *values, int count);
void NativeOptions_DetachSoundPercentLabels(void);

/* Pause Menu (screen 1): take Skip Map out and lay the other rows out in menu order in Enhanced mode. */
void NativeOptions_RemovePauseSkipMap(void *root);
/* Pause Menu (screen 1): in a Quickmatch match the Skip Map row reads NEXT MATCH, fitted inside its row. Any other
 * match keeps the row's own string, so standard Arcade shows SKIP MAP. */
void NativeOptions_LabelPauseSkipMap(void *root, int quickmatch);
/* The Quickmatch results screen's Next row takes the countdown's label (NEXT GAME (15) to NEXT GAME (0)) fitted inside
 * its row. The release drops the row when the screen goes. */
void NativeOptions_SetQuickmatchResultsLabel(const char *text);
void NativeOptions_ReleaseQuickmatchResults(void);

#if defined(N64C_DECOMP_NATIVE_H)
#define NativeOptions_Gateway NativeControlOptions_Gateway
#endif

/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("GUEST_CHECKS/INCLUDE_PORT_NATIVE_OPTIONS_H.H")
#include "GUEST_CHECKS/INCLUDE_PORT_NATIVE_OPTIONS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
