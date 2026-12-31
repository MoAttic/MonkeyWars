#include "include_asm.h"
#include "COMMON/LONE/CONTROLLER_RUMBLE_POOL.H"
#include "COMMON/PAKQUEUESTATE.H"
#include "COMMON/SHARED_WORLDFUNC.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/WORLD.H"
#include "COMMON/ACTORRECAT5E0.H"
#include "RENDER/ACTOR_LIST_AND_RANDOM_CURVE.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "RENDER/UPDATEFADETRANSITION.H"
#include "RENDER/CONTROL_CYCLEACTORSNAPSHOTMODE.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/MENURECAT20V1.H"
#include "COMMON/GAME_SYSTEM_CALLS.H"

/* 80263760_8.CPP */
extern void Rumble_FreeAllPoolNodes(s32 *);

/* Advances the replay mode: when replays are possible (IsModeThirteen, g_sessionOptionResetMode and the handle table) it
 * cycles the mode 0 -> 1 -> 2 -> 0, snapshots the actors and records the camera target, promoting mode 1
 * to 2 when the player's target changed or the player is in states 0x16 to 0x21 and recording the player's
 * target instead; otherwise the mode is cleared. An active mode arms the 240-frame timer. */


extern void *Playerai_GetFirstPlayer(void *);

/** Return the global word at g_controllerActorSnapshotSavedActorId. */

/** Clear the global word at VRAM 0x8010FC40. */

/* Restores every actor from the global replay table: copies its 0x70-byte block back to 0x5E0 and, when
 * the table's mode is 1, also restores its position, its value at 0x6C and its identifier resolved from the
 * saved handle through Scene_GetModelSectionTwoRecord. Adapted from the snapshot writer Control_SaveActorSnapshot, reading both tables
 * through local pointers and re-taking the actor list address in the loop increment. */

extern u32 Scene_GetModelSectionTwoIndex(Shared_World *table, void *id);

const float k_ControlCycleactorsnapshotmodeEncodedWords[3] = {
    1.0f, 1.0f, 0.003921569f,
};
void Control_SetProfileMode(ControllerProfile *slot, s32 profileMode) {
    slot->mode = profileMode;
    if (profileMode == 0) {
        Control_ResetControllerPak(slot);
    }
}

void Control_ResetControllerProfiles(void) {
    ControllerProfile *slot;
    s32 i;

    i = 0;
    slot = g_controllerProfiles;
    do {
        Control_ResetControllerPak(slot);
        i += 1;
        slot += 1;
    } while (i < IN_PLAYERS);
}

void Control_SetControllerMode(s32 a) {
    ControllerProfile *slot;
    s32 i;

    i = 0;
    slot = g_controllerProfiles;
    do {
        slot->mode = a;
        if (a == 0) {
            Control_ResetControllerPak(slot);
        }
        i += 1;
        slot += 1;
    } while (i < IN_PLAYERS);
    if (a == 0) {
        Rumble_FreeAllPoolNodes((s32 *)&g_controllerRumblePool);
    }
}

/* The players a snapshot holds. */
enum { CONTROL_SNAPSHOT_PLAYERS = sizeof g_controllerActorSnapshot.blocks / sizeof g_controllerActorSnapshot.blocks[0] };

/* The setup of every controller port is kept while the pause menu is open. */
enum { CONTROL_PORTS = sizeof g_controllerProfiles / sizeof g_controllerProfiles[0] };
_Static_assert(sizeof g_controllerSnapshotProfileValues / sizeof g_controllerSnapshotProfileValues[0] == CONTROL_PORTS,
               "one saved mode for each controller port");

/** Keeps the mode of every controller port, then resets the pads, which clears the modes. */
void Control_SaveControllerSetup(void) {
    for (s32 port = 0; port < CONTROL_PORTS; port++) {
        g_controllerSnapshotProfileValues[port] = g_controllerProfiles[port].mode;
    }
    Rumble_FreeAllPoolNodes((s32 *)&g_controllerRumblePool);
    Control_ResetControllerProfiles();
    g_controllerSetupSaved = 1;
}

