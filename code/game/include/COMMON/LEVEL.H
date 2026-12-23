#ifndef COMMON_LEVEL_H
#define COMMON_LEVEL_H
#include "TYPES.H"
struct ItemOvlSceneDispatchSelectedEntityKinds;
typedef struct ItemOvlSceneDispatchSelectedEntityKinds ItemOvlSceneDispatchSelectedEntityKinds;



struct ItemOvlSceneDispatchSelectedEntityKinds;
struct ItemOvlSceneDispatchSelectedEntityKinds {
    char pad0[0x11];
    u8 kind;
    char pad12[2];
};

/* One placed item of a level: its flag, kind and index bytes. The level keeps two arrays of them. */
struct LevelItem {
    u8 header[0xF];
    u8 flag; /* 0xF */
    u8 state10;
    u8 kind; /* 0x11 */
    u8 state12;
    u8 index; /* 0x13 */
};
typedef struct LevelItem LevelItem;

struct Level;

struct Level;
typedef struct Level Level;

#if defined(__has_include)
#endif
#endif
