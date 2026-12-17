/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "n64c_particle_lights.h"

#include "n64c_lights.h"

#include <math.h>
#include <stddef.h>

/* Art-directed per-use-case dynamic light profiles across the entire weapon, projectile, impact, explosion,
 * charge cue, flare, melee/red hammer, and arena pickup catalog.
 *
 * Deployed and waiting ordnance shines no dynamic light (g_dark_types below): mines, traps, turrets and napalm gel
 * that has not been set off. What they turn into when triggered (blasts, discharges, fire) keeps its light.
 *
 * Strictly sorted ascending by `type` (one row per type) for O(log N) binary search.
 * Weapon index mapping decoded from g_weaponInfoByType[0..21] and g_pickupLabelDirectory:
 *   0  WARHAMMER       (melee: held Red Hammer glow + swing surge in g_held_weapon_lights)
 *   1  BOOMERANG       (Razor Wind: P=1044 own, A=1069)
 *   2  TEK CROSSBOW    (Tek Bow: P=1000 own / AI 1200, A=1003 / AI 1201, stuck arrow 86/294)
 *   3  MAG 60          (Emag: P=1009 / AI 1211, A=1073 / AI 1212)
 *   4  SHOTGUN         (Shredder: P=7, A=1081 / AI 1220)
 *   5  ASSAULT RIFLE   (P=1075 / AI 1217, A=1079 / AI 1218)
 *   6  MINIGUN         (P=1017 / AI 1227, plus first-person flash 1065)
 *   7  PLASMA RIFLE    (P=1013 / AI 1221, A=1046)
 *   8  FREEZE GUN      (P=1029 / AI 1242, A=1051 / AI 1245)
 *   9  FLARE GUN       (P=1025, A=1027 own, plus wall-stuck flares)
 *   10 GRENADES        (Grenade / Tranquilizer: P=1015 / AI 1225, A=1061 / AI 1226)
 *   11 SCORPION        (Rocket Launcher: P=1004 / AI 1204)
 *   12 NAPALM GEL      (Firestorm: gel 1007, gel stuck to a surface 1054, both dark until the owner sets them off)
 *   13 EMACIATOR       (P=1019 own / AI 1229, beam 1021 / AI 1231, A=1022 own / AI 1232)
 *   14 INFLATOR        (P=1032 own / AI 1248, A=1074 / AI 1251)
 *   15 CHEST BURSTER   (P=1023 / AI 1233, A=1049 / AI 1235)
 *   18 CEREBRAL BORE   (P=297)
 *   19 PFM MINE        (Wall Mine: P=1034, proximity colliders 12/34, stuck wall mines 15/205, all dark)
 *   20 IRON CLAW       (Shock/Teleport Trap Mine: P=1038 dark, shock discharge 1039 lit)
 *   21 SENTRY TURRET   (P=1036, turret/device 1035, 1078, all dark)
 */
