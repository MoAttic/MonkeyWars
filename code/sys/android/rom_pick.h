/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef ROM_PICK_H
#define ROM_PICK_H
/* First-run and in-place upgrade ROM selection on Android. The file comes from the system document
 * picker (SAF via SDL_ShowOpenFileDialog), is copied into app-private storage, verified by the
 * installer module, and has sprite 507 (Frag Tag monkey face) extracted as the launcher/welcome
 * icon. Saves, paks and settings are preserved across upgrades. Zero copyrighted art ships in APK. */
#include "packaging/native/inst.h"
#include <SDL3/SDL.h>
#include <stdbool.h>

typedef enum {
    ROM_PICK_NONE,    /* no ROM yet, nothing asked */
    ROM_PICK_WAITING, /* the picker is open */
    ROM_PICK_READY,   /* a supported ROM is stored in app storage */
    ROM_PICK_REJECTED /* the last pick was not a supported ROM; the picker may be opened again */
} RomPickState;

typedef struct {
    RomPickState state;
    InstRomClass kind;      /* class of the last identified file */
    bool existing_install;  /* existing base or packs install detected in app storage */
    bool upgraded_in_place; /* true after an existing install was upgraded preserving saves/config */
    bool has_icon;          /* true once extracted monkey face icon exists at icon_path */
    char user[INST_PATH];   /* canonical app-private user tree */
    char path[INST_PATH];   /* verified base pack cartridge */
    char icon_path[INST_PATH]; /* extracted monkey face sprite 507 PNG in app storage */
    char message[256];
} RomPick;

/* storage: app-private directory (no trailing slash). Detects existing installs (base or packs)
 * and verifies user/base through the shared installer. */
bool RomPick_Init(RomPick *pick, const InstGame *game, const char *storage);
/* Opens the document picker over window; the result is applied by RomPick_Poll on the caller's thread. */
bool RomPick_Open(RomPick *pick, SDL_Window *window);
/* Starts an in-place upgrade of an existing install via the document picker, preserving saves and settings. */
bool RomPick_Upgrade(RomPick *pick, SDL_Window *window);
/* Copies, identifies and extracts a finished pick (and extracts sprite 507 icon). Call every frame. */
void RomPick_Poll(RomPick *pick, const InstGame *game);
#endif
