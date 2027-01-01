#include "PORT/GAME_AUDIO.H"
#include "PORT/MATCH_ROLES.H"
#include "PORT/MATCH_SCORE.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "PORT/HUMAN_SEAT.H"
#include "PORT/TRIAL_PARTNER.H"
#include <stddef.h>
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "PORT/GAMEMODE_BRIDGE.H"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/RUNNER_MATCH.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/OBJRECV5.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/GAMEPLAY_ROUND_RULES.H"
#include "COMMON/LOADOUT.H"
#include "TYPES.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"
#include "COMMON/RENDERCOUNTERS.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/SHARED_MENUREPLY.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "COMMON/SELF.H"
#include "COMMON/VIEWFLAGS.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "RENDER/PLAYER_SPAWN_PLACEMENT.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/WORLD.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "WEAPONS/WEAPONAI_DRAWREDMARKERQUAD.H"
#include "RENDER/WEAPON_INITIALIZECHARGEANDSTARTUPCUES_DATA.H"
#include "COMMON/GAME_SESSION.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "RENDER/GETPACKSECTION.H"
#include "COMMON/TRIPLE.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "ONSCRN/HUD_DRAW.H"
#include "PORT/HUD_ANCHOR.H"
#include "PORT/HUD_VIEW.H"
#include "PORT/MATE_ARROW.H"
#include "ui/screens/pause_ids.h"
#include "ui/ui_screen.h"
#include "AI/PLAYERAI/PLAYER_UPDATEFRAGTAGSELECTION.H"

extern void Playerai_EndRound(void *);
static Com_SeatMask people_of(const CPlayerPool *world);

/* 80225D10_4.CPP */

/* Updates round state, player health and round-start presentation. */


void Playerai_InitializePlayerHealth(void *);

void * Playerai_GetPlayerByIndex(void *, u32);

void * Playerai_GetEligiblePlayerByIndex(void *, u32);

 /* extern */
/* Provider passes the position identity as a 32-bit address; see SoundElement_PlaySoundAtPosition_PlayerUpdatefragtagselection
 * and the published Weapon_UpdateIdleWeaponSelection caller. */

/* Advances an elimination round when Capture the Flag runs and not paused (Cinema_IsSequenceActive,
   Cinema_IsSequenceInWindow): counts the players still in, clears g_ctfWaitingPlayerFlag while one is waiting, then by the
   round state at 0x84 of g_matchRoundCounters revives the first waiting player,
   scheduling g_ctfMode = 3, or moves to state 2, and ends the round through Playerai_EndRound
   when a team has the captures of the flag limit. */


#include "COMMON/PROFILE_FIELDS.H"
#define g_gameControllerMode (*((u8 *)(SettingsStorage() + 0xd)))
/**
 * Finds the health a fighter comes back with.
 * @param player The fighter.
 * @return The health in 256ths, twice as much for a champion.
 */
static s32 full_health(const SharedPlayer *player) {
    return ((const ActorHealthDefinition *)player->actor.definition)->health * 256 * (1 + player->record->stamina);
}

 /* MIXED Player_UpdateFragTagSelection */

/* The monkey assignment icon (sprite 507) is a HUD element. The original cartridge drew it from inside this world
   update, which broke the 3D world span of the frame (a mid frame target seal on the native renderer, lost lighting
   state in Enhanced mode). The update now only queues the views that show the icon, one slot per view, and the HUD pass of
   that view places and draws it through Player_DrawFragTagAssignmentIcon. A request is drawn for one authored frame, then
   dropped, so the icon keeps the cadence the update gave it at any tick rate. */
#define FRAGTAG_ICON_SLOTS 8
typedef struct FragTagIcon {
    GameplayCamera *view; /* null for a free slot */
    bool drawn;
} FragTagIcon;
static FragTagIcon s_fragTagIcons[FRAGTAG_ICON_SLOTS];

/* The steps the selection wheel turns before the chosen number is taken off: 20 less for each player past one, and never
 * under 20, so a match of five or six still turns it. Past ten players it takes two steps for each, since the chosen number
 * comes off both ends of the turn and a shorter wheel could not stop at every player. */
static inline s32 FragTag_WheelSteps(s32 eligible) {
    if (eligible > 10) {
        return eligible * 2;
    }
    return (eligible < 4 ? 5 - eligible : 1) * 20;
}

extern void Playerai_DrawHudSprite1FB(void *unusedPlayer, struct GameplayCamera *viewport);

/* Queues the icon for a view, once for each view. A full table drops the request. */
static void FragTag_QueueAssignmentIcon(GameplayCamera *view) {
    FragTagIcon *slot = 0;
    s32 i;
    for (i = 0; i < FRAGTAG_ICON_SLOTS; i++) {
        if (s_fragTagIcons[i].view == view) {
            slot = &s_fragTagIcons[i];
            break;
        }
        if ((slot == 0) && (s_fragTagIcons[i].view == 0)) {
            slot = &s_fragTagIcons[i];
        }
    }
    if (slot != 0) {
        *slot = (FragTagIcon){.view = view};
    }
}