static const N64cParticleLight g_table[] = {
    /* W4 Shotgun primary: concussive warm-orange close-quarters muzzle blast */
    {7,    275.0f, 2.08f, 1.58f, 0.34f, 0.72f, {1.00f, 0.68f, 0.28f}, 0.72f,
     N64C_LIGHT_MUZZLE | N64C_LIGHT_SHADOW, 0},

    /* Wall-stuck glowing flare / tek bolt (86, releases N64 pool handle on wall stick):
     * tasteful radioactive chartreuse glow that fades smoothly over world lifetime */
    {86,   310.0f, 1.92f, 1.36f, 0.58f, 0.58f, {0.56f, 1.00f, 0.30f}, 0.56f,
     N64C_LIGHT_FLARE | N64C_LIGHT_SHADOW, 1},

    /* EMP / mine-clearing shockwave pulse (87): bright electric-cyan burst */
    {87,   330.0f, 2.46f, 1.36f, 0.52f, 0.78f, {0.40f, 0.84f, 1.00f}, 0.78f,
     N64C_LIGHT_ROCKET | N64C_LIGHT_SHADOW, 1},

    /* Dramatic death / blast flash (100): wide warm white-amber flash */
    {100,  310.0f, 2.30f, 1.38f, 0.46f, 0.62f, {1.00f, 0.76f, 0.40f}, 0.64f,
     N64C_LIGHT_ROCKET | N64C_LIGHT_SHADOW, 0},

    /* Wall-stuck burning flare / beacon projectile (294, releases N64 pool handle on stick):
     * tasteful radioactive yellow-green glow with smooth lifetime fade */
    {294,  330.0f, 2.02f, 1.34f, 0.60f, 0.60f, {0.58f, 1.00f, 0.32f}, 0.58f,
     N64C_LIGHT_FLARE | N64C_LIGHT_SHADOW, 1},

    /* W18 Cerebral Bore: surgical emerald-teal homing lock-on pulse */
    {297,  218.0f, 1.66f, 1.68f, 0.36f, 0.78f, {0.22f, 1.00f, 0.62f}, 0.76f,
     N64C_LIGHT_MUZZLE | N64C_LIGHT_SHADOW, 0},

    /* W2 Tek Crossbow primary (own-light upgrade): crisp emerald-cyan plasma bolt */
    {1000, 178.0f, 1.38f, 1.96f, 0.30f, 0.66f, {0.34f, 1.00f, 0.76f}, 0.72f,
     N64C_LIGHT_MUZZLE, 1},

    /* Explosive projectile / fireball blast (1001, own-light upgrade) */
    {1001, 290.0f, 2.16f, 1.44f, 0.42f, 0.64f, {1.00f, 0.62f, 0.24f}, 0.66f,
     N64C_LIGHT_ROCKET | N64C_LIGHT_SHADOW, 1},

    /* Heavy detonation blast (1002, own-light upgrade) */
    {1002, 345.0f, 2.54f, 1.34f, 0.48f, 0.68f, {1.00f, 0.48f, 0.16f}, 0.68f,
     N64C_LIGHT_ROCKET | N64C_LIGHT_SHADOW, 1},

    /* W2 Tek Crossbow alt (explosive tek arrow): hot orange-gold ignition flash */
    {1003, 248.0f, 1.86f, 1.54f, 0.38f, 0.62f, {1.00f, 0.64f, 0.22f}, 0.74f,
     N64C_LIGHT_ROCKET | N64C_LIGHT_SHADOW, 0},

    /* W11 Scorpion Rocket Launcher: roaring rocket ignition backblast */
    {1004, 338.0f, 2.48f, 1.42f, 0.42f, 0.74f, {1.00f, 0.56f, 0.16f}, 0.74f,
     N64C_LIGHT_ROCKET | N64C_LIGHT_SHADOW, 0},

    /* Large warhead / mine detonation explosion (1006, own-light upgrade) */
    {1006, 375.0f, 2.78f, 1.28f, 0.52f, 0.70f, {1.00f, 0.44f, 0.14f}, 0.70f,
     N64C_LIGHT_ROCKET | N64C_LIGHT_SHADOW, 1},

    /* W3 Mag 60 primary: snappy bright warm-white sidearm muzzle pop */
    {1009, 176.0f, 1.44f, 1.94f, 0.24f, 0.68f, {1.00f, 0.88f, 0.62f}, 0.68f,
     N64C_LIGHT_MUZZLE, 0},

    /* Subtle ricochet smoke / grey spark puff (1010): delicate tight low-intensity cue */
    {1010, 105.0f, 0.62f, 2.28f, 0.20f, 0.28f, {0.88f, 0.85f, 0.80f}, 0.50f,
     N64C_LIGHT_SPARK, 0},

    /* W7 Plasma Rifle primary: electric cyan-blue plasma arc */
    {1013, 242.0f, 1.88f, 1.62f, 0.34f, 0.82f, {0.26f, 0.80f, 1.00f}, 0.78f,
     N64C_LIGHT_MUZZLE | N64C_LIGHT_SHADOW, 0},

    /* W10 Grenade Launcher primary: punchy warm-orange thump launch flash */
    {1015, 236.0f, 1.76f, 1.60f, 0.34f, 0.58f, {1.00f, 0.62f, 0.22f}, 0.72f,
     N64C_LIGHT_ROCKET | N64C_LIGHT_SHADOW, 0},

    /* W6 Minigun primary & spin-up cue: punchy warm-amber rotary muzzle flash. It burns right at the third person
     * barrel, so it is held a little under the other heavy flashes (intensity and wrap) to keep the third person
     * Minigun and its holder from blowing out. The first person flash is 1065. */
    {1017, 318.0f, 2.26f, 1.48f, 0.32f, 0.88f, {1.00f, 0.72f, 0.24f}, 0.80f,
     N64C_LIGHT_MUZZLE | N64C_LIGHT_SHADOW, 0},

    /* W13 Emaciator primary / charge cue (own-light upgrade): ultraviolet-magenta energy beam */
    {1019, 250.0f, 1.92f, 1.52f, 0.38f, 0.76f, {0.82f, 0.28f, 1.00f}, 0.80f,
     N64C_LIGHT_MUZZLE | N64C_LIGHT_SHADOW, 1},

    /* W13 Emaciator sustained beam discharge (1021) */
    {1021, 268.0f, 2.04f, 1.48f, 0.40f, 0.78f, {0.86f, 0.26f, 1.00f}, 0.82f,
     N64C_LIGHT_MUZZLE | N64C_LIGHT_SHADOW, 1},

    /* W13 Emaciator alt heavy drain surge (own-light upgrade): intense crimson-violet nova */
    {1022, 328.0f, 2.44f, 1.38f, 0.46f, 0.84f, {0.94f, 0.24f, 1.00f}, 0.82f,
     N64C_LIGHT_ROCKET | N64C_LIGHT_SHADOW, 1},

    /* W15 Chest Burster primary: sinister crimson-amber bio-flash */
    {1023, 222.0f, 1.68f, 1.66f, 0.36f, 0.58f, {1.00f, 0.30f, 0.18f}, 0.76f,
     N64C_LIGHT_MUZZLE | N64C_LIGHT_SHADOW, 0},

    /* W9 Flare Gun primary: tasteful luminous radioactive flare glow that fades smoothly over lifetime */
    {1025, 340.0f, 2.05f, 1.38f, 0.54f, 0.62f, {0.54f, 1.00f, 0.28f}, 0.62f,
     N64C_LIGHT_FLARE | N64C_LIGHT_SHADOW, 1},

    /* W9 Flare Gun alt super-flare (own-light upgrade): broader tasteful radioactive flare aura with smooth decay */
    {1027, 395.0f, 2.38f, 1.30f, 0.58f, 0.68f, {0.64f, 1.00f, 0.36f}, 0.64f,
     N64C_LIGHT_FLARE | N64C_LIGHT_SHADOW, 1},

    /* W8 Freeze Gun primary: cool glacial ice-blue crystalline shimmer */
    {1029, 212.0f, 1.54f, 1.72f, 0.36f, 0.78f, {0.46f, 0.90f, 1.00f}, 0.78f,
     N64C_LIGHT_MUZZLE, 0},

    /* W14 Inflator primary (own-light upgrade): vivid radioactive bio-lime pressure glow */
    {1032, 228.0f, 1.74f, 1.58f, 0.40f, 0.64f, {0.46f, 1.00f, 0.24f}, 0.80f,
     N64C_LIGHT_MUZZLE | N64C_LIGHT_SHADOW, 1},

    /* Shock trap / wall mine electric discharge (1039): brilliant blue-white wall surge */
    {1039, 348.0f, 2.68f, 1.30f, 0.66f, 0.84f, {0.48f, 0.80f, 1.00f}, 0.82f,
     N64C_LIGHT_MINE | N64C_LIGHT_SHADOW, 1},

    /* W1 Boomerang / Razor Wind primary (own-light upgrade): sleek steel-cyan energy glint */
    {1044, 188.0f, 1.36f, 1.84f, 0.30f, 0.76f, {0.62f, 0.90f, 1.00f}, 0.72f,
     N64C_LIGHT_MUZZLE, 1},

    /* W7 Plasma Rifle alt rapid stream: vibrant cerulean-white plasma volley */
    {1046, 266.0f, 2.06f, 1.54f, 0.36f, 0.86f, {0.44f, 0.88f, 1.00f}, 0.80f,
     N64C_LIGHT_MUZZLE | N64C_LIGHT_SHADOW, 0},

    /* W15 Chest Burster alt: venomous deep acid-crimson burst */
    {1049, 268.0f, 2.00f, 1.50f, 0.42f, 0.64f, {1.00f, 0.22f, 0.28f}, 0.78f,
     N64C_LIGHT_ROCKET | N64C_LIGHT_SHADOW, 0},

    /* W8 Freeze Gun alt cryo-nova: brilliant arctic sapphire-white flash */
    {1051, 298.0f, 2.20f, 1.44f, 0.44f, 0.85f, {0.62f, 0.94f, 1.00f}, 0.80f,
     N64C_LIGHT_ROCKET | N64C_LIGHT_SHADOW, 0},

    /* W10 Grenades alt (Tranquilizer / gas): eerie muted toxic-teal haze */
    {1061, 192.0f, 1.34f, 1.78f, 0.36f, 0.40f, {0.44f, 0.92f, 0.68f}, 0.76f,
     N64C_LIGHT_MUZZLE, 0},

    /* First-person primary muzzle flash (1065): punchy warm-gold flash casting crisp shadows */
    {1065, 272.0f, 2.18f, 1.58f, 0.32f, 0.82f, {1.00f, 0.78f, 0.34f}, 0.74f,
     N64C_LIGHT_MUZZLE | N64C_LIGHT_SHADOW, 0},

    /* W1 Boomerang / Razor Wind alt: charged crimson-violet slicing arc */
    {1069, 232.0f, 1.70f, 1.64f, 0.34f, 0.80f, {1.00f, 0.34f, 0.56f}, 0.78f,
     N64C_LIGHT_MUZZLE | N64C_LIGHT_SHADOW, 0},

    /* W3 Mag 60 alt burst: hotter gold-white rapid burst strobe */
    {1073, 226.0f, 1.80f, 1.74f, 0.28f, 0.76f, {1.00f, 0.82f, 0.44f}, 0.72f,
     N64C_LIGHT_MUZZLE | N64C_LIGHT_SHADOW, 0},

    /* W14 Inflator alt: pressurized toxic-emerald expansion blast */
    {1074, 262.0f, 1.98f, 1.48f, 0.44f, 0.68f, {0.32f, 1.00f, 0.44f}, 0.80f,
     N64C_LIGHT_ROCKET | N64C_LIGHT_SHADOW, 0},

    /* W5 Assault Rifle primary: focused tactical amber-yellow muzzle flash */
    {1075, 206.0f, 1.60f, 1.86f, 0.26f, 0.66f, {1.00f, 0.79f, 0.36f}, 0.70f,
     N64C_LIGHT_MUZZLE | N64C_LIGHT_SHADOW, 0},

    /* W5 Assault Rifle alt scoped pulse: crisp pale white-gold precision flash */
    {1079, 186.0f, 1.48f, 1.98f, 0.24f, 0.62f, {1.00f, 0.90f, 0.64f}, 0.66f,
     N64C_LIGHT_MUZZLE, 0},

    /* W4 Shotgun alt (Shredder ricochet shell): searing hot amber-red heavy blast */
    {1081, 316.0f, 2.40f, 1.46f, 0.38f, 0.78f, {1.00f, 0.54f, 0.20f}, 0.78f,
     N64C_LIGHT_MUZZLE | N64C_LIGHT_SHADOW, 0},

    /* AI weapon fire equivalents (computerClasses in g_weaponInfoByType) so bots illuminate arenas consistently */
    /* W2 AI Tek Crossbow primary */
    {1200, 174.0f, 1.34f, 1.96f, 0.30f, 0.62f, {0.34f, 1.00f, 0.76f}, 0.72f,
     N64C_LIGHT_MUZZLE, 1},
    /* W2 AI Tek Crossbow alt */
    {1201, 242.0f, 1.82f, 1.54f, 0.38f, 0.60f, {1.00f, 0.64f, 0.22f}, 0.74f,
     N64C_LIGHT_ROCKET | N64C_LIGHT_SHADOW, 0},
    /* W11 AI Scorpion Rocket Launcher */
    {1204, 330.0f, 2.42f, 1.42f, 0.42f, 0.72f, {1.00f, 0.56f, 0.16f}, 0.74f,
     N64C_LIGHT_ROCKET | N64C_LIGHT_SHADOW, 0},
    /* W3 AI Mag 60 primary */
    {1211, 172.0f, 1.40f, 1.94f, 0.24f, 0.64f, {1.00f, 0.88f, 0.62f}, 0.68f,
     N64C_LIGHT_MUZZLE, 0},
    /* W3 AI Mag 60 alt */
    {1212, 220.0f, 1.76f, 1.74f, 0.28f, 0.72f, {1.00f, 0.82f, 0.44f}, 0.72f,
     N64C_LIGHT_MUZZLE | N64C_LIGHT_SHADOW, 0},
    /* W5 AI Assault Rifle primary */
    {1217, 202.0f, 1.56f, 1.86f, 0.26f, 0.64f, {1.00f, 0.79f, 0.36f}, 0.70f,
     N64C_LIGHT_MUZZLE | N64C_LIGHT_SHADOW, 0},
    /* W5 AI Assault Rifle alt */
    {1218, 182.0f, 1.44f, 1.98f, 0.24f, 0.60f, {1.00f, 0.90f, 0.64f}, 0.66f,
     N64C_LIGHT_MUZZLE, 0},
    /* W4 AI Shotgun alt (Shredder) */
    {1220, 310.0f, 2.34f, 1.46f, 0.38f, 0.76f, {1.00f, 0.54f, 0.20f}, 0.78f,
     N64C_LIGHT_MUZZLE | N64C_LIGHT_SHADOW, 0},
    /* W7 AI Plasma Rifle primary */
    {1221, 238.0f, 1.84f, 1.62f, 0.34f, 0.80f, {0.26f, 0.80f, 1.00f}, 0.78f,
     N64C_LIGHT_MUZZLE | N64C_LIGHT_SHADOW, 0},
    /* W10 AI Grenades primary */
    {1225, 230.0f, 1.72f, 1.60f, 0.34f, 0.56f, {1.00f, 0.62f, 0.22f}, 0.72f,
     N64C_LIGHT_ROCKET | N64C_LIGHT_SHADOW, 0},
    /* W10 AI Grenades alt (Tranquilizer) */
    {1226, 188.0f, 1.30f, 1.78f, 0.36f, 0.38f, {0.44f, 0.92f, 0.68f}, 0.76f,
     N64C_LIGHT_MUZZLE, 0},
    /* W6 AI Minigun primary & startup cue: matching warm-amber Minigun flash, held a little lower like 1017 */
    {1227, 312.0f, 2.20f, 1.48f, 0.32f, 0.86f, {1.00f, 0.72f, 0.24f}, 0.80f,
     N64C_LIGHT_MUZZLE | N64C_LIGHT_SHADOW, 0},
    /* W13 AI Emaciator primary / charge cue */
    {1229, 246.0f, 1.88f, 1.52f, 0.38f, 0.74f, {0.82f, 0.28f, 1.00f}, 0.80f,
     N64C_LIGHT_MUZZLE | N64C_LIGHT_SHADOW, 1},
    /* W13 AI Emaciator beam */
    {1231, 262.0f, 1.98f, 1.48f, 0.40f, 0.76f, {0.86f, 0.26f, 1.00f}, 0.82f,
     N64C_LIGHT_MUZZLE | N64C_LIGHT_SHADOW, 1},
    /* W13 AI Emaciator alt */
    {1232, 320.0f, 2.38f, 1.38f, 0.46f, 0.82f, {0.94f, 0.24f, 1.00f}, 0.82f,
     N64C_LIGHT_ROCKET | N64C_LIGHT_SHADOW, 1},
    /* W15 AI Chest Burster primary */
    {1233, 218.0f, 1.64f, 1.66f, 0.36f, 0.56f, {1.00f, 0.30f, 0.18f}, 0.76f,
     N64C_LIGHT_MUZZLE | N64C_LIGHT_SHADOW, 0},
    /* W15 AI Chest Burster alt */
    {1235, 262.0f, 1.94f, 1.50f, 0.42f, 0.62f, {1.00f, 0.22f, 0.28f}, 0.78f,
     N64C_LIGHT_ROCKET | N64C_LIGHT_SHADOW, 0},
    /* W8 AI Freeze Gun primary */
    {1242, 208.0f, 1.50f, 1.72f, 0.36f, 0.76f, {0.46f, 0.90f, 1.00f}, 0.78f,
     N64C_LIGHT_MUZZLE, 0},
    /* W8 AI Freeze Gun alt */
    {1245, 290.0f, 2.14f, 1.44f, 0.44f, 0.82f, {0.62f, 0.94f, 1.00f}, 0.80f,
     N64C_LIGHT_ROCKET | N64C_LIGHT_SHADOW, 0},
    /* W14 AI Inflator primary */
    {1248, 224.0f, 1.70f, 1.58f, 0.40f, 0.62f, {0.46f, 1.00f, 0.24f}, 0.80f,
     N64C_LIGHT_MUZZLE | N64C_LIGHT_SHADOW, 1},
    /* W14 AI Inflator alt */
    {1251, 256.0f, 1.92f, 1.48f, 0.44f, 0.66f, {0.32f, 1.00f, 0.44f}, 0.80f,
     N64C_LIGHT_ROCKET | N64C_LIGHT_SHADOW, 0},

    /* Metallic bullet impact spark variants (1283..1286): tight crisp warm-gold sparks that merge on impact */
    {1283, 122.0f, 0.92f, 2.22f, 0.26f, 0.58f, {1.00f, 0.86f, 0.46f}, 0.62f,
     N64C_LIGHT_SPARK, 0},
    {1284, 128.0f, 0.98f, 2.18f, 0.28f, 0.60f, {1.00f, 0.80f, 0.36f}, 0.64f,
     N64C_LIGHT_SPARK, 0},
    {1285, 118.0f, 0.88f, 2.26f, 0.24f, 0.55f, {1.00f, 0.90f, 0.58f}, 0.60f,
     N64C_LIGHT_SPARK, 0},
    {1286, 134.0f, 1.04f, 2.14f, 0.28f, 0.64f, {1.00f, 0.74f, 0.30f}, 0.66f,
     N64C_LIGHT_SPARK, 0},
};

