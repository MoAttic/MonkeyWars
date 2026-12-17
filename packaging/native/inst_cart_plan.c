/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "packaging/native/inst_cart_plan.h"
#include <stdio.h>
#include <string.h>

bool inst_cart_frag_tag_fix(const InstCartSelection *carts, size_t count) {
    static const char *const fixed[] = {"de", "eu", "eu-x", "us-rev1"};
    for (size_t i = 0; i < count; ++i)
        for (size_t j = 0; j < sizeof fixed / sizeof fixed[0]; ++j)
            if (carts[i].dump && strcmp(carts[i].dump->id, fixed[j]) == 0)
                return true;
    return false;
}

static bool has_cart(const InstCartSelection *carts, size_t count, const char *id) {
    for (size_t i = 0; i < count; ++i)
        if (carts[i].dump && strcmp(carts[i].dump->id, id) == 0)
            return true;
    return false;
}

size_t inst_cart_default_rank(const InstDump *dump) {
    static const char *const order[] = {"us-rev1", "us", "eu-x", "eu", "de"};
    size_t rank = 0;
    for (; rank < sizeof order / sizeof order[0]; ++rank)
        if (dump && strcmp(order[rank], dump->id) == 0)
            break;
    return rank;
}

const InstDump *inst_cart_base(const InstCartSelection *carts, size_t count, const char *preferred) {
    const InstDump *best = NULL;
    for (size_t i = 0; i < count; ++i) {
        if (!carts[i].dump)
            continue;
        if (preferred && preferred[0] && strcmp(carts[i].dump->id, preferred) == 0)
            return carts[i].dump;
        if (!best || inst_cart_default_rank(carts[i].dump) < inst_cart_default_rank(best))
            best = carts[i].dump;
    }
    return best;
}

bool inst_cart_censored_models(const InstCartSelection *carts, size_t count) {
    return has_cart(carts, count, "de");
}

size_t inst_cart_menu_languages(const InstCartSelection *carts, size_t count, const InstDump *base) {
    if (base && strcmp(base->id, "de") == 0)
        return 0;
    if (has_cart(carts, count, "eu-x"))
        return INST_MENU_LANGUAGES;
    return has_cart(carts, count, "eu") ? 1 : 0;
}

static const InstCartSelection *find_cart(const InstCartSelection *set, size_t count,
                                          const InstDump *dump) {
    for (size_t i = 0; i < count; ++i)
        if (set[i].dump == dump)
            return &set[i];
    return NULL;
}

static bool is_removed(const char *id, const char *const *removed, size_t count) {
    for (size_t i = 0; i < count; ++i)
        if (strcmp(id, removed[i]) == 0)
            return true;
    return false;
}

bool inst_cart_plan(const InstGame *game, const InstCartSelection *installed, size_t installed_count,
                    const InstCartSelection *added, size_t added_count, const char *const *removed,
                    size_t removed_count, InstCartPlan *plan, char *error, size_t error_size) {
    plan->count = 0;
    plan->next_start = INST_CART_START_PICKER;
    plan->confirm_pack_removal = false;
    for (size_t i = 0; i < removed_count; ++i) {
        const InstDump *dump = inst_dump_by_id(game, removed[i]);
        if (!dump || !find_cart(installed, installed_count, dump)) {
            snprintf(error, error_size, "Cartridge %.80s is not installed.", removed[i]);
            return false;
        }
        if (find_cart(added, added_count, dump)) {
            snprintf(error, error_size, "Cartridge %.80s cannot be added and removed together.", removed[i]);
            return false;
        }
    }
    for (size_t i = 0; i < game->dump_count; ++i) {
        const InstDump *dump = &game->dumps[i];
        if (is_removed(dump->id, removed, removed_count))
            continue;
        const InstCartSelection *selection = find_cart(installed, installed_count, dump);
        if (!selection)
            selection = find_cart(added, added_count, dump);
        if (selection)
            plan->target[plan->count++] = *selection;
    }
    if (plan->count)
        plan->next_start = INST_CART_START_GAME;
    else
        plan->confirm_pack_removal = installed_count != 0;
    return true;
}