/* HUD pass: draws the icon queued for this view and clears it once its authored frame is over. */
void Player_DrawFragTagAssignmentIcon(const void *view) {
    s32 i;
    for (i = 0; i < FRAGTAG_ICON_SLOTS; i++) {
        FragTagIcon *const icon = &s_fragTagIcons[i];
        if ((icon->view == 0) || (icon->view != view)) {
            continue;
        }
        if (icon->drawn && Game_AuthoredFrameDue()) {
            *icon = (FragTagIcon){0};
            continue;
        }
        icon->drawn = true;
        Playerai_DrawHudSprite1FB(0, icon->view);
    }
}

/* Queues the monkey icon for the player's view while the view shows no message. */
static void FragTag_ShowIcon(const SharedPlayer *player) {
    GameplayCamera *view = ((GameplayCamera *)(player->view));

    if (view != 0 && view->messageList.list.count == 0) {
        FragTag_QueueAssignmentIcon(view);
    }
}

static void FragTag_PlayTurnSound(const SharedPlayer *player) {
    static const u16 sounds[] = {6305, 6505, 6405};
    const u32 skin = (u32)g_gameSettings.counters.m_nFragTagSkin;

    if (skin < sizeof sounds / sizeof sounds[0]) {
        G_SoundAt(sounds[skin], player->actor.position0, -1);
    }
}

/* A player who changes sides comes back at a spawn point. */
static void FragTag_Respawn(SharedPlayer *player) {
    player->locked = 0;
    Actor_RequestActorState(&player->weapon, &player->weapon.behavior, 1);
    Player_PlacePlayerAtSpawnPoint(player, player->currentItem, 0, 1);
    Playerai_InitializePlayerHealth(player);
}

static void FragTag_TurnMonkey(SharedPlayer *player) {
    FragTag_ShowIcon(player);
    G_MonkeyMark(player->record);
    FragTag_PlayTurnSound(player);
    FragTag_Respawn(player);
}

/* The health of a boss character, or 0 for any other. */
static s32 FragTag_BossHealth(s32 character) {
    switch (character) {
    case 11:
    case 12:
        return 0x19000;
    case 13:
    case 14:
        return 76800;
    default:
        return 0;
    }
}

static s32 FragTag_RestoredHealth(const SharedPlayer *player) {
    const Shared_PlayerSettingsRecord *profile = ((const Shared_PlayerSettingsRecord *)(player->record));
    s32 health;

    if (g_gameSettings.counters.enabled != 0 && profile->controlMode != 0) {
        health = FragTag_BossHealth(profile->character);
        if (health == 0) {
            health = full_health(player);
        }
    } else {
        health = (s32)((u32)((const ActorHealthDefinition *)(player->actor.definition))->health << 8U);
    }
    if (g_gameControllerMode == 1 && Player_IsHumanSeat(player)) {
        health += g_localPlayerProfiles[player->playerIndex].progress;
    }
    return health;
}

static void FragTag_RestoreHealth(SharedPlayer *player) {
    const s32 health = FragTag_RestoredHealth(player);

    player->health = health;
    player->actor.behavior.health = health;
}

/* Chooses who the wheel lands on: at random, or the next in turn. */
static void FragTag_ChooseNext(CGameStatus *rules, s32 eligible) {
    const s32 selection = rules->m_FragTagSelectionType;
    s32 chosen;

    if (selection == 3) {
        chosen = Graphu64_NextRandom() % eligible;
        rules->m_FragTagMode = selection;
    } else {
        chosen = (rules->m_FragTagPlayerChosen + 1) % eligible;
        rules->m_FragTagMode = 4;
    }
    rules->m_FragTagPlayerChosen = chosen;
    rules->m_FragTagPlayerPos = chosen;
}

/* At the start of a flip every player still marked unassigned turns monkey, the rest are restored. */
static void FragTag_AssignMonkeys(s8 *world, s32 eligible) {
    for (s32 index = 0; index <= eligible; index++) {
        SharedPlayer *player = Playerai_GetPlayerByIndex(world, (u32)index);
        if (player == 0) {
            continue;
        }
        if (((const Shared_PlayerSettingsRecord *)(player->record))->assigned == 0) {
            FragTag_TurnMonkey(player);
            player->health = g_gameSettings.counters.mask;
        } else {
            FragTag_RestoreHealth(player);
        }
    }
    Playerai_ClearPlayerResetFlags((char *)world);
    g_gameSettings.counters.m_FragTagMode = 6;
}