/* Effect types that shine no dynamic light, sorted ascending. Each one sits deployed or waiting in the arena, and a
 * steady glow there gives its place away and fills light slots that combat needs. The game's own pool light for such
 * a particle (its N64 point light) is dropped from the dynamic light frame too. Read from the game code:
 *   12, 34     proximity mine colliders (Particle_UpdateSystem, Particle_MarkCrowdedActor arms on an enemy in range)
 *   15, 205    mines stuck to a wall (PARTICLE.c stick list; 205 sticks to the world alone)
 *   1007       napalm gel, set off with 1054 by its owner (Particle_RetireOwnedActors)
 *   1026, 1028 deployed devices the AI avoids and weapons can destroy (PICKUPGOAL.c, EVENTS_APPLYDAMAGEEVENT.c)
 *   1034       PFM wall mine
 *   1035, 1078 deployed turret and device models (inside out models in PARTICLE_BUILDMATRIX.c, AI avoids 1035)
 *   1036       sentry turret
 *   1038       Iron Claw trap mine
 *   1054       napalm gel stuck to a surface, waiting for its owner (Particle_ReleaseOwnerEmitters)
 * Their triggered forms stay lit: shock discharge 1039, mine clearing pulse 87, blasts 100, 1001, 1002 and 1006. */
