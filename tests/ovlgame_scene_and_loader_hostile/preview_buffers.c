/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The buffers the preview loads copy into, at the sizes of the game's own, apart from any game
 * header. */
char g_worldSnapshotNoteData[22528];
char g_sceneCollisionStorage[0x5000];
const char g_loadSavePersistentData[26] = "persistent";
char g_gamePersistentData[26] = "persistent";
