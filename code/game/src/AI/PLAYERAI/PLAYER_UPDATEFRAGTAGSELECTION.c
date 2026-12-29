#include "PORT/GAME_AUDIO.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "PORT/HUMAN_SEAT.H"
#include "PORT/TRIAL_PARTNER.H"
#include <stddef.h>
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "PORT/GAMEMODE_BRIDGE.H"
#include "TRIALS/BOSS_MATCH.H"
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
#include "ui/screens/pause_ids.h"
#include "ui/ui_screen.h"

extern void Playerai_EndRound(void *);
s32 Player_CheckTotalScoreWin(CPlayerPool *);
s32 Player_CheckTeamPointWin(CPlayerPool *);

/* 80225D10_4.CPP */

/* Updates round state, player health and round-start presentation. */


void Playerai_InitializePlayerHealth(void *);

void * Playerai_GetPlayerByIndex(void *, u32);

void * Playerai_GetEligiblePlayerByIndex(void *, u32);

 /* extern */
/* Provider passes the position identity as a 32-bit address; see SoundElement_PlaySoundAtPosition_PlayerUpdatefragtagselection
 * and the published Weapon_UpdateIdleWeaponSelection caller. */

/* Advances an elimination round when rule g_gameSettings.counters.m_bCTFOn is on and not paused (Cinema_IsSequenceActive,
   Cinema_IsSequenceInWindow): counts the players still in, clears g_ctfWaitingPlayerFlag while one is waiting, then by the
   round state at 0x84 of g_matchRoundCounters revives the first waiting player (crediting a point in state 1,
   scheduling g_ctfMode = 3 otherwise) or moves to state 2, and ends the round through Playerai_EndRound
   when Player_CheckTeamPointWin_PlayerUpdatefragtagselection reports it over. */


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
   that view places and draws it through Player_DrawFragTagAssignmentIcon. A request is drawn once, then dropped, so the
   icon keeps the cadence the update gave it. */
#define FRAGTAG_ICON_SLOTS 8
static GameplayCamera *s_fragTagIconViews[FRAGTAG_ICON_SLOTS];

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
    GameplayCamera **slot = 0;
    s32 i;
    for (i = 0; i < FRAGTAG_ICON_SLOTS; i++) {
        if (s_fragTagIconViews[i] == view) {
            return;
        }
        if ((slot == 0) && (s_fragTagIconViews[i] == 0)) {
            slot = &s_fragTagIconViews[i];
        }
    }
    if (slot != 0) {
        *slot = view;
    }
}

/* HUD pass: draws and clears the icon queued for this view. */
void Player_DrawFragTagAssignmentIcon(const void *view) {
    s32 i;
    for (i = 0; i < FRAGTAG_ICON_SLOTS; i++) {
        GameplayCamera *queued = s_fragTagIconViews[i];
        if ((queued != 0) && (queued == view)) {
            s_fragTagIconViews[i] = 0;
            Playerai_DrawHudSprite1FB(0, queued);
        }
    }
}

