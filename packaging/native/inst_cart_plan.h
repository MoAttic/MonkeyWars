/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_CART_PLAN_H
#define INST_CART_PLAN_H

#include "packaging/native/inst.h"

typedef struct {
    const InstDump *dump;
    const char *source; /* NULL for an already verified installed pack */
} InstCartSelection;

typedef enum {
    INST_CART_START_PICKER, /* no active game packs */
    INST_CART_START_GAME
} InstCartStart;

typedef struct {
    InstCartSelection *target; /* caller storage for game->dump_count selections */
    size_t count;
    InstCartStart next_start;
    bool confirm_pack_removal;
} InstCartPlan;

bool inst_cart_frag_tag_fix(const InstCartSelection *carts, size_t count);

/* The base version of a set: the cart whose code and data the game runs. preferred is a cart id from the options
 * screen. A preferred id that is empty, unknown or not in the set picks the default order us-rev1, us, eu-x, eu,
 * de. NULL for an empty set. */
const InstDump *inst_cart_base(const InstCartSelection *carts, size_t count, const char *preferred);

/* Position of the cart in the default order, 0 first. Carts outside the order sort last. */
size_t inst_cart_default_rank(const InstDump *dump);

/* The German censored models are offered whenever a de cart is in the set, whatever the base. */
bool inst_cart_censored_models(const InstCartSelection *carts, size_t count);

/* How many languages the language row lists. The EU-X cart carries English, French and Italian text and the EU
 * cart English only. The row lists the languages of the EU carts present, three with an EU-X cart, one with an EU
 * cart alone and none without an EU cart. It is off, zero, when the base is the German cart, whose text has no
 * English to match the EU-X rows against. */
enum { INST_MENU_LANGUAGES = 3 };
size_t inst_cart_menu_languages(const InstCartSelection *carts, size_t count, const InstDump *base);

/* Reconcile a requested set without opening or changing the installation.
 * Inputs and output borrow catalogue rows and source paths from the caller.
 * A confirmed empty set retires game packs only. The activation caller keeps
 * player files such as controller-pak.mpk and monkeywars.cfg outside that scope. */
bool inst_cart_plan(const InstGame *game, const InstCartSelection *installed, size_t installed_count,
                    const InstCartSelection *added, size_t added_count, const char *const *removed,
                    size_t removed_count, InstCartPlan *plan, char *error, size_t error_size);

#endif
