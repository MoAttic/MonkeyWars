#ifndef MENU_MENU_BUILD_STATE_H
#define MENU_MENU_BUILD_STATE_H
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "MENU/BUILD/NATIVE.H"
#include <stdint.h>

typedef struct MenuBuildState MenuBuildState;
typedef struct MenuBuildEntry MenuBuildEntry;

/* A live menu entry built from one item; `extra` points at its private block. */
struct MenuBuildEntry {
    s32 index;
    s16 type;
    u16 reserved06;
    u32 flags;
    s16 x, y;
    u8 red, green, blue, alpha;
    intptr_t resource;
    MenuBuildItem *definition;
    s32 selection;
    void *extra;
    void *menu;
};

/* The menu block: this header, then `count` entries, then the private blocks of the entries that need one. */
struct MenuBuildState {
    s16 selected;
    s16 x, y;
    u16 reserved06;
    void *allocation;
    MenuBuildEntry *entries;
    s32 count;
    MenuBuildDefinition *definition;
    intptr_t value18;
    struct SharedPlayer *selectionPlayer;
    struct ControllerProfile *input;
    intptr_t value24;
    s16 state;
    u16 ownerSlot;
    f32 fade;
    f32 openA;
    f32 openB;
    s32 shadowEnabled;
    s32 shadowClearRequest;
    void *context;
    void *owner;
    Vtx_t vertices[2][8];
    s32 pulseCounter;
    s32 pulseStep;
    void *prev;
    void *next;
};
#endif
