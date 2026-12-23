#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_PAK_MENU_H
#define COMMON_PAK_MENU_H
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
/* Controller Pak menu items are 0x28-byte records. */
struct MenuBuildState;
void Snapshot_MarkSaveNotes(struct MenuBuildState *menu);
#if defined(__has_include)
#endif
#endif
