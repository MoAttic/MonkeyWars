#include <stdint.h>
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_actor_state_entry_CE060_us_rev1.c */
extern char Turret_Setup_DEATH_Address[];
extern char Turret_Code_DEATH_Address[];
#line 5
uintptr_t g_LibultraEncodedWordsBlock4[3] = {
    0x00000040, (uintptr_t)Turret_Setup_DEATH_Address, (uintptr_t)Turret_Code_DEATH_Address,
};
#line 8
#endif
