/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A whole monkeywars.weapon/1 document of a made up weapon, in named pieces, so that a test can swap one for a bad one.
 */
#ifndef PACK_WEAPON_FIXTURE_H
#define PACK_WEAPON_FIXTURE_H

#define FX_ARMS_HEAD(id) "\"schema\":\"monkeywars.weapon/1\",\"id\":\"" id "\","
/* The pool that the weapon draws on, as text of pack.json and as the reader gets it. It takes the keys 1 and 2 from its fallback. */
#define FX_ARMS_POOLS                                                                                                  \
    "\"ammo_pools\":[{\"id\":\"cells\",\"title\":\"Cells\",\"max\":60,\"start\":24,\"pickup_amount\":12,"            \
    "\"kind\":\"shared\",\"fallback_pool\":\"bullets\"}]"
#define FX_ARMS_POOL                                                                                                   \
    {.id = "cells", .title = "Cells", .kind = PACK_POOL_SHARED, .max = 60, .start = 24, .pickup_amount = 12, .fallback = PACK_AMMO_BULLETS}
#define FX_ARMS_USE(group)                                                                                             \
    "\"ammo_pool\":\"cells\",\"slot_group\":\"" group "\",\"suppressed\":false,"
#define FX_ARMS_FILES                                                                                                  \
    "\"model_world\":\"models/zest/held.glb\",\"icon\":\"images/zest/icon.png\","
#define FX_ARMS_RIG                                                                                                    \
    "\"rig\":{\"joints\":[{\"name\":\"root\",\"parent\":-1},{\"name\":\"barrel\",\"parent\":0}],"                    \
    "\"tags\":[{\"tag\":\"tag_muzzle\",\"joint\":\"barrel\",\"position\":[0,0,0.5],\"rotation\":[0,0,0,1]},"            \
    "{\"tag\":\"tag_eject\",\"joint\":\"root\",\"position\":[0.1,0,0],\"rotation\":[0,0,0,1]}],"                        \
    "\"position\":[0,0,0],\"rotation\":[0,0,0,1],\"scale\":1},"
#define FX_ARMS_CLIP(name, frames, loop, offset)                                                                       \
    "{\"name\":\"" name "\",\"frames\":" frames ",\"rate\":10,\"loop\":" loop ",\"offset\":" offset "}"
/* Two joints of 28 bytes a frame: idle has two frames from byte 16 on, and the others share its first frame. */
#define FX_ARMS_CLIPS                                                                                                  \
    "\"clips\":{\"tracks\":\"data/zest/zapper/view.bin\",\"clips\":[" FX_ARMS_CLIP("idle", "2", "true", "16") ","    \
    FX_ARMS_CLIP("raise", "1", "false", "16") "," FX_ARMS_CLIP("lower", "1", "false", "16") ","                         \
    FX_ARMS_CLIP("fire", "2", "false", "16") "," FX_ARMS_CLIP("reload", "1", "false", "16") ","                         \
    FX_ARMS_CLIP("empty", "1", "true", "16") "]}"
/* The weapon before the eye in one detail, high or low. */
#define FX_ARMS_VIEW(detail, model) "\"" detail "\":{\"model\":\"" model "\"," FX_ARMS_RIG FX_ARMS_CLIPS "},"
#define FX_ARMS_HIGH FX_ARMS_VIEW("high", "models/zest/view.glb")
#define FX_ARMS_PLACES                                                                                                 \
    "\"muzzle_world\":[0,0.1,0.6],\"pickup_pose\":{\"position\":[0,0.2,0],\"rotation\":[0,0,0,1],\"scale\":1},"            \
    "\"menu_preview\":{\"scale\":1.5,\"yaw\":30,\"pitch\":-10,\"y_offset\":0.1,\"spin_speed\":90},"
#define FX_ARMS_AMMO                                                                                                   \
    "\"ammo\":{\"magazine\":12,\"reload_seconds\":1.5},"
#define FX_ARMS_MODE(kind, trigger, windup, rest)                                                                      \
    "{\"kind\":\"" kind "\",\"trigger\":\"" trigger "\",\"damage\":12,\"head_multiplier\":2,\"limb_multiplier\":0.5,"    \
    "\"interval\":0.1,\"windup\":" windup ",\"pellets\":1,\"spread\":2,\"range\":80,\"cost\":1,"                        \
    "\"recoil\":{\"pitch\":1,\"yaw\":0.5,\"kick\":0.02}" rest "}"
#define FX_ARMS_SHOT(turn)                                                                                             \
    ",\"splash\":{\"damage\":50,\"radius\":4},\"projectile\":{\"model\":\"models/zest/shot.glb\",\"scale\":1,"           \
    "\"speed\":30,\"gravity\":9,\"life\":3,\"radius\":0.1,\"bounces\":2,\"turn_rate\":" turn ","                        \
    "\"trail\":{\"color\":[1,0.5,0,1],\"width\":0.1,\"seconds\":0.4},"                                                 \
    "\"light\":{\"color\":[1,0.5,0],\"intensity\":2,\"radius\":4}}"
#define FX_ARMS_MODES                                                                                                  \
    "\"second_button\":\"mode_swap\",\"modes\":[" FX_ARMS_MODE("hitscan", "auto", "0",                                \
                               ",\"beam\":{\"color\":[1,1,0,1],\"width\":0.02,\"seconds\":0.05},"                       \
                               "\"muzzle_light\":{\"color\":[1,1,0],\"intensity\":3,\"radius\":5,\"seconds\":0.1}")     \
    "," FX_ARMS_MODE("explosive", "single", "0", FX_ARMS_SHOT("0")) "],"
#define FX_ARMS_BOT "\"bot\":{\"range_min\":2,\"range_max\":60,\"weight\":3,\"lead\":0.8}"

/** The document of the weapon zapper of the pack zest. */
#define FX_ARMS                                                                                                        \
    "{" FX_ARMS_HEAD("zapper") FX_ARMS_USE("cells") FX_ARMS_FILES FX_ARMS_HIGH FX_ARMS_PLACES FX_ARMS_AMMO \
    FX_ARMS_MODES FX_ARMS_BOT "}"

/** The files the document names. */
#define FX_ARMS_NAMED                                                                                                  \
    {"models/zest/view.glb", "models/zest/view_low.glb", "models/zest/held.glb", "models/zest/shot.glb", "images/zest/icon.png", "data/zest/zapper/view.bin"}

#endif