static const unsigned g_dark_types[] = {12, 15, 34, 205, 1007, 1026, 1028, 1034, 1035, 1036, 1038, 1054, 1078};

/* First person shot flashes that light the shooter's own viewmodel (N64C_LIGHT_VIEWMODEL) on top of the world flash.
 * The weapon pass softens and caps the light a gun takes (f3d_dynamic_lights.h), so a sidearm flash alone barely
 * reaches its own gun. This one is close and strong enough to show on the gun and never lights the room. */
static const N64cParticleLight g_viewmodel_flash_table[] = {
    /* W3 Mag 60 primary: bright warm-white pop across the slide and grip */
    {1009, 150.0f, 3.20f, 1.40f, 0.40f, 1.10f, {1.00f, 0.86f, 0.58f}, 0.80f,
     N64C_LIGHT_MUZZLE | N64C_LIGHT_VIEWMODEL, 0},
    /* W3 Mag 60 alt burst: matching gold-white strobe */
    {1073, 156.0f, 3.40f, 1.40f, 0.40f, 1.10f, {1.00f, 0.82f, 0.46f}, 0.80f,
     N64C_LIGHT_MUZZLE | N64C_LIGHT_VIEWMODEL, 0},
};

/* Subtle, individually color-coded arena pickup glows (sorted strictly ascending by InstHdr_GetActorType id).
 * Low-to-moderate intensity and tight falloff so pickups feel jewel-like and readable without overpowering combat. */
