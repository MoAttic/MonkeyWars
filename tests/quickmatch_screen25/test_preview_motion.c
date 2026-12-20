/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Arena previews spawn moving actors. Their dispatch table is data, but both entries are callbacks. */
#include <assert.h>
#include "TYPES.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "RENDER/MOVINGAI.H"

MovingActorGameFlagView g_motionVisibilitySettings;
s32 g_movingMotionDispatchTable, g_movingCallbackRomEntry, g_triggeredVariantDrawRomEntry;
static s32 sequence;

s32 Cinema_GetSequenceRequest(void) { return sequence; }

unsigned int n64c_guest_word(const void *host)
{
    assert(host == &g_movingMotionDispatchTable);
    return 1;
}

unsigned int n64c_callback_register(void (*fn)(void))
{
    if (fn == (void (*)(void))&g_movingCallbackRomEntry) return 2;
    assert(fn == (void (*)(void))&g_triggeredVariantDrawRomEntry);
    return 3;
}

int main(void)
{
    LevelActor actor = {0};
    ActorMotionState motion = {0};
    MovingAI_InitializeMotionDispatch(&actor, &motion);
    assert(motion.table.gword == 1 && motion.update.gword == 2 && !motion.secondaryUpdate.gword);
    actor.type = 1107;
    MovingAI_InitializeMotionDispatch(&actor, &motion);
    assert(!motion.secondaryUpdate.gword);
    sequence = 111;
    MovingAI_InitializeMotionDispatch(&actor, &motion);
    assert(motion.secondaryUpdate.gword == 3);
    return 0;
}
