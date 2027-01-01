/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COMMON_KILL_LINE_H
#define COMMON_KILL_LINE_H

#include <stddef.h>
#include "TYPES.H"
#include "qcommon/com_format.h"

/* Kill and frag line composition and whitespace normalization.
   - Frag Tag / CTF prefixes vary in length across languages ("tagged by ", "vous avez taggé ", "Besiegt von ");
     the name follows immediately after one space, bounded by the message slot, which never splits a letter.
   - Custom player names committed by Setup_CommitPlayerName are padded with trailing ASCII spaces to 8 bytes, and
     some ROM status templates contain repeated spaces (such as "Smacked  by %s."). Trimming names and collapsing
     runs of spaces guarantees at most one normal space between words and zero trailing-space drift in centered
     or right-aligned HUD text. */
#define KILL_LINE_SEPARATOR ' '

static inline void Player_CollapseKillSpaces(char *text)
{
    u32 readIndex = 0;
    u32 writeIndex = 0;
    int pendingSpace = 0;

    if (text == NULL)
        return;
    while (text[readIndex] != '\0') {
        char ch = text[readIndex++];
        if (ch == KILL_LINE_SEPARATOR) {
            if (writeIndex > 0)
                pendingSpace = 1;
            continue;
        }
        if (pendingSpace) {
            text[writeIndex++] = KILL_LINE_SEPARATOR;
            pendingSpace = 0;
        }
        text[writeIndex++] = ch;
    }
    text[writeIndex] = '\0';
}

static inline void Player_CopyTrimmedName(char *dst, u32 capacity, const char *src)
{
    u32 length = 0;
    int pendingSpace = 0;

    if (capacity == 0)
        return;
    if (src != NULL) {
        while (*src != '\0') {
            char ch = *src++;
            if (ch == KILL_LINE_SEPARATOR) {
                if (length > 0)
                    pendingSpace = 1;
                continue;
            }
            if (pendingSpace) {
                if (length + 2 >= capacity)
                    break;
                dst[length++] = KILL_LINE_SEPARATOR;
                pendingSpace = 0;
            }
            if (length + 1 >= capacity)
                break;
            dst[length++] = ch;
        }
    }
    dst[Com_WholeLetters(dst, length)] = '\0';
}

static inline void Player_ComposeKillLine(char *line, u32 capacity, const char *prefix, const char *name)
{
    u32 length = 0;
    int pendingSpace = 0;
    const char *p;

    if (capacity == 0)
        return;
    if (prefix != NULL) {
        for (p = prefix; *p != '\0'; p++) {
            if (*p == KILL_LINE_SEPARATOR) {
                if (length > 0)
                    pendingSpace = 1;
                continue;
            }
            if (pendingSpace) {
                if (length + 2 >= capacity)
                    break;
                line[length++] = KILL_LINE_SEPARATOR;
                pendingSpace = 0;
            }
            if (length + 1 >= capacity)
                break;
            line[length++] = *p;
        }
    }
    if (length > 0)
        pendingSpace = 1;
    if (name != NULL) {
        for (p = name; *p != '\0'; p++) {
            if (*p == KILL_LINE_SEPARATOR) {
                if (length > 0)
                    pendingSpace = 1;
                continue;
            }
            if (pendingSpace) {
                if (length + 2 >= capacity)
                    break;
                line[length++] = KILL_LINE_SEPARATOR;
                pendingSpace = 0;
            }
            if (length + 1 >= capacity)
                break;
            line[length++] = *p;
        }
    }
    line[Com_WholeLetters(line, length)] = '\0';
}

static inline void Player_FormatKillStatus(char *dst, u32 capacity, const char *format, const char *name)
{
    u32 length = 0;
    int pendingSpace = 0;
    const char *p;

    if (capacity == 0)
        return;
    if (format != NULL) {
        for (p = format; *p != '\0'; p++) {
            if (p[0] == '%' && p[1] == 's') {
                const char *n = name;
                int wroteName = 0;
                int nameSpace = 0;
                p++;
                if (n != NULL) {
                    while (*n != '\0') {
                        char ch = *n++;
                        if (ch == KILL_LINE_SEPARATOR) {
                            if (wroteName)
                                nameSpace = 1;
                            continue;
                        }
                        if (pendingSpace || nameSpace) {
                            if (length + 2 >= capacity)
                                break;
                            dst[length++] = KILL_LINE_SEPARATOR;
                            pendingSpace = 0;
                            nameSpace = 0;
                        }
                        if (length + 1 >= capacity)
                            break;
                        dst[length++] = ch;
                        wroteName = 1;
                    }
                }
                continue;
            }
            if (*p == KILL_LINE_SEPARATOR) {
                if (length > 0)
                    pendingSpace = 1;
                continue;
            }
            if (pendingSpace) {
                if (length + 2 >= capacity)
                    break;
                dst[length++] = KILL_LINE_SEPARATOR;
                pendingSpace = 0;
            }
            if (length + 1 >= capacity)
                break;
            dst[length++] = *p;
        }
    }
    dst[Com_WholeLetters(dst, length)] = '\0';
}

#define KILL_HISTORY_CAPACITY 8U

typedef struct PlayerKillHistorySpan {
    s32 head;
    s32 tail;
} PlayerKillHistorySpan;

static inline u32 Player_KillHistoryCount(PlayerKillHistorySpan span)
{
    if (span.head < 0 || span.head >= (s32)KILL_HISTORY_CAPACITY ||
        span.tail < 0 || span.tail >= (s32)KILL_HISTORY_CAPACITY)
        return 0U;
    return (((u32)span.head - (u32)span.tail) & (KILL_HISTORY_CAPACITY - 1U)) + 1U;
}

static inline u32 Player_KillHistorySlot(s32 head, u32 step)
{
    return ((u32)head - step) & (KILL_HISTORY_CAPACITY - 1U);
}

static inline s32 Player_KillHistoryNext(s32 slot)
{
    return (s32)(((u32)slot + 1U) & (KILL_HISTORY_CAPACITY - 1U));
}

/* The ticker shows a name once, at its newest kill: the same fighter may fall again, and two seats may wear one fighter,
   while the earlier name is still fading. `names` holds by slot the name of each live kill and NULL for an empty slot.
   True when a kill newer than the one `step` back from `head` shows its name. */
static inline int Player_KillNameShownNewer(const char *const names[KILL_HISTORY_CAPACITY], s32 head, u32 step)
{
    enum { NAME_BYTES = 64 };
    const char *name = names[Player_KillHistorySlot(head, step)];
    char wanted[NAME_BYTES];

    if (name == NULL)
        return 0;
    Player_CopyTrimmedName(wanted, NAME_BYTES, name);
    for (u32 newer = 0U; newer < step; ++newer) {
        const char *other = names[Player_KillHistorySlot(head, newer)];
        char shown[NAME_BYTES];
        u32 at = 0U;

        if (other == NULL)
            continue;
        Player_CopyTrimmedName(shown, NAME_BYTES, other);
        while (wanted[at] != '\0' && wanted[at] == shown[at])
            at++;
        if (wanted[at] == shown[at])
            return 1;
    }
    return 0;
}

#endif