static const N64cParticleLight g_pickup_table[] = {
    /* Health pickups (g_pickupHealthDefinitions: 0x06A5..0x06A8, 0x06B8..0x06BB) */
    {0x06A5u,  88.0f, 0.58f, 2.30f, 0.30f, 0.26f, {0.20f, 0.94f, 0.46f}, 1.0f, N64C_LIGHT_PICKUP, 0}, /* 2 health */
    {0x06A6u,  96.0f, 0.64f, 2.25f, 0.30f, 0.28f, {0.22f, 0.96f, 0.48f}, 1.0f, N64C_LIGHT_PICKUP, 0}, /* 10 health */
    {0x06A7u, 118.0f, 0.82f, 2.10f, 0.34f, 0.36f, {0.24f, 1.00f, 0.72f}, 1.0f, N64C_LIGHT_PICKUP, 0}, /* full health */
    {0x06A8u, 132.0f, 0.96f, 2.02f, 0.36f, 0.42f, {0.30f, 1.00f, 0.90f}, 1.0f, N64C_LIGHT_PICKUP, 0}, /* ultra health */
    {0x06B8u,  96.0f, 0.64f, 2.25f, 0.30f, 0.28f, {0.22f, 0.96f, 0.48f}, 1.0f, N64C_LIGHT_PICKUP, 0}, /* 10 health alt */
    {0x06B9u, 102.0f, 0.68f, 2.22f, 0.30f, 0.30f, {0.24f, 0.98f, 0.54f}, 1.0f, N64C_LIGHT_PICKUP, 0}, /* 15 health */
    {0x06BAu, 108.0f, 0.74f, 2.18f, 0.32f, 0.32f, {0.24f, 0.98f, 0.60f}, 1.0f, N64C_LIGHT_PICKUP, 0}, /* 25 health */
    {0x06BBu, 116.0f, 0.80f, 2.12f, 0.34f, 0.34f, {0.26f, 1.00f, 0.68f}, 1.0f, N64C_LIGHT_PICKUP, 0}, /* 50 health */

    /* Targeted / talisman & special utility pickups (0x0708..0x070B, 0x070F) */
    {0x0708u, 128.0f, 0.94f, 2.00f, 0.36f, 0.46f, {1.00f, 0.86f, 0.28f}, 1.0f, N64C_LIGHT_PICKUP, 0}, /* invincibility */
    {0x0709u, 124.0f, 0.88f, 2.04f, 0.36f, 0.44f, {0.42f, 0.88f, 1.00f}, 1.0f, N64C_LIGHT_PICKUP, 0}, /* plane walker */
    {0x070Au, 112.0f, 0.76f, 2.12f, 0.34f, 0.38f, {1.00f, 0.96f, 0.64f}, 1.0f, N64C_LIGHT_PICKUP, 0}, /* flashlight */
    {0x070Bu, 104.0f, 0.70f, 2.18f, 0.32f, 0.34f, {0.96f, 0.92f, 0.52f}, 1.0f, N64C_LIGHT_PICKUP, 0}, /* battery */
    {0x070Fu, 122.0f, 0.86f, 2.04f, 0.36f, 0.42f, {1.00f, 0.34f, 0.14f}, 1.0f, N64C_LIGHT_PICKUP, 0}, /* heart of fire */

    /* Power weapon pickups (g_pickupPowerupDefinitions: Bore, PFM Mine, Iron Claw, Sentry Turret) */
    {0x084Bu, 128.0f, 0.94f, 2.00f, 0.36f, 0.44f, {0.26f, 1.00f, 0.64f}, 1.0f, N64C_LIGHT_PICKUP, 0}, /* Cerebral Bore */
    {0x084Cu, 134.0f, 1.02f, 1.94f, 0.40f, 0.48f, {1.00f, 0.22f, 0.14f}, 1.0f, N64C_LIGHT_PICKUP, 0}, /* PFM Mine */
    {0x084Du, 128.0f, 0.94f, 2.00f, 0.36f, 0.46f, {0.34f, 0.68f, 1.00f}, 1.0f, N64C_LIGHT_PICKUP, 0}, /* Iron Claw */
    {0x084Fu, 128.0f, 0.94f, 2.00f, 0.36f, 0.44f, {1.00f, 0.48f, 0.18f}, 1.0f, N64C_LIGHT_PICKUP, 0}, /* Sentry Turret */

    /* Ammo class pickups (g_pickupWeaponDefinitions: energy, bullet, explosive rounds) */
    {0x0BC4u,  98.0f, 0.66f, 2.22f, 0.30f, 0.34f, {0.34f, 0.84f, 1.00f}, 1.0f, N64C_LIGHT_PICKUP, 0}, /* energy rounds */
    {0x0BC5u,  98.0f, 0.66f, 2.22f, 0.30f, 0.34f, {0.38f, 0.86f, 1.00f}, 1.0f, N64C_LIGHT_PICKUP, 0}, /* energy rounds */
    {0x0BC6u,  94.0f, 0.62f, 2.26f, 0.28f, 0.30f, {1.00f, 0.78f, 0.34f}, 1.0f, N64C_LIGHT_PICKUP, 0}, /* bullet rounds */
    {0x0BC7u,  94.0f, 0.62f, 2.26f, 0.28f, 0.30f, {1.00f, 0.78f, 0.34f}, 1.0f, N64C_LIGHT_PICKUP, 0}, /* bullet rounds */
    {0x0BC8u, 106.0f, 0.74f, 2.16f, 0.32f, 0.36f, {1.00f, 0.46f, 0.16f}, 1.0f, N64C_LIGHT_PICKUP, 0}, /* explosive rounds */
    {0x0BC9u, 106.0f, 0.74f, 2.16f, 0.32f, 0.36f, {1.00f, 0.46f, 0.16f}, 1.0f, N64C_LIGHT_PICKUP, 0}, /* explosive rounds */

    /* Special pickups (flags, power cores, shields: 0x0BD6..0x0BD8) */
    {0x0BD6u, 142.0f, 1.10f, 1.88f, 0.42f, 0.52f, {1.00f, 0.78f, 0.22f}, 1.0f, N64C_LIGHT_PICKUP, 0}, /* special / flag */
    {0x0BD7u, 146.0f, 1.14f, 1.86f, 0.42f, 0.54f, {0.90f, 0.34f, 1.00f}, 1.0f, N64C_LIGHT_PICKUP, 0}, /* power core */
    {0x0BD8u, 138.0f, 1.04f, 1.92f, 0.40f, 0.50f, {0.32f, 0.90f, 1.00f}, 1.0f, N64C_LIGHT_PICKUP, 0}, /* shield */

    /* Ammo pack / dropped weapon bundles (g_pickupAmmoDefinitions: 0x0BD9..0x0BE8) */
    {0x0BD9u,  96.0f, 0.64f, 2.24f, 0.28f, 0.32f, {1.00f, 0.76f, 0.32f}, 1.0f, N64C_LIGHT_PICKUP, 0},
    {0x0BDAu,  96.0f, 0.64f, 2.24f, 0.28f, 0.32f, {1.00f, 0.76f, 0.32f}, 1.0f, N64C_LIGHT_PICKUP, 0},
    {0x0BDBu,  96.0f, 0.64f, 2.24f, 0.28f, 0.32f, {1.00f, 0.76f, 0.32f}, 1.0f, N64C_LIGHT_PICKUP, 0},
    {0x0BDCu,  96.0f, 0.64f, 2.24f, 0.28f, 0.32f, {1.00f, 0.76f, 0.32f}, 1.0f, N64C_LIGHT_PICKUP, 0},
    {0x0BDDu,  96.0f, 0.64f, 2.24f, 0.28f, 0.32f, {1.00f, 0.76f, 0.32f}, 1.0f, N64C_LIGHT_PICKUP, 0},
    {0x0BDEu,  96.0f, 0.64f, 2.24f, 0.28f, 0.32f, {1.00f, 0.76f, 0.32f}, 1.0f, N64C_LIGHT_PICKUP, 0},
    {0x0BDFu,  96.0f, 0.64f, 2.24f, 0.28f, 0.32f, {1.00f, 0.76f, 0.32f}, 1.0f, N64C_LIGHT_PICKUP, 0},
    {0x0BE0u,  96.0f, 0.64f, 2.24f, 0.28f, 0.32f, {1.00f, 0.76f, 0.32f}, 1.0f, N64C_LIGHT_PICKUP, 0},
    {0x0BE1u,  96.0f, 0.64f, 2.24f, 0.28f, 0.32f, {1.00f, 0.76f, 0.32f}, 1.0f, N64C_LIGHT_PICKUP, 0},
    {0x0BE2u,  96.0f, 0.64f, 2.24f, 0.28f, 0.32f, {1.00f, 0.76f, 0.32f}, 1.0f, N64C_LIGHT_PICKUP, 0},
    {0x0BE3u,  96.0f, 0.64f, 2.24f, 0.28f, 0.32f, {1.00f, 0.76f, 0.32f}, 1.0f, N64C_LIGHT_PICKUP, 0},
    {0x0BE4u,  96.0f, 0.64f, 2.24f, 0.28f, 0.32f, {1.00f, 0.76f, 0.32f}, 1.0f, N64C_LIGHT_PICKUP, 0},
    {0x0BE5u,  96.0f, 0.64f, 2.24f, 0.28f, 0.32f, {1.00f, 0.76f, 0.32f}, 1.0f, N64C_LIGHT_PICKUP, 0},
    {0x0BE6u,  96.0f, 0.64f, 2.24f, 0.28f, 0.32f, {1.00f, 0.76f, 0.32f}, 1.0f, N64C_LIGHT_PICKUP, 0},
    {0x0BE7u,  96.0f, 0.64f, 2.24f, 0.28f, 0.32f, {1.00f, 0.76f, 0.32f}, 1.0f, N64C_LIGHT_PICKUP, 0},
    {0x0BE8u,  96.0f, 0.64f, 2.24f, 0.28f, 0.32f, {1.00f, 0.76f, 0.32f}, 1.0f, N64C_LIGHT_PICKUP, 0},

    /* Arena feathers / powerup modifiers (0x111C..0x1120, 0x1130..0x1134, 0x1194) */
    {0x111Cu, 126.0f, 0.90f, 2.02f, 0.36f, 0.44f, {0.30f, 0.76f, 1.00f}, 1.0f, N64C_LIGHT_PICKUP, 0},
    {0x111Du, 126.0f, 0.90f, 2.02f, 0.36f, 0.44f, {0.82f, 0.34f, 1.00f}, 1.0f, N64C_LIGHT_PICKUP, 0},
    {0x111Eu, 126.0f, 0.90f, 2.02f, 0.36f, 0.44f, {1.00f, 0.28f, 0.22f}, 1.0f, N64C_LIGHT_PICKUP, 0},
    {0x111Fu, 126.0f, 0.90f, 2.02f, 0.36f, 0.44f, {0.26f, 1.00f, 0.56f}, 1.0f, N64C_LIGHT_PICKUP, 0},
    {0x1120u, 126.0f, 0.90f, 2.02f, 0.36f, 0.44f, {1.00f, 0.80f, 0.26f}, 1.0f, N64C_LIGHT_PICKUP, 0},
    {0x1130u, 130.0f, 0.94f, 1.98f, 0.38f, 0.46f, {0.88f, 0.32f, 1.00f}, 1.0f, N64C_LIGHT_PICKUP, 0},
    {0x1131u, 130.0f, 0.94f, 1.98f, 0.38f, 0.46f, {0.36f, 0.86f, 1.00f}, 1.0f, N64C_LIGHT_PICKUP, 0},
    {0x1132u, 130.0f, 0.94f, 1.98f, 0.38f, 0.46f, {1.00f, 0.42f, 0.18f}, 1.0f, N64C_LIGHT_PICKUP, 0},
    {0x1133u, 130.0f, 0.94f, 1.98f, 0.38f, 0.46f, {0.34f, 1.00f, 0.66f}, 1.0f, N64C_LIGHT_PICKUP, 0},
    {0x1134u, 130.0f, 0.94f, 1.98f, 0.38f, 0.46f, {1.00f, 0.24f, 0.28f}, 1.0f, N64C_LIGHT_PICKUP, 0},
    {0x1194u, 136.0f, 1.00f, 1.94f, 0.40f, 0.50f, {1.00f, 0.74f, 0.20f}, 1.0f, N64C_LIGHT_PICKUP, 0},
};

