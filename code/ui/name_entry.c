/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "name_entry.h"
#include "qcommon/com_pakname.h"
#include <stdatomic.h>

#define QUEUE 32
static_assert(NAME_ENTRY_PLAYERS <= 8, "a state word holds a bit for each player");
#define PLAYER_MASK ((1u << (unsigned)NAME_ENTRY_PLAYERS) - 1u)
#define GEN_MASK 0x00FFFFFFu
#define GEN_SHIFT 8u /* the low bits of a state word hold the mask or the player, the rest its generation */

typedef struct {
    NameKey key;
    int player;
    unsigned active_gen;
    unsigned kbm_gen;
} QueuedKey;

static QueuedKey queue[QUEUE];
static _Atomic unsigned head;         /* consumer (game thread) */
static _Atomic unsigned tail;         /* producer (window thread) */
static _Atomic unsigned active_state; /* (active_gen << GEN_SHIFT) | active_mask (game thread) */
static _Atomic unsigned kbm_state;    /* (kbm_gen << GEN_SHIFT) | (kbm_player + 1), 0 = none (window thread) */

static int current_owner(unsigned *out_active_gen, unsigned *out_kbm_gen)
{
    const unsigned a = atomic_load_explicit(&active_state, memory_order_acquire);
    const unsigned k = atomic_load_explicit(&kbm_state, memory_order_acquire);
    const unsigned mask = a & PLAYER_MASK;
    const int player = (int)(k & 0xFu) - 1;
    if (out_active_gen) *out_active_gen = a >> GEN_SHIFT;
    if (out_kbm_gen) *out_kbm_gen = k >> GEN_SHIFT;
    if (player < 0 || player >= NAME_ENTRY_PLAYERS) return -1;
    return (mask & (1u << (unsigned)player)) != 0 ? player : -1;
}

int name_entry_char(int ch)
{
    static constexpr uint32_t TURNED_QUERY = 0xBF; /* the one mark among the accented letters */
    if (ch <= 0) return 0;
    const uint32_t letter = Com_LetterCapital((uint32_t)ch);
    const bool plain = Com_CodeWithin(letter, 'A', 'Z') || Com_CodeWithin(letter, '0', '9') || letter == ' ';
    const bool accented = letter > 0x7F && letter != TURNED_QUERY && Com_PakNameByte(letter) != 0;
    return plain || accented ? (int)letter : 0;
}

void name_entry_set_active(unsigned mask)
{
    const unsigned clean = mask & PLAYER_MASK;
    const unsigned prev = atomic_load_explicit(&active_state, memory_order_relaxed);
    if ((prev & PLAYER_MASK) != clean) {
        const unsigned gen = ((prev >> GEN_SHIFT) + 1u) & GEN_MASK;
        atomic_store_explicit(&active_state, (gen << GEN_SHIFT) | clean, memory_order_release);
    }
}

/* The window thread may tick many times per game frame (at 60Hz, 120Hz, or while paused). Updating only the keyboard
 * port keeps the active mask and queued keys intact between game frames. */
void name_entry_tick(int keyboard_player)
{
    const unsigned enc = (keyboard_player >= 0 && keyboard_player < NAME_ENTRY_PLAYERS)
                             ? (unsigned)(keyboard_player + 1)
                             : 0u;
    const unsigned prev = atomic_load_explicit(&kbm_state, memory_order_relaxed);
    if ((prev & 0xFu) != enc) {
        const unsigned gen = ((prev >> GEN_SHIFT) + 1u) & GEN_MASK;
        atomic_store_explicit(&kbm_state, (gen << GEN_SHIFT) | enc, memory_order_release);
    }
}

int name_entry_screen_up(void) { return current_owner(0, 0) >= 0; }

int name_entry_offer(int kind, int ch)
{
    unsigned a_gen = 0, k_gen = 0;
    const int owner = current_owner(&a_gen, &k_gen);
    if (owner < 0) return 0;
    switch (kind) {
    case NAME_KEY_CHAR:
        ch = name_entry_char(ch);
        if (!ch) return 0;
        break;
    case UI_NAME_KEY_BACKSPACE:
    case NAME_KEY_CONFIRM:
    case UI_NAME_KEY_CANCEL:
        ch = 0;
        break;
    default:
        return 0;
    }
    const unsigned t = atomic_load_explicit(&tail, memory_order_relaxed);
    const unsigned h = atomic_load_explicit(&head, memory_order_acquire);
    const unsigned next = (t + 1u) % QUEUE;
    if (next == h) return 0; /* full: the key stays a bind, never taken and lost */
    queue[t] = (QueuedKey){{kind, ch}, owner, a_gen, k_gen};
    atomic_store_explicit(&tail, next, memory_order_release);
    return 1;
}

int name_entry_take(int player, NameKey *key)
{
    if (!key || player < 0 || player >= NAME_ENTRY_PLAYERS) return 0; /* a key with nowhere to go stays queued */
    const unsigned a = atomic_load_explicit(&active_state, memory_order_relaxed);
    const unsigned k = atomic_load_explicit(&kbm_state, memory_order_acquire);
    const unsigned mask = a & PLAYER_MASK;
    const unsigned a_gen = a >> GEN_SHIFT;
    const unsigned k_gen = k >> GEN_SHIFT;
    const int k_player = (int)(k & 0xFu) - 1;
    unsigned h = atomic_load_explicit(&head, memory_order_relaxed);
    const unsigned t = atomic_load_explicit(&tail, memory_order_acquire);
    while (h != t) {
        const QueuedKey entry = queue[h];
        const bool seated = entry.player >= 0 && entry.player < NAME_ENTRY_PLAYERS;
        const bool mine = seated && entry.player == k_player;
        const bool joined = mine && (mask & (1u << (unsigned)entry.player)) != 0;
        const bool fresh = entry.active_gen == a_gen && entry.kbm_gen == k_gen;
        const int valid = joined && fresh;
        if (!valid) {
            h = (h + 1u) % QUEUE;
            atomic_store_explicit(&head, h, memory_order_release);
            continue;
        }
        if (entry.player != player) return 0;
        h = (h + 1u) % QUEUE;
        atomic_store_explicit(&head, h, memory_order_release);
        *key = entry.key;
        return 1;
    }
    return 0;
}

void name_entry_reset(void)
{
    atomic_store_explicit(&head, 0u, memory_order_relaxed);
    atomic_store_explicit(&tail, 0u, memory_order_relaxed);
    atomic_store_explicit(&active_state, 0u, memory_order_relaxed);
    atomic_store_explicit(&kbm_state, 0u, memory_order_relaxed);
}
