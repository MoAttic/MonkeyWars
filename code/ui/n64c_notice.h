/* SPDX-License-Identifier: GPL-3.0-or-later */
/* One line of host news for the game's main menu (an update notice). The host sets it from any thread. The frame loop
 * reads it and draws it only while the game's main menu is up and the options screen is closed. Nothing here touches
 * the guest, a file or the network. */
#ifndef N64C_NOTICE_H
#define N64C_NOTICE_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Copies one line, capitals only (the menu font has no other letters). NULL or "" clears it. */
void n64c_notice_set(const char *line);
/* Copies the line into buf (NUL ended) and returns its length, 0 when none. */
size_t n64c_notice_get(char *buf, size_t capacity);
#ifdef __cplusplus
}
#endif
#endif