/** Resets the pads and gives every controller port the mode Control_SaveControllerSetup kept for it. */
void Control_RestoreControllerSetup(void) {
    if (g_controllerSetupSaved != 0) {
        Control_ResetControllerProfiles();
        for (s32 port = 0; port < CONTROL_PORTS; port++) {
            g_controllerProfiles[port].mode = g_controllerSnapshotProfileValues[port];
        }
        Rumble_FreeAllPoolNodes((s32 *)&g_controllerRumblePool);
        g_controllerSetupSaved = 0;
    }
}

void Control_ClearMenuControlFlag(void) {
    g_controlMenuControlFlag = 0;
}

void Control_SetMenuControlFlag(void) {
    g_controlMenuControlFlag = 1;
}

/* Whether the player no longer holds the item of the replay, or is in an action a replay cannot start from. */
static bool player_left_snapshot(const SharedPlayer *player) {
    return g_world.selectionValues[0] != player->currentItem || (u16)(player->actionState - 22) < 12;
}

void Control_CycleActorSnapshotMode(void) {
    Snapshot *snapshot;
    void *player;
    s32 enabled;
    Shared_Game *options;

    enabled = IsModeThirteen() != 0;
    snapshot = &g_controllerActorSnapshot;
    if (g_sessionOptionResetMode == 0) {
        enabled = 0;
    }
    if (enabled) {
        switch (snapshot->mode) {
        case 0:
            snapshot->mode = 1;
            break;
        case 1:
            snapshot->mode = 2;
            break;
        case 2:
        default:
            snapshot->mode = 0;
            break;
        }
        Control_SaveActorSnapshot();
        snapshot->savedActorId = g_world.selectionValues[0];
        options = &g_gameSettings;
        if (options->local == 0) {
            player = Playerai_GetFirstPlayer(&g_gameSession.menu[0]);
            if (player != 0) {
                if (snapshot->mode == 1 && player_left_snapshot(player)) {
                    snapshot->mode = 2;
                }
                snapshot->savedActorId = ((SharedPlayer *)player)->currentItem;
            }
        }
    } else {
        snapshot->mode = 0;
    }
    if (snapshot->mode != 0) {
        snapshot->countdown = (s32)lround(4.0 / g_tickSeconds); /* four seconds of ticks */
        snapshot->active = 1;
    } else {
        snapshot->countdown = 0;
        snapshot->active = 0;
    }
}

void Control_ResetActorSnapshot(void) {
    g_controllerActorSnapshot.active = 0;
    g_controllerActorSnapshot.mode = 0;
    g_controllerActorSnapshot.countdown = 0;
}

s32 Control_GetSnapshotActorId(void) {
    return g_controllerActorSnapshot.savedActorId;
}

int Control_IsSnapshotActive(void) {
    return g_controllerActorSnapshot.active;
}

void Control_DeactivateActorSnapshot(void) {
    g_controllerActorSnapshot.active = 0;
}

void Control_RestoreActorSnapshot(void) {
    s32 i;
    SharedPlayer *actor;
    Snapshot *snapshot;
    CPlayerPool *list;

    list = &g_gameSession.menu[0];
    snapshot = &g_controllerActorSnapshot;
    for (i = 0; i < list->count && i < CONTROL_SNAPSHOT_PLAYERS; i++, list = &g_gameSession.menu[0]) {
        actor = &((SharedPlayer *)(list->m_Players))[i];
#line 227
        __builtin_memcpy(&actor->slot, &snapshot->blocks[i], sizeof(Block70));
        if (snapshot->mode == 1) {
            actor->actor.position0 = *(CVector3 *)&snapshot->positions[i];
            actor->actor.yaw = snapshot->values[i];
            actor->actor.model = Scene_GetModelSectionTwoRecord(&g_world, snapshot->handles[i]);
        }
    }
}