void Player_UpdateFragTagSelection(s8 *world) {
    CGameStatus *initial_rules;
    CGameStatus *select_rules;
    CGameStatus *case2_rules;
    CGameStatus *case3_entry;
    CGameStatus *case3_loop;
    CGameStatus *case4_entry;
    CGameStatus *case6_entry;
    CGameStatus *case4_loop;
    CGameStatus *case6_active_rules;
    CGameStatus *rules;
    u32 state;
    s32 restoredHealth;
    s32 unusedRotatingWord;
    s32 unusedChosenWord;
    s32 unusedFlippedWord;
    s32 nextRotatingPosition;
    s32 nextChosenPosition;
    s32 selectionMode;
    s32 eligiblePlayerCount;
    s32 remainingFlipTicks;
    s32 ruleOrRandomValue; /* Reused for each initialized rule and actor-kind result in the health loops. */
    s32 randomPlayerQuotient;
    s32 nextChosenIndex;
    s32 selectedPlayerIndex;
    s8 unusedRotatingByte;
    s8 unusedChosenByte;
    s8 initialCharacter;
    s8 flippedCharacter;
    s32 playerIndex;
    Shared_PlayerSettingsRecord *rotatingPlayerProfile;
    Shared_PlayerSettingsRecord *chosenPlayerProfile;
    GameplayCamera *allPlayersView;
    GameplayCamera *rotatingView;
    GameplayCamera *chosenView;
    GameplayCamera *flippedView;
    SharedPlayer *flippedPlayer;
    SharedPlayer *player;
    SharedPlayer *rotatingPlayer;
    SharedPlayer *chosenPlayer;
    Shared_PlayerSettingsRecord *playerProfile;
    Shared_PlayerSettingsRecord *priorFlipProfile;
    Shared_PlayerSettingsRecord *flippedProfile;

    if ((Cinema_IsSequenceActive() == 0) && (Cinema_IsSequenceInWindow() == 0) && ((initial_rules = &g_gameSettings.counters)->m_bFragTagOn != 0)) {
        if ((Player_CheckTotalScoreWin(world) != 0) && (initial_rules->elapsed == 0)) {
            Playerai_EndRound(world);
            return;
        }
        eligiblePlayerCount = Playerai_CountEligiblePlayers(world);
        if (eligiblePlayerCount > 0) {
            state = g_gameSettings.counters.m_FragTagMode;
            switch (state) {
            case 0:
            default:
                Playerai_ClearPlayerResetFlags(world);
                Playerai_ResetAllPlayerHealth(world);
                g_gameSettings.counters.m_FragTagMode = 1;
                return;
            case 1:
                Playerai_ResetAllPlayerHealth(world);
                if (eligiblePlayerCount > 0) {
                    selectionMode = (select_rules = &g_gameSettings.counters)->m_FragTagSelectionType;
                    if (selectionMode == 3) {
                        ruleOrRandomValue = Graphu64_NextRandom();
                        randomPlayerQuotient = ruleOrRandomValue / eligiblePlayerCount;
                        if (eligiblePlayerCount == 0) {

                        }
                        if ((eligiblePlayerCount == -1) && (randomPlayerQuotient == 0x80000000)) {

                        }
                        selectedPlayerIndex = ruleOrRandomValue % eligiblePlayerCount;
                        select_rules->m_FragTagMode = selectionMode;
                        select_rules->m_FragTagPlayerChosen = selectedPlayerIndex;
                        select_rules->m_FragTagPlayerPos = selectedPlayerIndex;
                        return;
                    } else {
                        nextChosenIndex = select_rules->m_FragTagPlayerChosen + 1;
                        if (eligiblePlayerCount == 0) {

                        }
                        if ((eligiblePlayerCount == -1) && ((nextChosenIndex / eligiblePlayerCount) == 0x80000000)) {

                        }
                        selectedPlayerIndex = nextChosenIndex % eligiblePlayerCount;
                        select_rules->m_FragTagMode = 4;
                        select_rules->m_FragTagPlayerChosen = selectedPlayerIndex;
                        select_rules->m_FragTagPlayerPos = selectedPlayerIndex;
                        return;
                    }
                }
                goto state_end;
            case 2:
                if (eligiblePlayerCount > 0) {
                    (case2_rules = &g_gameSettings.counters)->m_FragTagMode = 5;
                    case2_rules->m_FragTagFlipTimer = 225;
                    case2_rules->m_FragTagPlayerPos = (s32) case2_rules->m_FragTagPlayerChosen;
                }
                Playerai_ResetAllPlayerHealth(world);
                return;
            case 5:                                 /* switch 1 */
                playerIndex = 0;
                if (eligiblePlayerCount >= 0) {
                    do {
                        player = Playerai_GetPlayerByIndex(world, playerIndex);
                        if (player != 0) {
                            playerProfile = ((Shared_PlayerSettingsRecord *)(player->record));
#line 212
                            if (playerProfile->assigned == 0) {
                                allPlayersView = ((GameplayCamera *)(player->view));
#line 214
                                if ((allPlayersView != 0) && (allPlayersView->messageList.list.count == 0)) {
                                    FragTag_QueueAssignmentIcon(allPlayersView);
                                }
                                ((Shared_PlayerSettingsRecord *)(player->record))->fragTagEnabled = 1;
#line 225
                                switch (g_gameSettings.counters.m_nFragTagSkin) {
                                case 0:
                                    G_SoundAt(6305, player->actor.position0, -1);
                                    break;
                                case 1:
                                    G_SoundAt(6505, player->actor.position0, -1);
                                    break;
                                case 2:
                                    G_SoundAt(6405, player->actor.position0, -1);
#line 234
                                    break;
                                }
                                player->locked = 0;
                                Actor_RequestActorState(&player->weapon, &player->weapon.behavior, 1);
                                Player_PlacePlayerAtSpawnPoint(player, player->currentItem, 0, 1);
                                Playerai_InitializePlayerHealth(player);
                                player->health = g_gameSettings.counters.mask;
                            } else {
                                if ((g_gameSettings.counters.enabled != 0) && (playerProfile->controlMode != 0)) {
                                    initialCharacter = playerProfile->character;
                                    if (initialCharacter == 11) {
                                    restoredHealth = 0x19000;
                                    } else if (initialCharacter == 12) {
                                    restoredHealth = 0x19000;
                                    } else if (initialCharacter == 14) {
                                    restoredHealth = 76800;
                                    } else if (initialCharacter == 13) {
                                    restoredHealth = 76800;
                                    } else {
                                        restoredHealth = full_health(player);
#line 255
                                    }
                                } else {
                                    restoredHealth = ((ActorHealthDefinition *)(player->actor.definition))->health << 8;
#line 258
                                }
                                if ((g_gameControllerMode == 1) && Player_IsHumanSeat(player)) {
                                    restoredHealth += g_localPlayerProfiles[player->playerIndex].progress;
                                }
                                player->health = restoredHealth;
                                player->actor.behavior.health = restoredHealth;
                            }
                        }
                        playerIndex += 1;
                    } while (eligiblePlayerCount >= (s32) playerIndex);
                }
                Playerai_ClearPlayerResetFlags(world);
                g_gameSettings.counters.m_FragTagMode = 6;
                return;
            case 3:
                case3_entry = &g_gameSettings.counters;
                if (eligiblePlayerCount == 0) {

                }
                if ((eligiblePlayerCount == -1) && (((s32) case3_entry->m_FragTagPlayerPos / eligiblePlayerCount) == 0x80000000)) {

                }
                case3_entry->m_FragTagFlipTimer = 0;
                rotatingPlayer = Playerai_GetEligiblePlayerByIndex(world, (u32) ((s32) case3_entry->m_FragTagPlayerPos % eligiblePlayerCount));
                rotatingView = ((GameplayCamera *)(rotatingPlayer->view));
#line 283
                if ((rotatingView != 0) && (rotatingView->messageList.list.count == 0)) {
                    FragTag_QueueAssignmentIcon(rotatingView);
                }
                rules = &g_gameSettings.counters;
                nextRotatingPosition = rules->m_FragTagPlayerPos + 1;
                rules->m_FragTagPlayerPos = nextRotatingPosition;
                if (nextRotatingPosition >= (FragTag_WheelSteps(eligiblePlayerCount) - rules->m_FragTagPlayerChosen)) {
                    Playerai_ClearPlayerResetFlags(world);
                    rules->m_FragTagMode = 7;
                    ((Shared_PlayerSettingsRecord *)(rotatingPlayer->record))->fragTagEnabled = 1U;
#line 299
                    switch (g_gameSettings.counters.m_nFragTagSkin) {
                    case 0:
                        G_SoundAt(6305, rotatingPlayer->actor.position0, -1);
                        break;
                    case 1:
                        G_SoundAt(6505, rotatingPlayer->actor.position0, -1);
                        break;
                    case 2:
                        G_SoundAt(6405, rotatingPlayer->actor.position0, -1);
#line 308
                        break;
                    }
                    rotatingPlayer->locked = 0;
                    Actor_RequestActorState(&rotatingPlayer->weapon, &rotatingPlayer->weapon.behavior, 1);
                    Player_PlacePlayerAtSpawnPoint(rotatingPlayer, rotatingPlayer->currentItem, 0, 1);
                    Playerai_InitializePlayerHealth(rotatingPlayer);
                }
                playerIndex = 0;
                if (eligiblePlayerCount >= 0) {
                    rotatingPlayerProfile = ((Shared_PlayerSettingsRecord *)(rotatingPlayer->record));
#line 319
                    case3_loop = &g_gameSettings.counters;
                    do {
                        if (rotatingPlayerProfile->fragTagEnabled != 0) {
                            rotatingPlayer->health = (s32) case3_loop->mask;
                        } else {
                            ruleOrRandomValue = g_gameSettings.counters.enabled;
                            if ((ruleOrRandomValue != 0) && (rotatingPlayerProfile->controlMode != 0)) {
                                ruleOrRandomValue = rotatingPlayerProfile->character;
                                if (ruleOrRandomValue == 11) {
                                    restoredHealth = 0x19000;
                                    } else if (ruleOrRandomValue == 12) {
                                    restoredHealth = 0x19000;
                                    } else if (ruleOrRandomValue == 14) {
                                    restoredHealth = 76800;
                                    } else if (ruleOrRandomValue == 13) {
                                    restoredHealth = 76800;
                                    } else {
                                        restoredHealth = full_health(rotatingPlayer);
#line 337
                                    }
                            } else {
                                restoredHealth = ((ActorHealthDefinition *)(rotatingPlayer->actor.definition))->health << 8;
#line 340
                            }
                            ruleOrRandomValue = g_gameControllerMode;
                            if ((ruleOrRandomValue == 1) && Player_IsHumanSeat(rotatingPlayer)) {
                                restoredHealth += g_localPlayerProfiles[rotatingPlayer->playerIndex].progress;
                            }
                            rotatingPlayer->health = restoredHealth;
                            rotatingPlayer->actor.behavior.health = restoredHealth;
                        }
                        playerIndex += 1;
                    } while (eligiblePlayerCount >= playerIndex);
                    return;
                }
                goto state_end;
            case 4:
                case4_entry = &g_gameSettings.counters;
                if (eligiblePlayerCount == 0) {

                }
                if ((eligiblePlayerCount == -1) && (((s32) case4_entry->m_FragTagPlayerPos / eligiblePlayerCount) == 0x80000000)) {

                }
                case4_entry->m_FragTagFlipTimer = 0;
                chosenPlayer = Playerai_GetEligiblePlayerByIndex(world, (u32) ((s32) case4_entry->m_FragTagPlayerPos % eligiblePlayerCount));
                chosenView = ((GameplayCamera *)(chosenPlayer->view));
#line 364
                if ((chosenView != 0) && (chosenView->messageList.list.count == 0)) {
                    FragTag_QueueAssignmentIcon(chosenView);
                }
                rules = &g_gameSettings.counters;
                nextChosenPosition = rules->m_FragTagPlayerPos + 1;
                rules->m_FragTagPlayerPos = nextChosenPosition;
                if (nextChosenPosition >= (FragTag_WheelSteps(eligiblePlayerCount) - rules->m_FragTagPlayerChosen)) {
                    Playerai_ClearPlayerResetFlags(world);
                    rules->m_FragTagMode = 7;
                    ((Shared_PlayerSettingsRecord *)(chosenPlayer->record))->fragTagEnabled = 1U;
#line 380
                    switch (g_gameSettings.counters.m_nFragTagSkin) {
                    case 0:
                        G_SoundAt(6305, chosenPlayer->actor.position0, -1);
                        break;
                    case 1:
                        G_SoundAt(6505, chosenPlayer->actor.position0, -1);
                        break;
                    case 2:
                        G_SoundAt(6405, chosenPlayer->actor.position0, -1);
#line 389
                        break;
                    }
                    chosenPlayer->locked = 0;
                    Actor_RequestActorState(&chosenPlayer->weapon, &chosenPlayer->weapon.behavior, 1);
                    Player_PlacePlayerAtSpawnPoint(chosenPlayer, chosenPlayer->currentItem, 0, 1);
                    Playerai_InitializePlayerHealth(chosenPlayer);
                }
                playerIndex = 0;
                if (eligiblePlayerCount >= 0) {
                    chosenPlayerProfile = ((Shared_PlayerSettingsRecord *)(chosenPlayer->record));
#line 400
                    case4_loop = &g_gameSettings.counters;
                    do {
                        if (chosenPlayerProfile->fragTagEnabled != 0) {
                            chosenPlayer->health = (s32) case4_loop->mask;
                        } else {
                            ruleOrRandomValue = g_gameSettings.counters.enabled;
                            if ((ruleOrRandomValue != 0) && (chosenPlayerProfile->controlMode != 0)) {
                                ruleOrRandomValue = chosenPlayerProfile->character;
                                if (ruleOrRandomValue == 11) {
                                    restoredHealth = 0x19000;
                                    } else if (ruleOrRandomValue == 12) {
                                    restoredHealth = 0x19000;
                                    } else if (ruleOrRandomValue == 14) {
                                    restoredHealth = 76800;
                                    } else if (ruleOrRandomValue == 13) {
                                    restoredHealth = 76800;
                                    } else {
                                        restoredHealth = full_health(chosenPlayer);
#line 418
                                    }
                            } else {
                                restoredHealth = ((ActorHealthDefinition *)(chosenPlayer->actor.definition))->health << 8;
#line 421
                            }
                            ruleOrRandomValue = g_gameControllerMode;
                            if ((ruleOrRandomValue == 1) && Player_IsHumanSeat(chosenPlayer)) {
                                restoredHealth += g_localPlayerProfiles[chosenPlayer->playerIndex].progress;
                            }
                            chosenPlayer->health = restoredHealth;
                            chosenPlayer->actor.behavior.health = restoredHealth;
                        }
                        playerIndex += 1;
                    } while (eligiblePlayerCount >= playerIndex);
                    return;
                }
                goto state_end;
            case 6:
                case6_entry = &g_gameSettings.counters;
                remainingFlipTicks = case6_entry->m_FragTagFlipTimer - 1;
                case6_entry->m_FragTagFlipTimer = remainingFlipTicks;
                if (remainingFlipTicks <= 0) {
                    case6_entry->m_FragTagFlipTimer = 0;
                    if (g_pickupSavedMusicPlaybackEnabled != 0) {
                        G_MusicPlay(g_pickupSavedMusicPlaybackEnabled);
                    }
                    playerIndex = 0;
                    do {
                        flippedPlayer = Playerai_GetPlayerByIndex(world, playerIndex);
                        if (flippedPlayer != 0) {
                            priorFlipProfile = ((Shared_PlayerSettingsRecord *)(flippedPlayer->record));
#line 450
                            if (priorFlipProfile->fragTagEnabled == 0) {
                                flippedView = ((GameplayCamera *)(flippedPlayer->view));
#line 452
                                if ((flippedView != 0) && (flippedView->messageList.list.count == 0)) {
                                    FragTag_QueueAssignmentIcon(flippedView);
                                }
                                ((Shared_PlayerSettingsRecord *)(flippedPlayer->record))->fragTagEnabled = 1U;
#line 463
                                switch (g_gameSettings.counters.m_nFragTagSkin) {
                                case 0:
                                    G_SoundAt(6305, flippedPlayer->actor.position0, -1);
                                    break;
                                case 1:
                                    G_SoundAt(6505, flippedPlayer->actor.position0, -1);
                                    break;
                                case 2:
                                    G_SoundAt(6405, flippedPlayer->actor.position0, -1);
#line 472
                                    break;
                                }
                                flippedPlayer->locked = 0;
                                Actor_RequestActorState(&flippedPlayer->weapon, &flippedPlayer->weapon.behavior, 1);
                                Player_PlacePlayerAtSpawnPoint(flippedPlayer, flippedPlayer->currentItem, 0, 1);
                                Playerai_InitializePlayerHealth(flippedPlayer);
                            } else {
                                priorFlipProfile->assigned = 0;
                                ((Shared_PlayerSettingsRecord *)(flippedPlayer->record))->fragTagEnabled = 0U;
#line 482
                                Player_PlacePlayerAtSpawnPoint(flippedPlayer, flippedPlayer->currentItem, 0, 1);
                            }
                            flippedProfile = ((Shared_PlayerSettingsRecord *)(flippedPlayer->record));
#line 485
                            if (flippedProfile->fragTagEnabled != 0) {
                                case6_active_rules = &g_gameSettings.counters;
                                flippedPlayer->health = (s32) case6_active_rules->mask;
                                flippedPlayer->actor.behavior.health = (s32) case6_active_rules->mask;
                            } else {
                                if ((g_gameSettings.counters.enabled != 0) && (flippedProfile->controlMode != 0)) {
                                    flippedCharacter = flippedProfile->character;
                                    if (flippedCharacter == 11) {
                                    restoredHealth = 0x19000;
                                    } else if (flippedCharacter == 12) {
                                    restoredHealth = 0x19000;
                                    } else if (flippedCharacter == 14) {
                                    restoredHealth = 76800;
                                    } else if (flippedCharacter == 13) {
                                    restoredHealth = 76800;
                                    } else {
                                        restoredHealth = full_health(flippedPlayer);
#line 502
                                    }
                                } else {
                                    restoredHealth = ((ActorHealthDefinition *)(flippedPlayer->actor.definition))->health << 8;
#line 505
                                }
                                if ((g_gameControllerMode == 1) && Player_IsHumanSeat(flippedPlayer)) {
                                    restoredHealth += g_localPlayerProfiles[flippedPlayer->playerIndex].progress;
                                }
                                flippedPlayer->health = restoredHealth;
                                flippedPlayer->actor.behavior.health = restoredHealth;
                            }
                        }
                        playerIndex += 1;
                    } while ((s32) playerIndex < COM_SEAT_MAX);
                    g_gameSettings.counters.m_FragTagMode = 7;
                    return;
                }
                goto state_end;
            case 7:
                g_gameSettings.counters.m_FragTagFlipTimer = 0;
                goto state_end;
            }
state_end:;
        }
    }
}