/* Held weapon lights, one named descriptor per weapon that shines one.
 * The weapon actor's states: 0 reset (PLAYER_RESETPLAYERFORROUND.c), 1 ready (PLAYERAI_RESPAWNFRAGTAGPLAYER.c),
 * 2 release (WEAPON.c, PLAYER_DEATH.c), and from 3 the attack states Weapon_UpdateSpecialFireAndAmmo requests from
 * g_weaponActionRecords. The Warhammer has three attacks, states 3 to 5. */
static const N64cHeldWeaponLight g_held_weapon_lights[] = {
    /* Warhammer ("Red Hammer", weapon index 0): rich crimson-red energy aura at rest, surging during melee swings.
     * The hammer head rides at 0.92 of the eye height in the first person view. The aura lights the first person
     * hammer alone: the character holding it, seen by anyone, is never tinted. */
    {0, 3, 5, 0.92f,
     {0u, 205.0f, 1.52f, 1.52f, 0.46f, 0.74f, {1.00f, 0.10f, 0.06f}, 1.0f,
      N64C_LIGHT_MELEE | N64C_LIGHT_SHADOW | N64C_LIGHT_VIEWMODEL, 0},
     {0u, 305.0f, 2.42f, 1.38f, 0.54f, 0.88f, {1.00f, 0.13f, 0.08f}, 1.0f,
      N64C_LIGHT_MELEE | N64C_LIGHT_SHADOW | N64C_LIGHT_VIEWMODEL, 0}},
};

