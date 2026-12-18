#include "include_asm.h"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/S2.H"
#include "TYPES.H"
#include "COMMON/NAVIGATION_ACTOR_SEARCH_VIEWS.H"
#include "COMMON/SELF.H"

extern int Nav_HoldPinnedWeapon(void *brain);

void Nav_RequestRandomArmedWeapon(void *brain) {
    AiController *controller = brain;
    s32 chosenWeapon;

    if (Nav_HoldPinnedWeapon(brain)) {
        return;
    }
    if ((Graphu64_NextRandom() % 100) < 21) {
        do {
#if __SIZEOF_POINTER__ > 4
            chosenWeapon = Weapon_PickRandomArmedWeapon(GUEST_GET(controller->player, void *));
#else
#line 15
            chosenWeapon = Weapon_PickRandomArmedWeapon(controller->player);
#endif
#line 16
        } while (chosenWeapon >= 16);
#if __SIZEOF_POINTER__ > 4
        (GUEST_GET(controller->player, Shared_ActorView *))->nextWeapon = chosenWeapon;
#else
#line 17
        ((Shared_ActorView *)controller->player)->nextWeapon = chosenWeapon;
#endif
#line 18
#if __SIZEOF_POINTER__ > 4
        if (chosenWeapon != (GUEST_GET(controller->player, Shared_ActorView *))->selectedAction) {
#else
#line 18
        if (chosenWeapon != ((Shared_ActorView *)controller->player)->selectedAction) {
#endif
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
