#ifndef MENU_BUILD_DEFINITION_ROWS_H
#define MENU_BUILD_DEFINITION_ROWS_H
#include <stdint.h>

/* The menu build rows of the paged menu data tables, with a full pointer wide field wherever the row holds a callback.
   Item rows and definition rows keep the field order of the cartridge records in MENU/BUILD/DEFINITION_DATA.H.
   The items field of a definition row is a cartridge address word, not a pointer, so it stays 32 bits wide. */
typedef struct MenuBuildItemRow {
    short type;
    unsigned short reserved02;
    unsigned int flags;
    short x;
    short y;
    unsigned char red;
    unsigned char green;
    unsigned char blue;
    unsigned char alpha;
    int resource;
    uintptr_t resourceCallback;
    uintptr_t callback;
    uintptr_t initializeCallback;
    unsigned int parameter;
} MenuBuildItemRow;

typedef struct MenuBuildDefinitionRow {
    unsigned int items;
    short count;
    unsigned short reserved06;
    uintptr_t initializeCallback;
    uintptr_t callback1;
    uintptr_t callback2;
    uintptr_t callback3;
    short x;
    short y;
    short kind;
    unsigned short reserved1E;
    int value;
} MenuBuildDefinitionRow;
#endif