/* One step of the selection wheel. */
static void FragTag_TurnWheel(s8 *world, s32 eligible) {
    CGameStatus *rules = &g_gameSettings.counters;

    rules->m_FragTagFlipTimer = 0;
    SharedPlayer *player = Playerai_GetEligiblePlayerByIndex(world, (u32)((s32)rules->m_FragTagPlayerPos % eligible));
    FragTag_ShowIcon(player);
    const s32 position = rules->m_FragTagPlayerPos + 1;
    rules->m_FragTagPlayerPos = position;
    if (position >= (FragTag_WheelSteps(eligible) - rules->m_FragTagPlayerChosen)) {
        Playerai_ClearPlayerResetFlags((char *)world);
        rules->m_FragTagMode = 7;
        G_MonkeyMark(player->record);
        FragTag_PlayTurnSound(player);
        FragTag_Respawn(player);
    }
    if (G_IsMonkey((Shared_PlayerSettingsRecord *)(player->record))) {
        player->health = (s32)rules->mask;
    } else {
        FragTag_RestoreHealth(player);
    }
}

/* At the end of a flip the two sides change places. */
static void FragTag_FlipPlayer(SharedPlayer *player) {
    Shared_PlayerSettingsRecord *record = ((Shared_PlayerSettingsRecord *)(player->record));

    if (!G_IsMonkey(record)) {
        FragTag_TurnMonkey(player);
    } else {
        record->assigned = 0;
        G_MonkeyFree(player->record);
        Player_PlacePlayerAtSpawnPoint(player, player->currentItem, 0, 1);
    }
    if (G_IsMonkey((Shared_PlayerSettingsRecord *)(player->record))) {
        player->health = (s32)g_gameSettings.counters.mask;
        player->actor.behavior.health = (s32)g_gameSettings.counters.mask;
    } else {
        FragTag_RestoreHealth(player);
    }
}

static void FragTag_CountDownFlip(s8 *world) {
    CGameStatus *rules = &g_gameSettings.counters;
    const s32 remaining = rules->m_FragTagFlipTimer - 1;

    rules->m_FragTagFlipTimer = remaining;
    if (remaining > 0) {
        return;
    }
    rules->m_FragTagFlipTimer = 0;
    G_MusicRetaliationEnd();
    for (s32 index = 0; index < COM_SEAT_MAX; index++) {
        SharedPlayer *player = Playerai_GetPlayerByIndex(world, (u32)index);
        if (player != 0) {
            FragTag_FlipPlayer(player);
        }
    }
    g_gameSettings.counters.m_FragTagMode = 7;
}

/* Runs one stage of the round. The wheel and the flip count the calls, so it runs on authored frames alone. */
static void FragTag_RunStage(s8 *world, s32 eligible) {
    CGameStatus *rules = &g_gameSettings.counters;

    switch ((u32)rules->m_FragTagMode) {
    case 1:
        Playerai_ResetAllPlayerHealth(world);
        FragTag_ChooseNext(rules, eligible);
        break;
    case 2:
        rules->m_FragTagMode = 5;
        rules->m_FragTagFlipTimer = 225;
        rules->m_FragTagPlayerPos = (s32)rules->m_FragTagPlayerChosen;
        Playerai_ResetAllPlayerHealth(world);
        break;
    case 3:
    case 4:
        FragTag_TurnWheel(world, eligible);
        break;
    case 5:
        FragTag_AssignMonkeys(world, eligible);
        break;
    case 6:
        FragTag_CountDownFlip(world);
        break;
    case 7:
        rules->m_FragTagFlipTimer = 0;
        break;
    default:
        Playerai_ClearPlayerResetFlags((char *)world);
        Playerai_ResetAllPlayerHealth(world);
        rules->m_FragTagMode = 1;
        break;
    }
}

void Player_UpdateFragTagSelection(s8 *world) {
    if (Cinema_IsSequenceActive() != 0 || Cinema_IsSequenceInWindow() != 0) {
        return;
    }
    if (!G_FragTagRuns()) {
        return;
    }
    if (G_MatchReached(people_of((const CPlayerPool *)(void *)world)) && (g_gameSettings.counters.elapsed == 0)) {
        Playerai_EndRound(world);
        return;
    }
    if (!Game_AuthoredFrameDue()) {
        return;
    }
    const s32 eligible = Playerai_CountEligiblePlayers((char *)world);
    if (eligible > 0) {
        FragTag_RunStage(world, eligible);
    }
}