void Control_TickSnapshotCountdown(void) {
    Snapshot *p = &g_controllerActorSnapshot;
    s32 v = p->countdown;
    if (v != 0) {
        v = v - 1;
        p->countdown = v;
        if (v == 0) {
            p->mode = 0;
        }
    }
}

void Control_SaveActorSnapshot(void) {
    s32 i;
    SharedPlayer *actor;
    Snapshot *snapshot;
    CPlayerPool *list;

    list = &g_gameSession.menu[0];
    snapshot = &g_controllerActorSnapshot;
    for (i = 0; i < list->count && i < CONTROL_SNAPSHOT_PLAYERS; i++) {
        actor = &((SharedPlayer *)(list->m_Players))[i];
#line 258
        __builtin_memcpy(&snapshot->blocks[i], &actor->slot, sizeof(Block70));
        snapshot->positions[i] = *(Triple *)&actor->actor.position0;
        snapshot->values[i] = actor->actor.yaw;
        snapshot->handles[i] = (s32)Scene_GetModelSectionTwoIndex(&g_world, actor->actor.model);
        list = &g_gameSession.menu[0];
    }
}

/** Initialize a three-word record with a value and two zero words. */
void Control_InitializeCurvePlayer(SampledEffectCurveState *record, void *curve) {
    record->curve = curve;
    record->time = 0.0f;
    record->value = 0.0f;
}

s32 Control_AdvanceEffectCurve(void *curvePlayer) {
    SampledEffectCurveState *player = curvePlayer;
    f32 advancedTime;
    f32 remainingTime;
    s32 type;
    SampledCurve *curve;

    curve = ((SampledCurve *)(player->curve));
#line 281
    type = curve->type;
    switch (type) {
    case 0: {
        f32 divisor = (f32)(1.0 / g_tickSeconds); /* ticks in a second */
        advancedTime = player->time + (g_controllerEffectTimeAdvanceScale.value / divisor);
        player->time = advancedTime;
        if (curve->length <= advancedTime) {
            return 1;
        }
        goto block_7;
    }
    case 1: {
        RandomCurve *random = (void *)curve;
        f32 divisor = (f32)(1.0 / g_tickSeconds); /* ticks in a second */
        remainingTime = player->time - (g_controllerEffectTimeRetreatScale.value / divisor);
        player->time = remainingTime;
        if (remainingTime <= 0.0f) {
            player->time =
                remainingTime + random->period;
            player->value = Graphu64_RandomBetween(
                (f32)random->minimum * g_controllerEffectRandomRangeScale.value,
                (f32)random->maximum * g_controllerEffectRandomRangeScale.value);
        }
        goto block_7;
    }
    default:
block_7:
        return 0;
    }
}

/* Samples a curve at the player's time: a byte-sample curve (type 0) indexes its samples by time times 16 over the curve length and scales the byte to 0..1, a constant curve (type 1) returns the player's value, and any other type yields zero. */

float Control_SampleEffectCurve(SampledEffectCurveState *p) {
    SampledCurve *c = ((SampledCurve *)(p->curve));
#line 316

    switch (c->type) {
    case 0: {
        /* A finished curve holds its last sample. One without a length, or a time that is no number, has none. */
        if (!(c->length > 0.0f)) {
            return 0.0f;
        }
        const f32 position = p->time * 16.0f / c->length;
        const int last = (int)(sizeof c->samples / sizeof c->samples[0]) - 1;
        int index = 0;
        if (position > 0.0f)
            index = position < (f32)last ? (int)position : last;
        return (f32)c->samples[index] * (1.0f / 255.0f);
    }
    case 1:
        return p->value;
    default:
        break;
    }
    return 0.0f;
}

#if defined(VERSION_US)
unsigned int k_ControlCycleactorsnapshotmodeEncodedWordsBlock1[1] = {
    0x00009666,
};
#endif

#if defined(VERSION_EU)
unsigned int func_80264EE0_de_padding_65B1C[1] = {
    0x00000000,
};
#endif

/* 800C9400.CPP */
