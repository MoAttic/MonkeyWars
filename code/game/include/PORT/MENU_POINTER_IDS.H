#ifndef PORT_MENU_POINTER_IDS_H
#define PORT_MENU_POINTER_IDS_H
/* The archive node ids the native pointer addresses that the game never names itself, one set per cartridge. Each id
 * was read from that cartridge's menu archive (ROM 0x200000) and tests/menu_pointer_ids checks every set against the
 * five ROMs. The sets share nothing by arithmetic: a cartridge numbers its nodes in its own order, and the sets for
 * the US, US rev A and EU cartridges are equal because those archives are.
 *   skin_cue      the left panel's skin cue image on the character screen (7)
 *   default_cue   the default equipment cue image on the equipment screen (8)
 *   rank_image    the two images of a bot row on the bot screen (23) that show the rank, rank_frame the second */
typedef struct MenuPointerIds {
    short skin_cue, default_cue, rank_image, rank_frame;
} MenuPointerIds;

#define MENU_POINTER_IDS_US {171, 233, 912, 913}
#define MENU_POINTER_IDS_EU_X {175, 237, 916, 917}
#define MENU_POINTER_IDS_DE {169, 231, 906, 907}

#if defined(VERSION_EU_X)
#define MENU_POINTER_IDS_RUNNING MENU_POINTER_IDS_EU_X
#elif defined(VERSION_DE)
#define MENU_POINTER_IDS_RUNNING MENU_POINTER_IDS_DE
#elif defined(VERSION_US) || defined(VERSION_US_REV1) || defined(VERSION_EU)
#define MENU_POINTER_IDS_RUNNING MENU_POINTER_IDS_US
#endif
#endif