static inline s32 Weapons_CountPlayersIn(CPlayerPool *round) {
    SharedPlayer *node;
    s32 count = 0;
    for (node = (SharedPlayer *)(((CPlayerPool *)round)->m_ActiveList.head); node != 0; node = ((SharedPlayer *)(node->next))) {
        if (((Shared_PlayerSettingsRecord *)(node->record))->assigned == 0) {
            count += 1;
        }
    }
    return count;
}
static inline SharedPlayer *Weapons_FindWaitingPlayer(CPlayerPool *round) {
    SharedPlayer *node;
    for (node = (SharedPlayer *)(((CPlayerPool *)round)->m_ActiveList.head); node != 0; node = ((SharedPlayer *)(node->next))) {
        if (G_HasFlag(node->record) || (((Shared_PlayerSettingsRecord *)(node->record))->assigned == 1)) {
            break;
        }
    }
    return node;
}
void Player_ReleaseWaitingPlayer(CPlayerPool *round) {
    s32 count;
    SharedPlayer *node;
    CGameStatus *state;
    s32 waiting;
    const bool filming = Cinema_IsSequenceActive() != 0 || Cinema_IsSequenceInWindow() != 0;
    if (G_CaptureRuns() && !filming) {
        count = Weapons_CountPlayersIn(round);
        if (count > 0) {
            waiting = Weapons_FindWaitingPlayer(round) != 0;
            if (waiting) {
                g_ctfWaitingPlayerFlag = 0;
            }
            state = &g_gameSettings.counters;
            switch (state->m_CTFMode) {
            case 0:
            default:
                if (count > 0) {
                    node = Weapons_FindWaitingPlayer(round);
                    if (node != 0) {
                        ((Shared_PlayerSettingsRecord *)(node->record))->assigned = 0;
#line 570
                        g_gameSettings.counters.m_CTFMode = 3;
                    }
                } else {
                    state->m_CTFMode = 2;
                }
                break;
            case 2:
            case 3:
                break;
            }
            if (G_MatchReached(people_of(round)) && (g_gameSettings.counters.elapsed == 0)) {
                Playerai_EndRound(round);
            }
        }
    }
}

/* The round settings and counters, read through fresh getters so each block rebuilds the address. */
static inline Shared_Game *currentGame(void) {
    return &g_gameSettings;
}
static inline CGameStatus *gameStatus(void) {
    return &g_gameSettings.counters;
}
/**
 * Names the seats whose goal is a win of the people.
 * @param world The players.
 * @return One bit for each settings record of a person and of the partner of a Trial.
 */
static Com_SeatMask people_of(const CPlayerPool *world) {
    Com_SeatMask people = 0;
    for (const SharedPlayer *player = world->m_ActiveList.head; player != nullptr; player = player->next) {
        const ptrdiff_t seat = player->record - g_gameSettings.playerSettings;
        if (seat >= 0 && seat < COM_SEAT_MAX && Player_IsTrialSide(player)) {
            people |= Com_SeatBit((int)seat);
        }
    }
    return people;
}

/**
 * The bug of the original that an option brings back: without teams and without a frag limit, the first player with no
 * negative score counts as one that reached the limit. It ends no match, but a trial and the results take its word.
 * @param world The players.
 * @return True when a player counts so.
 */
bool Playerai_ZeroLimitWins(const CPlayerPool *world) {
    CGameStatus *rules = gameStatus();
    const int trial = currentGame()->controllerMode;
    if (rules->mode != 0 || rules->teams != 0 || !G_OptionToggle("g_fragTagBug")) {
        return false;
    }
    if (Cinema_IsSequenceActive() || Cinema_IsSequenceInWindow()) {
        return false;
    }
    for (const SharedPlayer *player = world->m_ActiveList.head; player != nullptr; player = player->next) {
        if (player->record->score < 0) {
            continue;
        }
        const bool people = Player_IsTrialSide(player);
        if (trial != 0) {
            rules->humanWon = people;
        }
        if (trial != 1 || people) {
            return true;
        }
    }
    return false;
}

/* 80225D10_5.CPP */
/* Checks accumulated opponent scores and updates the completion flag. */

extern int Player_GetPlayerIndex(CPlayerPool *,SharedPlayer *);

/* Ends a match when its conditions are met, unless a menu or pause is up (Cinema_IsSequenceActive,
   Cinema_IsSequenceInWindow), the match is locked at 0x1C of the rules g_matchRoundCounters or the game g_matchEndingTeamWheelClose disallows
   it at 0xCC9: outside a cutscene (Menu_CountLiveNodes_PlayerUpdatefragtagselection) the time limit at 0x14 of the rules counts down by
   the frame time while Playerai_CountActivePlayers says the clock runs and ends the match when it expires (clearing
   humanWon at 0xA8 of the rules in trial kind 3); outside a cutscene a side at the goal of the match (G_MatchReached)
   ends it while 0x54 is clear; and when g_gameSettings.counters.enabled asks, it counts
   the active players among the first eight and how many of them are out, ending the match once all
   are out, directly or, when a mode 14 player takes part, only after the rules' round count at 0x9C
   reaches 3, marking humanWon. */

extern s32 Menu_CountLiveNodes(void *head);