static inline void Weapons_CountRelease(s16 *counter) {
    (*counter)++;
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
        if ((((Shared_PlayerSettingsRecord *)(node->record))->fragTagEnabled == 1) || (((Shared_PlayerSettingsRecord *)(node->record))->assigned == 1)) {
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
    if ((g_gameSettings.counters.m_bCTFOn != 0) && (Cinema_IsSequenceActive() == 0) && (Cinema_IsSequenceInWindow() == 0)) {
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
            case 1:
                state->m_CTFMode = 2;
                node = Weapons_FindWaitingPlayer(round);
                if (node != 0) {
                    ((Shared_PlayerSettingsRecord *)(node->record))->assigned = 0;
#line 581
                    Weapons_CountRelease(&((Shared_PlayerSettingsRecord *)(node->record))->score);
#line 582
                    g_ctfWaitingPlayerFlag = 0;
                }
                break;
            case 2:
            case 3:
                break;
            }
            if ((Player_CheckTeamPointWin((CPlayerPool *)round) != 0) && (g_gameSettings.counters.elapsed == 0)) {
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
/* The rank of the first enabled player, or 0xFF when no player is enabled. */
static inline s32 firstEnabledRank(const Shared_Game *game) {
    for (u32 slot = 0; slot < sizeof game->playerSettings / sizeof game->playerSettings[0]; slot++) {
        if (game->playerSettings[slot].enabled != 0) {
            return game->playerSettings[slot].rank;
        }
    }
    return 0xFF;
}
/* Returns 1 when a team (team rounds) or a player has reached the score limit. With a controller
   mode set, humanWon records whether the human team or a human player got there; in mode 1 a
   computer winner does not end the round. */
s32 Player_CheckScoreLimit(CPlayerPool *round) {
    Shared_Game *game;
    SharedPlayer *player;
    u32 team, i;
    u8 mode;
    if (Cinema_IsSequenceActive() || Cinema_IsSequenceInWindow()
        || (gameStatus()->mode == 0 && (gameStatus()->teams || !G_OptionToggle("g_fragTagBug")))
    ) {
        return 0;
    }
    if (gameStatus()->mode != 0) RUNNER_SCORE_WIN(gameStatus()->humanWon);
    if (gameStatus()->teams != 0) {
#if defined(VERSION_US)
        if (gameStatus()->mode == 0) {
            return 0;
        }
#endif
        team = 0xFF;
        game = currentGame();
        if (game->controllerMode != 0) {
            team = firstEnabledRank(game);
        }
        for (i = 0; (s32)i < 5; i++) {
            if (gameStatus()->mode <= gameStatus()->scores[i]) {
                mode = currentGame()->controllerMode;
                if (mode == 0) {
                    return 1;
                }
                if (i == team) {
                    gameStatus()->humanWon = 1;
                    return 1;
                }
                gameStatus()->humanWon = 0;
                if (mode != 1) {
                    return 1;
                }
            }
        }
    } else {
        for (player = (SharedPlayer *)(((CPlayerPool *)round)->m_ActiveList.head); player != 0; player = ((SharedPlayer *)(player->next))) {
#line 654
            if (gameStatus()->mode <= ((Shared_PlayerSettingsRecord *)(player->record))->score) {
#line 655
                mode = currentGame()->controllerMode;
                if (mode != 0) {
                    if (Player_IsTrialSide(player)) {
                        gameStatus()->humanWon = 1;
                        return 1;
                    }
                    gameStatus()->humanWon = 0;
                    if (mode == 1) {
                        continue;
                    }
                }
                return 1;
            }
        }
    }
    return 0;
}

/* 80225D10_5.CPP */
/* Checks accumulated opponent scores and updates the completion flag. */

extern int Player_GetPlayerIndex(CPlayerPool *,SharedPlayer *);

/* Reports whether the captures of a team reached the flag limit (none when it is 0); in a trial it records
   in humanWon whether that team is the human side's and, when it is not, keeps looking. */

/* Ends a match when its conditions are met, unless a menu or pause is up (Cinema_IsSequenceActive,
   Cinema_IsSequenceInWindow), the match is locked at 0x1C of the rules g_matchRoundCounters or the game g_matchEndingTeamWheelClose disallows
   it at 0xCC9: outside a cutscene (Menu_CountLiveNodes_PlayerUpdatefragtagselection) the time limit at 0x14 of the rules counts down by
   the frame time while Playerai_CountActivePlayers says the clock runs and ends the match when it expires (clearing
   humanWon at 0xA8 of the rules in trial kind 3); outside a cutscene a score limit reached through Player_CheckScoreLimit
   ends it while the rules' limit at 0x18 is set and 0x54 is clear; and when g_gameSettings.counters.enabled asks, it counts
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
   belongs to this view and is enabled at 0x1210, and in team games (0x24 or 0x78 of g_matchRoundCounters) a
   teammate marker through Playerai_DrawAimMarker for every other player on the viewing player's team. */

extern void *Gsky_FindScreenMessage(void *);

extern s32 Scene_FindModelIdIndex(struct Shared_World *, s32);

extern int Scene_GetIndexedModelResource(char *, s32);

extern void Geometry_QueueDirectModel(int, void *, char *, s32, s32);
extern void Geometry_PoseOwner(const void *owner);

extern void Playerai_DrawAimMarker(void *);

extern s32 g_gameLoopFrameCount;


s32 Player_CheckTotalScoreWin(CPlayerPool *root) {
    CGameStatus *state = gameStatus();
    SharedPlayer *node;
    int i, sum, skip;
    if (state->m_FragTagLimit == 0) return 0;
    node = (SharedPlayer *)(((CPlayerPool *)root)->m_ActiveList.head);
    for (; node; node = ((SharedPlayer *)(node->next))) {
        skip = Player_GetPlayerIndex(root, node);
        sum = 0;
        for (i = 0; i < COM_SEAT_MAX; i++) {
            if (i != skip) {
                sum += ((Shared_PlayerSettingsRecord *)(node->record))->deathsSpecial[i];
                if (sum >= state->m_FragTagLimit) {
                    unsigned char trialKind = currentGame()->controllerMode;
                    if (trialKind) {
                        if (Player_IsTrialSide(node)) {
                            state->humanWon = 1;
                            return 1;
                        }
                        state->humanWon = 0;
                        if (trialKind == 1) continue;
                    }
                    return 1;
                }
            }
        }
    }
    return 0;
}

s32 Player_CheckTeamPointWin(CPlayerPool *world) {
    CGameStatus *rules;
    Shared_Game *settings;
    s32 humanTeam;
    s32 team;
    s32 kind;

    rules = gameStatus();
    if (rules->otherLimit == 0) {
        return 0;
    }
    settings = currentGame();
    humanTeam = 0xFF;
    if (settings->controllerMode != 0) {
        humanTeam = firstEnabledRank(settings);
    }
    for (team = 0; team < 5; team++) {
        if (rules->counts[team] >= rules->otherLimit) {
            if (team == humanTeam) {
                rules->humanWon = 1;
                return 1;
            }
            kind = settings->controllerMode;
            rules->humanWon = 0;
            if (kind == 0) {
                return 1;
            }
        }
    }
    return 0;
}

/** Runs the frame of a mode of code/modes or of a pack boss. @return True when it decided the round. */
static bool decided_elsewhere(CPlayerPool *world) {
    return G_GameModeFrame(world) || BossMatch_Frame(world);
}

void Playerai_UpdateRoundLimits(CPlayerPool *world) {
    SharedPlayer *player;
    CGameStatus *rules;
    GameSessionState *game;
    s32 i;
    s32 active;
    s32 out;
    s32 special;

    if (Cinema_IsSequenceActive() == 0 && Cinema_IsSequenceInWindow() == 0) {
        if (decided_elsewhere(world)) {
            return;
        }
        rules = gameStatus(); RUNNER_ROUND_CLOCK(rules->timeLimit);
        if (rules->elapsed != 0 || g_gameSettings.local == 0) {
            return;
        }
        if (Menu_CountLiveNodes(&g_gameSession.match.messages.list.head) == 0 && rules->timeLimit > 0.0f && g_gameSession.simFrozen == 0) {
            if (Playerai_CountActivePlayers(world) != 0) {
                rules->timeLimit -= g_frameElapsedTime;
            }
            if (rules->timeLimit <= 0.0f && rules->elapsed == 0) {
                rules->timeLimit = 0.0f;
                if (g_gameSettings.controllerMode == 3) {
                    rules->humanWon = 0;
                }
                Playerai_EndRound(world);
            }
        }
        game = &g_gameSession.match;
        /* Boss trials have no score limit. Their win is an elimination. */
        if (rules->mode == 0 && rules->elapsed == 0 && g_gameSession.simFrozen == 0 &&
            Menu_CountLiveNodes(&game->messages.list.head) == 0 && Runner_TakeRoundEnd(RUNNER_END_WIN)) {
            rules->humanWon = 1;
            Playerai_EndRound(world);
            return;
        }
        if (Menu_CountLiveNodes(&game->messages.list.head) == 0 && Player_CheckScoreLimit(world) != 0) {
            if (rules->elapsed == 0 && g_gameSession.simFrozen == 0 && rules->mode > 0 && rules->m_bFragTagOn == 0) {
                Playerai_EndRound(world);
            }
        }
        if (g_gameSettings.counters.enabled != 0) {
            active = 0;
            out = 0;
            special = 0;
            for (i = 0; i < COM_SEAT_MAX; i++) {
                player = player_at(world, i);
                if (player != 0 && ((Shared_PlayerSettingsRecord *)(player->record))->controlMode != 0) {
                    active++;
                    if (player->health == 0) {
                        out++;
                    }
                    if (((Shared_PlayerSettingsRecord *)(player->record))->character == 14) {
                        special = 1;
                    }
                }
            }
            if (out == active) {
                if (special) {
                    if (rules->m_nTalsetLives >= 3) {
                        rules->humanWon = 1;
                        Playerai_EndRound(world);
                    }
                } else {
                    g_gameSettings.counters.humanWon = 1;
                    Playerai_EndRound(world);
                }
            }
        }
    }
}

void Playerai_StopInactivePlayerSounds(char *game) {
    SharedPlayer *actor;

    if (g_gameSettings.state == 11 || g_gameSettings.state == 8) {
        return;
    }
    actor = ((CPlayerPool *)game)->m_ActiveList.head;
#line 889
    while (actor != 0) {
        /* The camera that flies over a paused match is no intro: the loops the pause holds go on with the match. */
        const bool paused = g_gameSession.simFrozen != 0 || g_gameSession.matchPaused != 0;
        if ((Cinema_IsSequenceInWindow() != 0 && !paused) || actor->runType == 0) {
            G_SoundStop(actor->firstHandle);
#line 895
            actor->firstHandle = 0;
            G_SoundStop(actor->startupSoundNode);
#line 898
            actor->startupSoundNode = 0;
        } else if (g_gameSession.simFrozen == 0) {
            /* The players and their cameras have moved in this step. */
            Playerai_MoveAttachedSounds(actor);
            void *owner = ((void *)(actor->view));
#line 901
            s32 blocked;

            if (owner == 0) {
                blocked = 0;
            } else {
                blocked = ((GameplayCamera *)(owner))->messageList.list.count != 0;
            }
            if (blocked == 0) {
                LevelActor *base;
                s32 old_value;
                s32 new_value;
                f32 animationStep;

                base = &actor->weapon;
                old_value = actor->animationId;
                actor->weapon.flags |= 0x200;
                base->renderFlags = 16;
                base->flags = (s32)((u32)base->flags & 0xFFFDFFFFu);
                animationStep = Gobjinst_UpdateActorController(base, g_frameElapsedTime);
                if (actor->jumpCooldown <= 0.0f) {
                    Gobjinst_UpdateActorRootDisplacement((char *)base, animationStep);
                }
                new_value = actor->animationId;
                if (old_value != new_value) {
                    actor->actor.currentTrack.blending = 0;
                }
                actor->weapon.position0 = actor->actor.position0;
                actor->weapon.yaw = actor->actor.yaw;
                actor->weapon.model = actor->actor.model;
                actor->weapon.rotation = actor->actor.rotation;
                actor->weapon.flags &= ~0x200;
            }
        }
        actor = actor->next;
#line 937
    }
}

void Playerai_UpdateViewModelBounds(void *game, void *view) {
    void *node;

    node = ((CPlayerPool *)game)->m_ActiveList.head;
#line 944
    if (node != 0) {
        do {
            void *owner;

            owner = ((void *)(((SharedPlayer *)(node))->view));
#line 949
            if (owner != 0) {
                if (owner == view) {
                    void *actor;

                    actor = &((SharedPlayer *)(node))->weapon;
                    if (((GameplayCamera *)(owner))->bobSuppressed == 0) {
                        if (((LevelActor *)(actor))->flags & 0x40000) {
                            void *resource;

                            resource = Cache_RequestResource(
                                0, ((LevelActor *)(actor))->resource,
                                ((LevelActor *)(actor))->resource,
                                ((LevelActor *)(actor))->resourceFlags,
                                4, 0, 0, g_playerModelResourceTag, 1);
                            if (resource != 0) {
                                Gobjinst_UpdateModelBounds(actor, GetPackSection(((void *)(*(void **)resource)), 0));
                                Cache_UnlockResource(0, resource);
#line 981
                            }
                        }
                    } else {
                        goto generic;
                    }
                } else if (owner != 0) {
generic:
                    if (((SharedPlayer *)(node))->actor.flags & 0x40000) {
                        void *resource;

                        resource = Cache_RequestResource(
                            0, ((SharedPlayer *)(node))->actor.resource,
                            ((SharedPlayer *)(node))->actor.resource,
                            ((SharedPlayer *)(node))->actor.resourceFlags,
                            4, 0, 0, g_playerModelResourceTag, 1);
                        if (resource != 0) {
                            Gobjinst_UpdateModelBounds(node, GetPackSection(((void *)(*(void **)resource)), 0));
                            Cache_UnlockResource(0, resource);
#line 999
                        }
                    }
                }
            }
            node = ((void *)(((SharedPlayer *)(node))->next));
#line 1004
        } while (node != 0);
    }
}

void Playerai_DrawPlayerModelsForView(CPlayerPool *game, void *view) {
    SharedPlayer *player;
    CGameStatus *match;
    s32 team;
    s32 zoomed;
    s32 model;

    match = gameStatus();
    team = -1;
    if (match->teams != 0 || match->m_bCTFOn != 0) {
        team = (((Shared_PlayerSettingsRecord *)(((SharedPlayer *) Gsky_FindScreenMessage(view))->record)))->rank;
    }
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
                Geometry_QueueDirectModel(Scene_GetIndexedModelResource(&g_world, model), (char *)&((SharedPlayer *)player)->markerTransform, &g_defaultParticleLighting, 0, -1);
                Geometry_PoseOwner(NULL);
            }
        }
        if (player->view != 0 && player->marker != 0 && player->view == view) {
            Weaponai_DrawRedMarkerQuad((char *)&((SharedPlayer *)player)->weapon, (char *)&((SharedPlayer *)player)->weapon.behavior);
        }
        if ((match->teams != 0 || match->m_bCTFOn != 0)
            && (((Shared_PlayerSettingsRecord *)(player->record)))->rank == team && Gsky_FindScreenMessage(view) != player) {
            Playerai_DrawAimMarker(player);
        }
    }
    Geometry_FlushModelBatch();
}

