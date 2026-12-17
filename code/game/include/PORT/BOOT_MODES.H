#ifndef PORT_BOOT_MODES_H
#define PORT_BOOT_MODES_H

/* The session modes of the cartridge's boot, named once. The cartridge has no table of them: each mode's own handler
 * names the mode it hands over to (SetN64_HandleMode7Transition passes 9 and 8), so the port's two readers of the
 * order (SetN64_SkipBootSequence and SetN64_AdvanceBootOnPress) take it from here. */
enum {
    BOOT_MODE_PAK_PROBE = 0,
    BOOT_MODE_FIRST_LOGO = 1,
    BOOT_MODE_LEGAL = 2,
    BOOT_MODE_MEMORY_NOTICE = 3,
    BOOT_MODE_SECOND_LOGO = 4,
    BOOT_MODE_FIRST_CINEMATIC = 5,
    BOOT_MODE_INTERMISSION = 7,
    BOOT_MODE_TITLE = 8,
    BOOT_MODE_LAST_CINEMATIC = 9,
    BOOT_MODE_TRANSITION = 20
};

/* A mode the boot runs before the title is up, the title's own intro cinematics included. */
static inline int Boot_ModeIsIntro(int mode)
{
    return mode >= BOOT_MODE_PAK_PROBE && mode <= BOOT_MODE_LAST_CINEMATIC;
}

/* The mode a press leaves this one for, or -1 when the mode is no boot step. memory_notice: the 8 MB expansion's
 * notice follows the first logo. */
static inline int Boot_ModeAfter(int mode, int memory_notice)
{
    switch (mode) {
    case BOOT_MODE_PAK_PROBE: return BOOT_MODE_FIRST_LOGO;
    case BOOT_MODE_FIRST_LOGO: return memory_notice ? BOOT_MODE_MEMORY_NOTICE : BOOT_MODE_SECOND_LOGO;
    case BOOT_MODE_LEGAL: return BOOT_MODE_FIRST_CINEMATIC;
    case BOOT_MODE_MEMORY_NOTICE: return BOOT_MODE_SECOND_LOGO;
    case BOOT_MODE_SECOND_LOGO: return BOOT_MODE_TITLE;
    case BOOT_MODE_FIRST_CINEMATIC: return BOOT_MODE_INTERMISSION;
    case BOOT_MODE_INTERMISSION: return BOOT_MODE_LAST_CINEMATIC;
    case BOOT_MODE_LAST_CINEMATIC: return BOOT_MODE_TITLE;
    default: return -1;
    }
}

#endif