extern s32 Playerai_CountActivePlayers(CPlayerPool *);

static inline SharedPlayer *player_at(CPlayerPool *world, u32 index) {
    SharedPlayer *player;
    s32 count;

    player = 0;
    count = 0;
    if (index < 8U) {
        player = (SharedPlayer *)(((CPlayerPool *)world)->m_ActiveList.head);
#line 703
        if (player != 0) {
            do {
                if (count == (s32) index) {
                    return player;
                }
                player = ((SharedPlayer *)(((SharedPlayer *)player)->next));
#line 709
                count += 1;
            } while (player != 0);
        }
    }
    return player;
}


extern f32 Gobjinst_UpdateActorController(void *base, f32 frameStep);

extern void Gobjinst_UpdateActorRootDisplacement(char *, f32);


extern void Cache_UnlockResource(void *cache, void *resource);

/* Draws the per-player overlays for one view between Geometry_BeginModelBatch and Geometry_FlushModelBatch: for each player
   in the list from 0x20 it draws the scope model 0xC84 or 0xC85 (by the zoom mode at 0x120C) at the
   player's view matrix while zoomed in at 0x11FC, the player's display through Weaponai_DrawRedMarkerQuad when it
   belongs to this view and is enabled at 0x1210, and in team games and in Capture the Flag a
   teammate marker through Playerai_DrawAimMarker for every other player on the viewing player's team. A run marks everyone who
   counts together with the viewing player, in rooms without teams too. */

extern void *Gsky_FindScreenMessage(void *);

extern s32 Scene_FindModelIdIndex(struct Shared_World *, s32);

extern int Scene_GetIndexedModelResource(char *, s32);

extern void Geometry_QueueDirectModel(int, void *, char *, s32, s32);
extern void Geometry_PoseOwner(const void *owner);

extern void Playerai_DrawAimMarker(SharedPlayer *player, uint32_t rgb);

extern s32 g_gameLoopFrameCount;


/** Runs the frame of a mode of code/modes. @return True when it decided the round. */
static bool decided_elsewhere(CPlayerPool *world) {
    return G_GameModeFrame(world);
}

/* Runs the match clock while anyone plays and ends the match when it expires. */
static void tick_match_clock(CPlayerPool *world, CGameStatus *rules, Com_SeatMask people) {
    if (Playerai_CountActivePlayers(world) != 0) {
        rules->timeLimit -= g_frameElapsedTime;
    }
    const bool timeUp = rules->timeLimit <= 0.0f;
    if (timeUp) {
        rules->timeLimit = 0.0f;
        if (g_gameSettings.controllerMode == 3) {
            rules->humanWon = 0;
        }
    }
    /* The runner can end a match that has no time limit, so the clock itself counts too. */
    if (G_MatchClock(people) || timeUp) {
        Playerai_EndRound(world);
    }
}

/* A match of bosses ends once every one of them is out. Talset has to lose three rounds first. */
static void end_when_bosses_out(CPlayerPool *world, CGameStatus *rules) {
    s32 active = 0;
    s32 out = 0;
    bool talset = false;

    for (s32 i = 0; i < COM_SEAT_MAX; i++) {
        const SharedPlayer *player = player_at(world, (u32)i);
        if (player == 0 || ((const Shared_PlayerSettingsRecord *)(player->record))->controlMode == 0) {
            continue;
        }
        active++;
        if (player->health == 0) {
            out++;
        }
        if (((const Shared_PlayerSettingsRecord *)(player->record))->character == 14) {
            talset = true;
        }
    }
    if (out != active) {
        return;
    }
    if (talset && rules->m_nTalsetLives < 3) {
        return;
    }
    g_gameSettings.counters.humanWon = 1;
    Playerai_EndRound(world);
}

static bool match_has_messages(GameSessionState *game) {
    return Menu_CountLiveNodes((void *)&game->messages.list.head) != 0;
}

/* Ends a round that a limit of the match has decided, once no message is left to read. */
static void end_at_limits(CPlayerPool *world, const CGameStatus *rules, Com_SeatMask people) {
    if (match_has_messages(&g_gameSession.match)) {
        return;
    }
    (void)Playerai_ZeroLimitWins(world);
    if (g_gameSession.simFrozen == 0 && G_MatchReached(people) && rules->elapsed == 0) {
        Playerai_EndRound(world);
    }
}