/* Pool light kinds. An effect light keeps the renderer defaults, as every pool light did before kinds. The player's
 * range lights are a steady directional lamp: a softer curve with little wall wrap so corridors read cleanly without
 * washing out combat lights. The mode light is a wider glow with more wrap and gleam. */
static const N64cWorldLightProfile g_world_light_profiles[N64C_WORLD_LIGHT_KIND_COUNT] = {
    [N64C_WORLD_LIGHT_EFFECT] = {N64C_LIGHT_FALLOFF_DEFAULT, N64C_LIGHT_WRAP_DEFAULT, N64C_LIGHT_SPEC_DEFAULT,
                                 N64C_LIGHT_WORLD | N64C_LIGHT_ROCKET | N64C_LIGHT_SHADOW},
    [N64C_WORLD_LIGHT_PLAYER_RANGE] = {1.85f, 0.24f, 0.48f, N64C_LIGHT_WORLD | N64C_LIGHT_SHADOW},
    [N64C_WORLD_LIGHT_PLAYER_MODE] = {1.75f, 0.30f, 0.56f, N64C_LIGHT_WORLD | N64C_LIGHT_SHADOW},
};

static const N64cParticleLight *bsearch_table(const N64cParticleLight *tbl, size_t n, unsigned type)
{
    size_t lo = 0, hi = n;
    while (lo < hi) {
        const size_t mid = lo + (hi - lo) / 2;
        if (tbl[mid].type == type) return &tbl[mid];
        if (tbl[mid].type < type) lo = mid + 1; else hi = mid;
    }
    return NULL;
}