void Player_DrawMatchCountdown(void *unusedPlayer, const GameplayCamera *view) {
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
    if ((g_gameSession.simFrozen != 0 || g_gameSession.matchPaused != 0) && !PauseShowsHud(UI_ScreenTop(UI_LAYER_MENU))) {
        return;
    }

    position = g_matchRoundCounters.timeLimit * g_playerMatchCountdownTimeScale;
    x = (f32)(s32)(position * g_playerMatchCountdownDigitScales[0]);
    position -= x * g_playerMatchCountdownDigitScales[1];
    if ((x < g_playerMatchCountdownDigitLimit) && (position < g_playerMatchCountdownFractionLimit) &&
        ((g_gameLoopFrameCount % 15U) < 5U)) {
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
            Graphu64_NormalizeVec3(&delta);
            changed = 1;
            if (g_playerForceMarkerMaximumDistance < distance) {
                force = g_playerForceMarkerStrength / distance;
                if (frameStep < one) force *= frameStep;
                if (player->zoomMode == 0) force = -force;
                direction = body->inst.velocity;
                Graphu64_NormalizeVec3(&direction);
                dot = delta.x * direction.x + delta.y * direction.y;
                dot += delta.z * direction.z;
                if (dot < zero) dot = -dot;
                dot += one;
                dot *= g_playerForceMarkerProjectionScale;
                force *= dot;
                Graphu64_ScaleVector(&delta, &delta, force);
            }
            Graphu64_AddVec3(&body->inst.velocity, &body->inst.velocity, &delta);
        }
        player = ((SharedPlayer *)(player->next));
#line 1187
    } while (player != 0);
    }
    if (changed != 0) {
        delta = body->inst.velocity;
        Graphu64_NormalizeVec3(&delta);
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