void Playerai_UpdateRoundLimits(CPlayerPool *world) {
    if (Cinema_IsSequenceActive() != 0 || Cinema_IsSequenceInWindow() != 0) {
        return;
    }
    if (decided_elsewhere(world)) {
        return;
    }
    CGameStatus *rules = gameStatus();
    RUNNER_ROUND_CLOCK(rules->timeLimit);
    if (rules->elapsed != 0 || g_gameSettings.local == 0) {
        return;
    }
    const Com_SeatMask people = people_of(world);
    GameSessionState *game = &g_gameSession.match;
    if (!match_has_messages(game) && rules->timeLimit > 0.0f && g_gameSession.simFrozen == 0) {
        tick_match_clock(world, rules, people);
    }
    const bool running = rules->elapsed == 0 && g_gameSession.simFrozen == 0;
    if (running && !match_has_messages(game) && Runner_TakeRoundEnd(RUNNER_END_WIN)) {
        rules->humanWon = 1;
        Playerai_EndRound(world);
        return;
    }
    end_at_limits(world, rules, people);
    if (g_gameSettings.counters.enabled != 0) {
        end_when_bosses_out(world, rules);
    }
}

static void silence_player(SharedPlayer *actor) {
    G_SoundStop(actor->firstHandle);
    actor->firstHandle = 0;
    G_SoundStop(actor->startupSoundNode);
    actor->startupSoundNode = 0;
}

/* Keeps the held weapon of a player animating and on the player. */
static void update_held_weapon(SharedPlayer *actor) {
    LevelActor *base = &actor->weapon;
    const s32 animation = actor->animationId;

    actor->weapon.flags = (s32)((u32)actor->weapon.flags | 0x200u);
    base->renderFlags = 16;
    base->flags = (s32)((u32)base->flags & 0xFFFDFFFFu);
    const f32 animationStep = Gobjinst_UpdateActorController(base, g_frameElapsedTime);
    if (actor->jumpCooldown <= 0.0f) {
        Gobjinst_UpdateActorRootDisplacement((char *)base, animationStep);
    }
    if (animation != actor->animationId) {
        actor->actor.currentTrack.blending = 0;
    }
    actor->weapon.position0 = actor->actor.position0;
    actor->weapon.yaw = actor->actor.yaw;
    actor->weapon.model = actor->actor.model;
    actor->weapon.rotation = actor->actor.rotation;
    actor->weapon.flags = (s32)((u32)actor->weapon.flags & ~0x200u);
}

void Playerai_StopInactivePlayerSounds(char *game) {
    if (g_gameSettings.state == 11 || g_gameSettings.state == 8) {
        return;
    }
    for (SharedPlayer *actor = ((CPlayerPool *)(void *)game)->m_ActiveList.head; actor != 0; actor = actor->next) {
        /* The camera that flies over a paused match is no intro: the loops the pause holds go on with the match. */
        const bool paused = g_gameSession.simFrozen != 0 || g_gameSession.matchPaused != 0;
        const bool intro = Cinema_IsSequenceInWindow() != 0 && !paused;
        if (intro || actor->runType == 0) {
            silence_player(actor);
        } else if (g_gameSession.simFrozen == 0) {
            /* The players and their cameras have moved in this step. */
            Playerai_MoveAttachedSounds(actor);
            const GameplayCamera *owner = ((const GameplayCamera *)(actor->view));
            if (owner == 0 || owner->messageList.list.count == 0) {
                update_held_weapon(actor);
            }
        }
    }
}

static void refresh_model_bounds(LevelActor *actor) {
    if (!((u32)actor->flags & 0x40000u)) {
        return;
    }
    void *resource = Cache_RequestResource(0, (u32)actor->resource, (u32)actor->resource, (u32)actor->resourceFlags,
                                           4, 0, 0, g_playerModelResourceTag, 1);
    if (resource != 0) {
        Gobjinst_UpdateModelBounds(actor, GetPackSection(((void *)(*(void **)resource)), 0));
        Cache_UnlockResource(0, resource);
    }
}

void Playerai_UpdateViewModelBounds(void *game, void *view) {
    for (SharedPlayer *node = ((CPlayerPool *)game)->m_ActiveList.head; node != 0; node = node->next) {
        const void *owner = ((const void *)(node->view));
        if (owner == 0) {
            continue;
        }
        /* A player's own view shows the held weapon, unless its bob is off; every other view shows the body. */
        const bool ownWeapon = owner == view && ((const GameplayCamera *)(owner))->bobSuppressed == 0;
        refresh_model_bounds(ownWeapon ? &node->weapon : &node->actor);
    }
}

/**
 * Tells whether a view marks a player as a teammate.
 * @param viewer The player of the view, or nullptr for a view of nobody.
 * @param player The player.
 * @return True for another player of its team, and in a run for one who counts together with it.
 */
static bool marks_mate(const SharedPlayer *viewer, const SharedPlayer *player) {
    if (viewer == nullptr || viewer == player) {
        return false;
    }
    if (Seat_CountsTogether(viewer->record) && Seat_CountsTogether(player->record)) {
        return true;
    }
    const bool sides = gameStatus()->teams != 0 || G_CaptureRuns();
    return sides && viewer->record->rank == player->record->rank;
}

