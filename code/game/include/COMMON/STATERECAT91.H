#ifndef COMMON_STATERECAT91_H
#define COMMON_STATERECAT91_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
struct WeaponUnlockProfileView;
struct WeaponUnlockProfileView {
    char p[120];
    u8 present;
    char p2[6];
    s8 profileIndex;
    char p3[17];
    u8 locked;
};

struct PresetRow;
typedef struct PresetRow PresetRow;

struct Preset;
/* One stage preset, 42 bytes of the preset pack. A byte that means one thing in a race and another in a score mode
 * keeps both names. */
struct Preset {
    u8 recorded; /* 0x0 */
    u8 header[4]; /* 0x1 */
    u8 opponents[7][4]; /* 0x5 */
    union {
        u8 laps; /* 0x21 */
        u8 score;
    };
    union {
        u8 targetCount; /* 0x22 */
        u8 limit;
    };
    union {
        u8 rounds; /* 0x23 */
        u8 other;
    };
    union {
        u8 timeLimit; /* 0x24 */
        u8 time;
    };
    u8 tail[3]; /* 0x25 */
    u8 lives; /* 0x28: the lives of a stage, the laps of a course */
    u8 last; /* 0x29 */
};
_Static_assert(sizeof(struct Preset) == 42, "preset record");

struct Preset;
typedef struct Preset Preset;

struct PresetRow;
struct PresetRow {
    Preset presets[20];
};

struct PresetTable;

struct WeaponUnlockPlayerView;
struct WeaponUnlockProfileView;



struct PresetTable;
typedef struct PresetTable PresetTable;

struct WeaponUnlockProfileView;
typedef struct WeaponUnlockProfileView WeaponUnlockProfileView;

struct PlayerLoadoutSelectionView;

struct WeaponUnlockPlayerView;
typedef struct WeaponUnlockPlayerView WeaponUnlockPlayerView;

struct PlayerLoadoutSelectionView;
typedef struct PlayerLoadoutSelectionView PlayerLoadoutSelectionView;


#include "WEAPONS/PLAYER_INVENTORY.H"
#if defined(__has_include)
#endif
#endif
