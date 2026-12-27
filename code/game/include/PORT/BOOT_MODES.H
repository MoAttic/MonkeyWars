#ifndef PORT_BOOT_MODES_H
#define PORT_BOOT_MODES_H

/* The session modes of the cartridge's boot, named once. The cartridge has no table of them: each mode's own handler
 * names the mode it hands over to (Session_HandleMode7Transition passes 9 and 8), so the port's two readers of the
 * order (SkipBootSequence and AdvanceBootOnPress) take it from here. Mode 6 does nothing on the cartridge: the port shows
 * its notice in it, before the first logo. */
enum {
    BOOT_MODE_PAK_PROBE = 0,
    BOOT_MODE_FIRST_LOGO = 1,
    BOOT_MODE_LEGAL = 2,
    BOOT_MODE_MEMORY_NOTICE = 3,
    BOOT_MODE_SECOND_LOGO = 4,
    BOOT_MODE_FIRST_CINEMATIC = 5,
    BOOT_MODE_PORT_NOTICE = 6,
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

/* The screen image resources of the two logo boot screens. */
#define BOOT_IMAGE_FIRST_LOGO 904
#define BOOT_IMAGE_SECOND_LOGO 905
/* The picture of a boot screen has no image resource of its own: its picture is the reference viewport. */
#define BOOT_IMAGE_NONE (-1)

/* A boot screen drawn as one picture: the first and second logo, the legal text, the expansion notice and the
 * intermission picture. The frame
 * draw of every session mode asks this one question and draws such a mode in the contain frame of its picture. */
static inline int Boot_ModeIsFramed(int mode)
{
    return mode == BOOT_MODE_FIRST_LOGO || mode == BOOT_MODE_LEGAL || mode == BOOT_MODE_MEMORY_NOTICE ||
           mode == BOOT_MODE_SECOND_LOGO || mode == BOOT_MODE_INTERMISSION;
}

/* The image resource whose intrinsic aspect a framed boot screen keeps, or BOOT_IMAGE_NONE when the screen is text or a
 * model laid out on the reference viewport and keeps the reference aspect. */
static inline int Boot_ModeImage(int mode)
{
    switch (mode) {
    case BOOT_MODE_FIRST_LOGO: return BOOT_IMAGE_FIRST_LOGO;
    case BOOT_MODE_SECOND_LOGO: return BOOT_IMAGE_SECOND_LOGO;
    default: return BOOT_IMAGE_NONE;
    }
}

/* The mode a press leaves this one for, or -1 when the mode is no boot step. memory_notice: the 8 MB expansion's
 * notice follows the first logo. */
static inline int Boot_ModeAfter(int mode, int memory_notice)
{
    switch (mode) {
    case BOOT_MODE_PAK_PROBE: return BOOT_MODE_PORT_NOTICE;
    case BOOT_MODE_PORT_NOTICE: return BOOT_MODE_FIRST_LOGO;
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