/**
 * Finds the colour of the arrow over a teammate in one view.
 * @param viewer The player of the view.
 * @param mate The teammate.
 * @return The colour as 0xRRGGBB.
 */
static uint32_t mate_rgb(const SharedPlayer *viewer, const SharedPlayer *mate) {
    const bool sides = gameStatus()->teams != 0 || G_CaptureRuns();
    const int source = G_OptionInt("g_mateArrow");
    return MateArrow_Rgb((MateArrowAsk){.source = (MateArrowColour)source,
                                        .team = sides ? mate->record->rank : -1,
                                        .viewer = (int)(viewer->record - g_gameSettings.playerSettings)});
}

void Playerai_DrawPlayerModelsForView(CPlayerPool *game, void *view) {
    SharedPlayer *player;
    s32 zoomed;
    s32 model;
    const SharedPlayer *viewer = Gsky_FindScreenMessage(view);

    Geometry_BeginModelBatch();
    for (player = (SharedPlayer *)(game->m_ActiveList.head); player != 0; player = ((SharedPlayer *)(player->next))) {
        zoomed = 0;
        if (player->zoom > 0.0f) {
            zoomed = 1;
        }
        if (zoomed) {
            if (player->zoomMode != 0) {
                model = Scene_FindModelIdIndex(&g_world, 3204);
            } else {
                model = Scene_FindModelIdIndex(&g_world, 3205);
            }
            if (model != -1) {
                /* The sight marker moves with the aim, so it glides like any model that does. */
                Geometry_PoseOwner(player->markerTransform);
                Geometry_QueueDirectModel(Scene_GetIndexedModelResource((char *)&g_world, model), (char *)&((SharedPlayer *)player)->markerTransform, (char *)&g_defaultParticleLighting, 0, -1);
                Geometry_PoseOwner(NULL);
            }
        }
        if (player->view != 0 && player->marker != 0 && player->view == view) {
            Weaponai_DrawRedMarkerQuad((char *)&((SharedPlayer *)player)->weapon, (char *)&((SharedPlayer *)player)->weapon.behavior);
        }
        if (marks_mate(viewer, player)) {
            Playerai_DrawAimMarker(player, mate_rgb(viewer, player));
        }
    }
    Geometry_FlushModelBatch();
}

void Player_DrawMatchCountdown(void *unusedPlayer, const GameplayCamera *view) {
    (void)unusedPlayer;
    f32 x;
    f32 position;

    if (Cinema_IsSequenceActive() != 0) {
        return;
    }
    if (Cinema_IsSequenceInWindow() != 0) {
        return;
    }
    if (g_matchRoundCounters.timeLimit <= 0.0f) {
        return;
    }
    const bool paused = g_gameSession.simFrozen != 0 || g_gameSession.matchPaused != 0;
    if (paused && !PauseShowsHud(UI_ScreenTop(UI_LAYER_MENU))) {
        return;
    }

    position = g_matchRoundCounters.timeLimit * g_playerMatchCountdownTimeScale;
    x = (f32)(s32)(position * g_playerMatchCountdownDigitScales[0]);
    position -= x * g_playerMatchCountdownDigitScales[1];
    if ((x < g_playerMatchCountdownDigitLimit) && (position < g_playerMatchCountdownFractionLimit) &&
        (((unsigned int)g_gameLoopFrameCount % 15U) < 5U)) {
        return;
    }

    /* The digits keep square pixels, so the gaps between them take the same factor and the clock stays centred. */
    const HudCounterView area = Hud_ViewOf(view);
    const HudScorePlace clock = Hud_ClockPlace(&area, g_gameSession.players->active.count);
    const u32 tint = 0xffffff00u | g_gameSettings.hudFade;
    /* One view has the clock near its top edge, a split screen where its views meet. */
    HUD_ANCHOR_BEGIN(HUD_ANCHOR_CENTRE, g_gameSession.players->active.count == 1 ? HUD_ANCHOR_TOP : HUD_ANCHOR_CENTRE);
    OnScreen_DrawSpriteNumber((s32)x, clock.x - (clock.across * g_playerMatchCountdownDigitOffsets[0]),
                   clock.y, clock.scale, clock.scale, 1, 1, 0, tint);
    OnScreen_DrawSpriteNumber((s32)position, clock.x + (2.0f * clock.across),
                   clock.y, clock.scale, clock.scale, 1, 0, 2, tint);
    OnScreen_SetupTextRendering();
    Onscrn_DrawTextF(g_playerMatchCountdownText, clock.x - (clock.across * g_playerMatchCountdownDigitOffsets[1]),
                  clock.y - (clock.scale * g_playerMatchCountdownSpriteOffsets[0]),
                  0xFF, 0, 0, clock.scale, clock.scale);
    HUD_ANCHOR_END();
}

