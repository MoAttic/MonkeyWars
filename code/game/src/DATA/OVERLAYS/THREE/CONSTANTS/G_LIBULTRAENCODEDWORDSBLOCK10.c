#include <stdint.h>
#include "DATA/OVL1_C/NAVIGATION_CALLBACK_ADDRESS.H"
#include "DATA/ACTOR_STATE_CALLBACKS/ACTOR_STATE_CALLBACK_LABELS.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: data/unresolved/800CCC44 */
#line 6
uintptr_t g_LibultraEncodedWordsBlock10[3] = {
    (uintptr_t)Nav_CollectEnemyTargets, (uintptr_t)Target_UpdateTargetSelection, (uintptr_t)Nav_SelectPlayerState,
};
#line 9
#endif
