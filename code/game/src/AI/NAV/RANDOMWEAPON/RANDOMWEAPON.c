#include "include_asm.h"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/S2.H"
#include "TYPES.H"
#include "COMMON/NAVIGATION_ACTOR_SEARCH_VIEWS.H"
#include "COMMON/SELF.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "AI/NAV/RANDOMWEAPON/RANDOMWEAPON.H"

extern int Nav_HoldPinnedWeapon(void *brain);

void Nav_RequestRandomArmedWeapon(void *brain) {
    AiController *controller = brain;
    s32 chosenWeapon;

    if (Nav_HoldPinnedWeapon(brain)) {
        return;
    }
    if ((Graphu64_NextRandom() % 100) < 21) {
        do {
            chosenWeapon = Weapon_PickRandomArmedWeapon(((void *)(controller->player)));
#line 16
        } while (chosenWeapon >= 16);
        (((SharedPlayer *)(controller->player)))->requestedWeapon = (s16)chosenWeapon;
#line 18
        if (chosenWeapon != (((SharedPlayer *)(controller->player)))->selectedWeapon) {
#line 19
            controller->actionDelay = 0;
        }
    }
}

#if defined(VERSION_EU_X)
unsigned int func_80210198_eu_padding_10D98[2] = {
    0xAE020318, 0x8E020064,
};
#endif