#if defined(VERSION_EU) || defined(VERSION_EU_X)
#include "COMMON/GAMEPLAY_TRANSITION.H"
extern void BuildDirectionMatrix(Matrix *, CVector3 *);
extern void TranslateMatrix(Matrix *, f32 x, f32 y, f32 z);
extern void SwapMatrixUpForward(Matrix *);
extern void Graphu64_ConvertMatrixToFixed(Matrix *src, void *dst);
static inline void buildForceMarkerTransform(SharedPlayer *player, s32 attract, CVector3 *normal) {
    Matrix matrix;
    CVector3 offset;
    BuildDirectionMatrix(&matrix, normal);
    Graphu64_ScaleVector(&offset, normal, 5.12f);
    Graphu64_AddVec3(&offset, &offset, &player->aimPosition);
    TranslateMatrix(&matrix, offset.x, offset.y, offset.z);
    SwapMatrixUpForward(&matrix);
    Graphu64_ConvertMatrixToFixed(&matrix, player->markerTransform);
}
extern const float g_forceMarkerDurationEuropean;
void Playerai_ToggleForceMarkerEuropean(SharedPlayer *player, s32 attract) {
    void *screen;
    if (player->aimTarget != 0) {
        if (player->zoom > 0.0f) {
            player->zoom = 0;
            G_SoundFlat(1400);
            screen = player->view;
            if (screen == 0) return;
            Camera_PostScreenMessage((void *)g_gameSession.players, screen, (u8 *)g_forceMarkerRemovedTextEuropean[g_gameSettings.language]);
        } else {
            player->aimPosition = player->aimPoint;
            player->zoomMode = attract;
            player->zoom = g_forceMarkerDurationEuropean;
            buildForceMarkerTransform(player, attract, &player->aimNormal);
            G_SoundFlat(1400);
            screen = player->view;
            if (screen == 0) return;
            if (attract != 0) Camera_PostScreenMessage((void *)g_gameSession.players, screen, (u8 *)g_forceMarkerAttractTextEuropean[g_gameSettings.language]);
            else Camera_PostScreenMessage((void *)g_gameSession.players, screen, (u8 *)g_forceMarkerRepulseTextEuropean[g_gameSettings.language]);
        }
    }
}
#endif

/* 80225D10_6.CPP */
static inline s32 playerHasForce(SharedPlayer *player, f32 zero) { s32 value = 0; if (zero < player->zoom) value = 1; return value; }
void Playerai_ApplyPlayerForces(void *listObject, void *bodyObject, f32 frameStep) {
    Shared_Particle *body = bodyObject;
    SharedPlayer *player;
    s32 changed;
    CVector3 delta, direction;
    f32 distance, force, dot;
    f32 one, zero;
    player = (SharedPlayer *)(((CPlayerPool *)listObject)->m_ActiveList.head);
#line 1160
    changed = 0;
    if (player != 0) {
        zero = 0.0f;
        one = g_playerForceMarkerUnit;
    do {
        if (player->controlKind != 0 && playerHasForce(player, zero)) {
            Graphu64_SubtractVectors(&delta, &player->aimPosition, &body->inst.pos);
            distance = (delta.x * delta.x + delta.y * delta.y) + delta.z * delta.z;
            Graphu64_NormalizeVec3(&delta.x);
            changed = 1;
            if (g_playerForceMarkerMaximumDistance < distance) {
                force = g_playerForceMarkerStrength / distance;
                if (frameStep < one) force *= frameStep;
                if (player->zoomMode == 0) force = -force;
                direction = body->inst.velocity;
                Graphu64_NormalizeVec3(&direction.x);
                dot = delta.x * direction.x + delta.y * direction.y;
                dot += delta.z * direction.z;
                if (dot < zero) dot = -dot;
                dot += one;
                dot *= g_playerForceMarkerProjectionScale;
                force *= dot;
                Graphu64_ScaleVector(&delta, &delta, force);
            } else {
                /* A marker the shot stands on pulls by one unit an authored frame. */
                Graphu64_ScaleVector(&delta, &delta, Game_StepScale(frameStep));
            }
            Graphu64_AddVec3(&body->inst.velocity, &body->inst.velocity, &delta);
        }
        player = ((SharedPlayer *)(player->next));
#line 1187
    } while (player != 0);
    }
    if (changed != 0) {
        delta = body->inst.velocity;
        Graphu64_NormalizeVec3(&delta.x);
        body->direction = delta;
    }
}

/* 800C7C90.CPP */
const float k_PlayerUpdatefragtagselectionEncodedWords[8] = {
    0.5f, 32.0f, 0.5f, 32.0f,
    0.5f, 32.0f, 0.5f, 32.0f,
};

/* 800C7CB0.CPP */
#if defined(RAGE_BOOT_IMAGE_SOURCE)
const char s_playerAnimObjectInfoText[24] = "player anim object info";
#endif