const N64cParticleLight *n64c_particle_light_table(unsigned *count)
{
    *count = (unsigned)(sizeof g_table / sizeof g_table[0]);
    return g_table;
}

const N64cParticleLight *n64c_particle_light(unsigned type)
{
    return bsearch_table(g_table, sizeof g_table / sizeof g_table[0], type);
}

int n64c_particle_light_dark(unsigned type)
{
    size_t lo = 0, hi = sizeof g_dark_types / sizeof g_dark_types[0];
    while (lo < hi) {
        const size_t mid = lo + (hi - lo) / 2;
        if (g_dark_types[mid] == type) return 1;
        if (g_dark_types[mid] < type) lo = mid + 1; else hi = mid;
    }
    return 0;
}

const unsigned *n64c_particle_light_dark_table(unsigned *count)
{
    *count = (unsigned)(sizeof g_dark_types / sizeof g_dark_types[0]);
    return g_dark_types;
}

const N64cParticleLight *n64c_viewmodel_flash_light(unsigned type)
{
    return bsearch_table(g_viewmodel_flash_table, sizeof g_viewmodel_flash_table / sizeof g_viewmodel_flash_table[0],
                         type);
}

const N64cParticleLight *n64c_viewmodel_flash_light_table(unsigned *count)
{
    *count = (unsigned)(sizeof g_viewmodel_flash_table / sizeof g_viewmodel_flash_table[0]);
    return g_viewmodel_flash_table;
}

const N64cParticleLight *n64c_pickup_light_table(unsigned *count)
{
    *count = (unsigned)(sizeof g_pickup_table / sizeof g_pickup_table[0]);
    return g_pickup_table;
}

const N64cParticleLight *n64c_pickup_light(unsigned actor_type)
{
    return bsearch_table(g_pickup_table, sizeof g_pickup_table / sizeof g_pickup_table[0], actor_type);
}

const N64cHeldWeaponLight *n64c_held_weapon_light(int weapon_id)
{
    for (size_t i = 0; i < sizeof g_held_weapon_lights / sizeof g_held_weapon_lights[0]; ++i) {
        if (g_held_weapon_lights[i].weapon_id == weapon_id)
            return &g_held_weapon_lights[i];
    }
    return NULL;
}

const N64cParticleLight *n64c_held_weapon_light_profile(const N64cHeldWeaponLight *weapon, int motion_state)
{
    if (weapon == NULL)
        return NULL;
    const int swinging = motion_state >= weapon->attack_state_first && motion_state <= weapon->attack_state_last;
    return swinging ? &weapon->view_swing : &weapon->view_idle;
}

const N64cWorldLightProfile *n64c_world_light_profile(unsigned kind)
{
    if (kind >= N64C_WORLD_LIGHT_KIND_COUNT)
        return NULL;
    return &g_world_light_profiles[kind];
}

void n64c_flare_lifetime_decay(float elapsed, float total,
                               float *intensity_scale, float *radius_scale)
{
    float i_scale = 1.0f;
    float r_scale = 1.0f;
    if (isfinite(elapsed) && isfinite(total) && total > 1.0f) {
        float u = elapsed / total;
        if (u < 0.0f) u = 0.0f;
        if (u > 1.0f) u = 1.0f;
        const float rem = 1.0f - u;
        /* Smooth cubic Hermite decay (zero slope at spawn and expiry): holds luminous early,
         * then fades intensity slowly to 0 while contracting radius cleanly without an abrupt cut. */
        const float s = rem * rem * (3.0f - 2.0f * rem);
        i_scale = s;
        r_scale = 0.25f + 0.75f * sqrtf(s);
    }
    if (intensity_scale) *intensity_scale = i_scale;
    if (radius_scale) *radius_scale = r_scale;
}
