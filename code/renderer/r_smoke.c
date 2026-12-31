/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "r_smoke.h"
#include "qcommon/com_curves.h"

#include <assert.h>
#include <math.h>
#include <stdatomic.h>

#include "r_rig.h"

static constexpr float UNITS = (float)R_RIG_UNITS_PER_METRE;
static constexpr float TURN = 6.2831853f;
static constexpr float DEFAULT_SWELL_SECONDS = 0.4f;
static constexpr float DEFAULT_PEAK_ALPHA = 0.72f;
static constexpr float PUFF_STAGGER = 0.06f;
static constexpr float WISP_STAGGER = 0.03f;
static constexpr float FIRST_RADIUS_METRES = 0.8f, GROWTH_METRES = 1.6f;
static constexpr float LIFT_METRES = 0.5f;
static constexpr float BLAST_FOOT_SHARE = 0.4f;
static constexpr float WISP_FOOT_SHARE = 0.15f;
static constexpr float GOLDEN_TURN = 0.381966f; /* of a whole turn, from one puff to the next */
static constexpr float OFF_WALL_METRES = 0.4f;  /* as the cartridge stands its blasts off the surface */
static constexpr float HOLD = 1.4f;             /* above 1 a puff keeps its full alpha for the first part of its life */
static constexpr float NEAR_GONE_METRES = 0.4f, NEAR_FULL_METRES = 1.8f;

/** Named Rage Wars weapon smoke, muzzle wisp, impact dust and vapor profiles. */
typedef enum SmokePreset {
    PRESET_ROCKET_BLAST,    /* 1006, 1070, 1072, 1206: heavy lingering fire-to-soot warhead/mine plume */
    PRESET_GRENADE_BLAST,   /* 1016: tighter dustier ochre-charcoal grenade plume */
    PRESET_MEDIUM_BLAST,    /* 100, 1002: fighter/medium blast plume */
    PRESET_TEKBOW_BLAST,    /* 1001: compact crisp golden-amber Tek Bow blast puff */
    PRESET_ROCKET_LAUNCH,   /* 1004, 1204: rocket launcher backblast puff */
    PRESET_GRENADE_LAUNCH,  /* 1015, 1225: grenade launcher cordite thump */
    PRESET_TEKBOW_LAUNCH,   /* 1003, 1201: explosive arrow ignition wisp */
    PRESET_TEKBOW_BOLT,     /* 1000, 1200: emerald-cyan Tek Bow energy wisp */
    PRESET_MAG60_SHOT,      /* 1009, 1211: delicate warm-white Mag 60 cordite wisp */
    PRESET_MAG60_BURST,     /* 1073, 1212, 1066: fuller Mag 60 burst wisp */
    PRESET_RIFLE_SHOT,      /* 1075, 1217, 1067, 1068: tactical Assault Rifle wisp */
    PRESET_RIFLE_SCOPED,    /* 1079, 1218: crisp thin precision rifle wisp */
    PRESET_SHOTGUN_SHOT,    /* 7: wider punchy close-quarters shotgun powder cloud */
    PRESET_SHREDDER_SHOT,   /* 1081, 1220: hot amber Shredder heavy shell cloud */
    PRESET_MINIGUN_SHOT,    /* 1017, 1227, 1065: light fast-clearing rotary barrel haze */
    PRESET_IMPACT_DUST,     /* 1010, 1283..1286 & ballistic wall hits: crisp stone/spark dust puff */
    PRESET_PLASMA_VAPOR,    /* 1013, 1046, 1221: electric cyan-blue plasma vapor */
    PRESET_FREEZE_MIST,     /* 1029, 1242: glacial blue cryo mist */
    PRESET_FREEZE_NOVA,     /* 1051, 1245: expanding glacial cryo-nova mist */
    PRESET_EMACIATOR_VAPOR, /* 1019, 1021, 1229, 1231: ultraviolet energy haze */
    PRESET_EMACIATOR_SURGE, /* 1022, 1232: crimson-violet drain nova vapor */
    PRESET_INFLATOR_VAPOR,  /* 1032, 1248: bio-lime pressure vapor */
    PRESET_INFLATOR_BURST,  /* 1074, 1251: toxic-emerald expansion vapor */
    PRESET_BURSTER_VAPOR,   /* 1023, 1233: crimson-amber bio vapor */
    PRESET_BURSTER_BURST,   /* 1049, 1235: deep acid-crimson bio burst */
    PRESET_BORE_VAPOR,      /* 297: surgical emerald-teal Bore wisp */
    PRESET_FLARE_SMOKE,     /* 1025, 1027: luminous chartreuse flare smoke */
    PRESET_GAS_HAZE,        /* 1061, 1226: muted toxic-teal tranquilizer mist */
    PRESET_EMP_PULSE,       /* 87: electric-cyan EMP discharge vapor */
    PRESET_RAZOR_SHIMMER,   /* 1044, 1069: faint steel-cyan air shimmer */
    PRESET_COUNT
} SmokePreset;

static const R_SmokeProfile k_presets[PRESET_COUNT] = {
    [PRESET_ROCKET_BLAST] = {.style = R_SMOKE_STYLE_BLAST, .puffs = 6, .scale = 1.8f, .alpha = 0.72f,
                             .life_min = 2.5f, .life_max = 4.0f, .swell = 0.40f, .spread = 1.15f, .rise = 0.80f,
                             .start_light = {1.00f, 0.80f, 0.52f}, .start_dark = {0.62f, 0.27f, 0.09f},
                             .mid_light = {0.78f, 0.75f, 0.70f}, .mid_dark = {0.20f, 0.185f, 0.17f},
                             .end_light = {0.50f, 0.48f, 0.46f}, .end_dark = {0.08f, 0.077f, 0.073f},
                             .cool_seconds = 0.70f, .settle_seconds = 2.40f, .dedup_metres = 1.0f, .dedup_seconds = 0.30f},
    [PRESET_GRENADE_BLAST] = {.style = R_SMOKE_STYLE_BLAST, .puffs = 5, .scale = 1.45f, .alpha = 0.66f,
                              .life_min = 2.0f, .life_max = 3.3f, .swell = 0.35f, .spread = 1.05f, .rise = 0.68f,
                              .start_light = {1.00f, 0.78f, 0.46f}, .start_dark = {0.56f, 0.30f, 0.12f},
                              .mid_light = {0.74f, 0.70f, 0.62f}, .mid_dark = {0.24f, 0.22f, 0.19f},
                              .end_light = {0.48f, 0.46f, 0.43f}, .end_dark = {0.11f, 0.105f, 0.095f},
                              .cool_seconds = 0.55f, .settle_seconds = 1.90f, .dedup_metres = 0.9f, .dedup_seconds = 0.25f},
    [PRESET_MEDIUM_BLAST] = {.style = R_SMOKE_STYLE_BLAST, .puffs = 5, .scale = 1.2f, .alpha = 0.64f,
                             .life_min = 1.8f, .life_max = 2.9f, .swell = 0.32f, .spread = 0.95f, .rise = 0.65f,
                             .start_light = {1.00f, 0.82f, 0.50f}, .start_dark = {0.60f, 0.28f, 0.10f},
                             .mid_light = {0.76f, 0.74f, 0.70f}, .mid_dark = {0.22f, 0.20f, 0.18f},
                             .end_light = {0.52f, 0.50f, 0.48f}, .end_dark = {0.12f, 0.115f, 0.11f},
                             .cool_seconds = 0.50f, .settle_seconds = 1.70f, .dedup_metres = 0.9f, .dedup_seconds = 0.25f},
    [PRESET_TEKBOW_BLAST] = {.style = R_SMOKE_STYLE_BLAST, .puffs = 4, .scale = 0.95f, .alpha = 0.56f,
                             .life_min = 1.2f, .life_max = 2.1f, .swell = 0.24f, .spread = 0.78f, .rise = 0.55f,
                             .start_light = {1.00f, 0.88f, 0.54f}, .start_dark = {0.68f, 0.38f, 0.12f},
                             .mid_light = {0.82f, 0.80f, 0.76f}, .mid_dark = {0.34f, 0.33f, 0.31f},
                             .end_light = {0.68f, 0.68f, 0.66f}, .end_dark = {0.26f, 0.26f, 0.25f},
                             .cool_seconds = 0.35f, .settle_seconds = 1.00f, .dedup_metres = 0.8f, .dedup_seconds = 0.20f},
    [PRESET_ROCKET_LAUNCH] = {.style = R_SMOKE_STYLE_WISP, .puffs = 3, .scale = 0.45f, .alpha = 0.42f,
                              .life_min = 0.60f, .life_max = 1.10f, .swell = 0.12f, .spread = 0.28f, .rise = 0.45f,
                              .start_light = {1.00f, 0.84f, 0.62f}, .start_dark = {0.54f, 0.36f, 0.22f},
                              .mid_light = {0.84f, 0.82f, 0.78f}, .mid_dark = {0.38f, 0.36f, 0.34f},
                              .end_light = {0.72f, 0.72f, 0.70f}, .end_dark = {0.30f, 0.30f, 0.29f},
                              .cool_seconds = 0.20f, .settle_seconds = 0.55f, .dedup_metres = 0.4f, .dedup_seconds = 0.12f},
    [PRESET_GRENADE_LAUNCH] = {.style = R_SMOKE_STYLE_WISP, .puffs = 2, .scale = 0.32f, .alpha = 0.34f,
                               .life_min = 0.45f, .life_max = 0.85f, .swell = 0.10f, .spread = 0.20f, .rise = 0.38f,
                               .start_light = {0.96f, 0.86f, 0.70f}, .start_dark = {0.48f, 0.38f, 0.28f},
                               .mid_light = {0.82f, 0.80f, 0.76f}, .mid_dark = {0.38f, 0.37f, 0.35f},
                               .end_light = {0.74f, 0.74f, 0.72f}, .end_dark = {0.32f, 0.32f, 0.30f},
                               .cool_seconds = 0.18f, .settle_seconds = 0.45f, .dedup_metres = 0.35f, .dedup_seconds = 0.10f},
    [PRESET_TEKBOW_LAUNCH] = {.style = R_SMOKE_STYLE_WISP, .puffs = 2, .scale = 0.28f, .alpha = 0.34f,
                              .life_min = 0.45f, .life_max = 0.80f, .swell = 0.08f, .spread = 0.18f, .rise = 0.32f,
                              .start_light = {1.00f, 0.86f, 0.52f}, .start_dark = {0.60f, 0.38f, 0.16f},
                              .mid_light = {0.86f, 0.84f, 0.78f}, .mid_dark = {0.42f, 0.40f, 0.36f},
                              .end_light = {0.76f, 0.76f, 0.74f}, .end_dark = {0.34f, 0.34f, 0.32f},
                              .cool_seconds = 0.16f, .settle_seconds = 0.40f, .dedup_metres = 0.30f, .dedup_seconds = 0.10f},
    [PRESET_TEKBOW_BOLT] = {.style = R_SMOKE_STYLE_VAPOR, .puffs = 2, .scale = 0.22f, .alpha = 0.32f,
                            .life_min = 0.35f, .life_max = 0.65f, .swell = 0.07f, .spread = 0.14f, .rise = 0.24f,
                            .start_light = {0.58f, 1.00f, 0.84f}, .start_dark = {0.16f, 0.54f, 0.42f},
                            .mid_light = {0.70f, 0.94f, 0.88f}, .mid_dark = {0.26f, 0.48f, 0.44f},
                            .end_light = {0.76f, 0.88f, 0.86f}, .end_dark = {0.32f, 0.42f, 0.42f},
                            .cool_seconds = 0.15f, .settle_seconds = 0.35f, .dedup_metres = 0.25f, .dedup_seconds = 0.08f},
    [PRESET_MAG60_SHOT] = {.style = R_SMOKE_STYLE_WISP, .puffs = 2, .scale = 0.20f, .alpha = 0.28f,
                           .life_min = 0.35f, .life_max = 0.65f, .swell = 0.08f, .spread = 0.14f, .rise = 0.35f,
                           .start_light = {0.98f, 0.94f, 0.84f}, .start_dark = {0.48f, 0.45f, 0.40f},
                           .mid_light = {0.86f, 0.86f, 0.84f}, .mid_dark = {0.40f, 0.40f, 0.39f},
                           .end_light = {0.78f, 0.80f, 0.82f}, .end_dark = {0.34f, 0.35f, 0.36f},
                           .cool_seconds = 0.14f, .settle_seconds = 0.32f, .dedup_metres = 0.25f, .dedup_seconds = 0.06f},
    [PRESET_MAG60_BURST] = {.style = R_SMOKE_STYLE_WISP, .puffs = 3, .scale = 0.25f, .alpha = 0.34f,
                            .life_min = 0.45f, .life_max = 0.80f, .swell = 0.08f, .spread = 0.18f, .rise = 0.40f,
                            .start_light = {1.00f, 0.90f, 0.72f}, .start_dark = {0.50f, 0.43f, 0.34f},
                            .mid_light = {0.86f, 0.85f, 0.82f}, .mid_dark = {0.38f, 0.38f, 0.37f},
                            .end_light = {0.76f, 0.78f, 0.80f}, .end_dark = {0.32f, 0.33f, 0.34f},
                            .cool_seconds = 0.16f, .settle_seconds = 0.38f, .dedup_metres = 0.30f, .dedup_seconds = 0.08f},
    [PRESET_RIFLE_SHOT] = {.style = R_SMOKE_STYLE_WISP, .puffs = 2, .scale = 0.22f, .alpha = 0.26f,
                           .life_min = 0.35f, .life_max = 0.65f, .swell = 0.08f, .spread = 0.16f, .rise = 0.36f,
                           .start_light = {0.98f, 0.90f, 0.74f}, .start_dark = {0.46f, 0.41f, 0.34f},
                           .mid_light = {0.84f, 0.84f, 0.82f}, .mid_dark = {0.38f, 0.38f, 0.36f},
                           .end_light = {0.76f, 0.78f, 0.78f}, .end_dark = {0.32f, 0.32f, 0.33f},
                           .cool_seconds = 0.14f, .settle_seconds = 0.32f, .dedup_metres = 0.30f, .dedup_seconds = 0.08f},
    [PRESET_RIFLE_SCOPED] = {.style = R_SMOKE_STYLE_WISP, .puffs = 2, .scale = 0.18f, .alpha = 0.24f,
                             .life_min = 0.40f, .life_max = 0.70f, .swell = 0.08f, .spread = 0.12f, .rise = 0.38f,
                             .start_light = {0.96f, 0.95f, 0.88f}, .start_dark = {0.46f, 0.45f, 0.42f},
                             .mid_light = {0.86f, 0.87f, 0.88f}, .mid_dark = {0.38f, 0.39f, 0.40f},
                             .end_light = {0.78f, 0.80f, 0.82f}, .end_dark = {0.34f, 0.35f, 0.36f},
                             .cool_seconds = 0.15f, .settle_seconds = 0.35f, .dedup_metres = 0.25f, .dedup_seconds = 0.08f},
    [PRESET_SHOTGUN_SHOT] = {.style = R_SMOKE_STYLE_WISP, .puffs = 3, .scale = 0.36f, .alpha = 0.38f,
                             .life_min = 0.55f, .life_max = 1.05f, .swell = 0.10f, .spread = 0.26f, .rise = 0.42f,
                             .start_light = {0.98f, 0.84f, 0.62f}, .start_dark = {0.50f, 0.38f, 0.26f},
                             .mid_light = {0.82f, 0.80f, 0.76f}, .mid_dark = {0.36f, 0.35f, 0.33f},
                             .end_light = {0.72f, 0.72f, 0.70f}, .end_dark = {0.28f, 0.28f, 0.27f},
                             .cool_seconds = 0.20f, .settle_seconds = 0.50f, .dedup_metres = 0.45f, .dedup_seconds = 0.09f},
    [PRESET_SHREDDER_SHOT] = {.style = R_SMOKE_STYLE_WISP, .puffs = 3, .scale = 0.44f, .alpha = 0.44f,
                              .life_min = 0.70f, .life_max = 1.25f, .swell = 0.12f, .spread = 0.30f, .rise = 0.48f,
                              .start_light = {1.00f, 0.76f, 0.48f}, .start_dark = {0.58f, 0.30f, 0.16f},
                              .mid_light = {0.80f, 0.76f, 0.72f}, .mid_dark = {0.34f, 0.32f, 0.30f},
                              .end_light = {0.68f, 0.66f, 0.64f}, .end_dark = {0.24f, 0.23f, 0.22f},
                              .cool_seconds = 0.24f, .settle_seconds = 0.60f, .dedup_metres = 0.45f, .dedup_seconds = 0.10f},
    [PRESET_MINIGUN_SHOT] = {.style = R_SMOKE_STYLE_WISP, .puffs = 2, .scale = 0.26f, .alpha = 0.24f,
                             .life_min = 0.35f, .life_max = 0.65f, .swell = 0.08f, .spread = 0.20f, .rise = 0.40f,
                             .start_light = {0.98f, 0.86f, 0.64f}, .start_dark = {0.48f, 0.39f, 0.28f},
                             .mid_light = {0.82f, 0.81f, 0.78f}, .mid_dark = {0.36f, 0.36f, 0.34f},
                             .end_light = {0.74f, 0.74f, 0.72f}, .end_dark = {0.30f, 0.30f, 0.29f},
                             .cool_seconds = 0.14f, .settle_seconds = 0.32f, .dedup_metres = 0.40f, .dedup_seconds = 0.12f},
    [PRESET_IMPACT_DUST] = {.style = R_SMOKE_STYLE_DUST, .puffs = 2, .scale = 0.24f, .alpha = 0.36f,
                            .life_min = 0.35f, .life_max = 0.70f, .swell = 0.06f, .spread = 0.18f, .rise = 0.18f,
                            .start_light = {0.94f, 0.88f, 0.74f}, .start_dark = {0.48f, 0.42f, 0.34f},
                            .mid_light = {0.78f, 0.75f, 0.70f}, .mid_dark = {0.36f, 0.34f, 0.31f},
                            .end_light = {0.68f, 0.66f, 0.62f}, .end_dark = {0.28f, 0.27f, 0.25f},
                            .cool_seconds = 0.12f, .settle_seconds = 0.32f, .dedup_metres = 0.30f, .dedup_seconds = 0.08f},
    [PRESET_PLASMA_VAPOR] = {.style = R_SMOKE_STYLE_VAPOR, .puffs = 2, .scale = 0.28f, .alpha = 0.34f,
                             .life_min = 0.40f, .life_max = 0.75f, .swell = 0.08f, .spread = 0.18f, .rise = 0.26f,
                             .start_light = {0.50f, 0.88f, 1.00f}, .start_dark = {0.14f, 0.42f, 0.68f},
                             .mid_light = {0.68f, 0.90f, 0.98f}, .mid_dark = {0.24f, 0.44f, 0.58f},
                             .end_light = {0.78f, 0.88f, 0.92f}, .end_dark = {0.32f, 0.40f, 0.46f},
                             .cool_seconds = 0.18f, .settle_seconds = 0.38f, .dedup_metres = 0.30f, .dedup_seconds = 0.08f},
    [PRESET_FREEZE_MIST] = {.style = R_SMOKE_STYLE_VAPOR, .puffs = 2, .scale = 0.32f, .alpha = 0.36f,
                            .life_min = 0.55f, .life_max = 0.95f, .swell = 0.10f, .spread = 0.22f, .rise = -0.10f,
                            .start_light = {0.74f, 0.94f, 1.00f}, .start_dark = {0.28f, 0.58f, 0.76f},
                            .mid_light = {0.82f, 0.95f, 1.00f}, .mid_dark = {0.38f, 0.56f, 0.68f},
                            .end_light = {0.88f, 0.94f, 0.98f}, .end_dark = {0.44f, 0.54f, 0.60f},
                            .cool_seconds = 0.22f, .settle_seconds = 0.45f, .dedup_metres = 0.35f, .dedup_seconds = 0.10f},
    [PRESET_FREEZE_NOVA] = {.style = R_SMOKE_STYLE_VAPOR, .puffs = 4, .scale = 0.80f, .alpha = 0.48f,
                            .life_min = 0.80f, .life_max = 1.50f, .swell = 0.18f, .spread = 0.58f, .rise = -0.15f,
                            .start_light = {0.76f, 0.96f, 1.00f}, .start_dark = {0.26f, 0.58f, 0.80f},
                            .mid_light = {0.84f, 0.95f, 1.00f}, .mid_dark = {0.36f, 0.54f, 0.68f},
                            .end_light = {0.88f, 0.94f, 0.98f}, .end_dark = {0.42f, 0.52f, 0.58f},
                            .cool_seconds = 0.30f, .settle_seconds = 0.75f, .dedup_metres = 0.70f, .dedup_seconds = 0.20f},
    [PRESET_EMACIATOR_VAPOR] = {.style = R_SMOKE_STYLE_VAPOR, .puffs = 2, .scale = 0.28f, .alpha = 0.34f,
                                .life_min = 0.40f, .life_max = 0.75f, .swell = 0.08f, .spread = 0.18f, .rise = 0.28f,
                                .start_light = {0.88f, 0.50f, 1.00f}, .start_dark = {0.44f, 0.14f, 0.62f},
                                .mid_light = {0.82f, 0.62f, 0.94f}, .mid_dark = {0.38f, 0.22f, 0.50f},
                                .end_light = {0.76f, 0.68f, 0.84f}, .end_dark = {0.32f, 0.26f, 0.38f},
                                .cool_seconds = 0.18f, .settle_seconds = 0.38f, .dedup_metres = 0.30f, .dedup_seconds = 0.09f},
    [PRESET_EMACIATOR_SURGE] = {.style = R_SMOKE_STYLE_VAPOR, .puffs = 4, .scale = 0.72f, .alpha = 0.46f,
                                .life_min = 0.75f, .life_max = 1.35f, .swell = 0.16f, .spread = 0.52f, .rise = 0.40f,
                                .start_light = {0.96f, 0.46f, 1.00f}, .start_dark = {0.52f, 0.12f, 0.64f},
                                .mid_light = {0.84f, 0.58f, 0.92f}, .mid_dark = {0.38f, 0.20f, 0.48f},
                                .end_light = {0.74f, 0.64f, 0.80f}, .end_dark = {0.30f, 0.24f, 0.36f},
                                .cool_seconds = 0.28f, .settle_seconds = 0.68f, .dedup_metres = 0.65f, .dedup_seconds = 0.18f},
    [PRESET_INFLATOR_VAPOR] = {.style = R_SMOKE_STYLE_VAPOR, .puffs = 2, .scale = 0.30f, .alpha = 0.36f,
                               .life_min = 0.45f, .life_max = 0.85f, .swell = 0.09f, .spread = 0.20f, .rise = 0.30f,
                               .start_light = {0.64f, 1.00f, 0.44f}, .start_dark = {0.22f, 0.54f, 0.14f},
                               .mid_light = {0.72f, 0.92f, 0.58f}, .mid_dark = {0.28f, 0.46f, 0.22f},
                               .end_light = {0.74f, 0.84f, 0.68f}, .end_dark = {0.30f, 0.38f, 0.28f},
                               .cool_seconds = 0.20f, .settle_seconds = 0.42f, .dedup_metres = 0.30f, .dedup_seconds = 0.09f},
    [PRESET_INFLATOR_BURST] = {.style = R_SMOKE_STYLE_VAPOR, .puffs = 4, .scale = 0.75f, .alpha = 0.46f,
                               .life_min = 0.80f, .life_max = 1.45f, .swell = 0.18f, .spread = 0.56f, .rise = 0.42f,
                               .start_light = {0.56f, 1.00f, 0.52f}, .start_dark = {0.18f, 0.56f, 0.22f},
                               .mid_light = {0.68f, 0.90f, 0.64f}, .mid_dark = {0.26f, 0.46f, 0.28f},
                               .end_light = {0.72f, 0.82f, 0.70f}, .end_dark = {0.28f, 0.36f, 0.30f},
                               .cool_seconds = 0.30f, .settle_seconds = 0.72f, .dedup_metres = 0.65f, .dedup_seconds = 0.18f},
    [PRESET_BURSTER_VAPOR] = {.style = R_SMOKE_STYLE_VAPOR, .puffs = 2, .scale = 0.26f, .alpha = 0.34f,
                              .life_min = 0.40f, .life_max = 0.75f, .swell = 0.08f, .spread = 0.16f, .rise = 0.24f,
                              .start_light = {1.00f, 0.50f, 0.36f}, .start_dark = {0.56f, 0.14f, 0.10f},
                              .mid_light = {0.86f, 0.58f, 0.50f}, .mid_dark = {0.40f, 0.20f, 0.18f},
                              .end_light = {0.74f, 0.62f, 0.58f}, .end_dark = {0.30f, 0.24f, 0.22f},
                              .cool_seconds = 0.18f, .settle_seconds = 0.36f, .dedup_metres = 0.30f, .dedup_seconds = 0.09f},
    [PRESET_BURSTER_BURST] = {.style = R_SMOKE_STYLE_VAPOR, .puffs = 4, .scale = 0.65f, .alpha = 0.46f,
                              .life_min = 0.70f, .life_max = 1.25f, .swell = 0.15f, .spread = 0.48f, .rise = 0.35f,
                              .start_light = {1.00f, 0.42f, 0.44f}, .start_dark = {0.58f, 0.10f, 0.14f},
                              .mid_light = {0.84f, 0.54f, 0.54f}, .mid_dark = {0.38f, 0.18f, 0.20f},
                              .end_light = {0.72f, 0.60f, 0.60f}, .end_dark = {0.28f, 0.22f, 0.22f},
                              .cool_seconds = 0.25f, .settle_seconds = 0.60f, .dedup_metres = 0.60f, .dedup_seconds = 0.18f},
    [PRESET_BORE_VAPOR] = {.style = R_SMOKE_STYLE_VAPOR, .puffs = 2, .scale = 0.24f, .alpha = 0.30f,
                           .life_min = 0.35f, .life_max = 0.60f, .swell = 0.07f, .spread = 0.15f, .rise = 0.22f,
                           .start_light = {0.48f, 1.00f, 0.74f}, .start_dark = {0.14f, 0.52f, 0.34f},
                           .mid_light = {0.64f, 0.90f, 0.78f}, .mid_dark = {0.24f, 0.44f, 0.36f},
                           .end_light = {0.72f, 0.84f, 0.78f}, .end_dark = {0.30f, 0.38f, 0.36f},
                           .cool_seconds = 0.14f, .settle_seconds = 0.30f, .dedup_metres = 0.25f, .dedup_seconds = 0.08f},
    [PRESET_FLARE_SMOKE] = {.style = R_SMOKE_STYLE_VAPOR, .puffs = 3, .scale = 0.34f, .alpha = 0.38f,
                            .life_min = 0.70f, .life_max = 1.25f, .swell = 0.14f, .spread = 0.22f, .rise = 0.50f,
                            .start_light = {0.72f, 1.00f, 0.48f}, .start_dark = {0.26f, 0.54f, 0.16f},
                            .mid_light = {0.78f, 0.92f, 0.64f}, .mid_dark = {0.32f, 0.46f, 0.24f},
                            .end_light = {0.76f, 0.82f, 0.72f}, .end_dark = {0.30f, 0.36f, 0.28f},
                            .cool_seconds = 0.26f, .settle_seconds = 0.60f, .dedup_metres = 0.35f, .dedup_seconds = 0.12f},
    [PRESET_GAS_HAZE] = {.style = R_SMOKE_STYLE_VAPOR, .puffs = 4, .scale = 0.65f, .alpha = 0.40f,
                         .life_min = 1.00f, .life_max = 1.80f, .swell = 0.25f, .spread = 0.50f, .rise = 0.15f,
                         .start_light = {0.58f, 0.94f, 0.76f}, .start_dark = {0.20f, 0.48f, 0.36f},
                         .mid_light = {0.66f, 0.88f, 0.76f}, .mid_dark = {0.26f, 0.42f, 0.36f},
                         .end_light = {0.70f, 0.80f, 0.74f}, .end_dark = {0.28f, 0.36f, 0.32f},
                         .cool_seconds = 0.40f, .settle_seconds = 0.90f, .dedup_metres = 0.60f, .dedup_seconds = 0.20f},
    [PRESET_EMP_PULSE] = {.style = R_SMOKE_STYLE_VAPOR, .puffs = 4, .scale = 0.70f, .alpha = 0.42f,
                          .life_min = 0.60f, .life_max = 1.10f, .swell = 0.14f, .spread = 0.55f, .rise = 0.20f,
                          .start_light = {0.56f, 0.90f, 1.00f}, .start_dark = {0.16f, 0.44f, 0.68f},
                          .mid_light = {0.72f, 0.90f, 0.98f}, .mid_dark = {0.26f, 0.42f, 0.56f},
                          .end_light = {0.78f, 0.86f, 0.92f}, .end_dark = {0.32f, 0.38f, 0.44f},
                          .cool_seconds = 0.22f, .settle_seconds = 0.55f, .dedup_metres = 0.60f, .dedup_seconds = 0.18f},
    [PRESET_RAZOR_SHIMMER] = {.style = R_SMOKE_STYLE_VAPOR, .puffs = 2, .scale = 0.20f, .alpha = 0.22f,
                              .life_min = 0.25f, .life_max = 0.45f, .swell = 0.05f, .spread = 0.12f, .rise = 0.12f,
                              .start_light = {0.76f, 0.92f, 1.00f}, .start_dark = {0.34f, 0.48f, 0.58f},
                              .mid_light = {0.80f, 0.90f, 0.96f}, .mid_dark = {0.38f, 0.46f, 0.52f},
                              .end_light = {0.82f, 0.88f, 0.92f}, .end_dark = {0.40f, 0.44f, 0.48f},
                              .cool_seconds = 0.10f, .settle_seconds = 0.20f, .dedup_metres = 0.25f, .dedup_seconds = 0.08f},
};

/* Strictly sorted ascending by cartridge effect type for O(log N) lookup. */
static const struct {
    unsigned type;
    SmokePreset preset;
} k_spawn_map[] = {
    {7, PRESET_SHOTGUN_SHOT},       /* Shotgun primary */
    {87, PRESET_EMP_PULSE},         /* EMP / mine-clearing pulse */
    {100, PRESET_MEDIUM_BLAST},     /* fighter explosion */
    {297, PRESET_BORE_VAPOR},       /* Cerebral Bore */
    {1000, PRESET_TEKBOW_BOLT},     /* Tek Crossbow primary */
    {1001, PRESET_TEKBOW_BLAST},    /* Tek Bow / small fireball explosion */
    {1002, PRESET_MEDIUM_BLAST},    /* medium/heavy explosion */
    {1003, PRESET_TEKBOW_LAUNCH},   /* Tek Crossbow alt explosive arrow launch */
    {1004, PRESET_ROCKET_LAUNCH},   /* Scorpion Rocket Launcher launch */
    {1006, PRESET_ROCKET_BLAST},    /* Rocket / warhead / mine detonation */
    {1009, PRESET_MAG60_SHOT},      /* Mag 60 primary */
    {1010, PRESET_IMPACT_DUST},     /* ricochet / impact puff */
    {1013, PRESET_PLASMA_VAPOR},    /* Plasma Rifle primary */
    {1015, PRESET_GRENADE_LAUNCH},  /* Grenade Launcher primary launch */
    {1016, PRESET_GRENADE_BLAST},   /* Grenade detonation */
    {1017, PRESET_MINIGUN_SHOT},    /* Minigun primary */
    {1019, PRESET_EMACIATOR_VAPOR}, /* Emaciator primary */
    {1021, PRESET_EMACIATOR_VAPOR}, /* Emaciator sustained beam */
    {1022, PRESET_EMACIATOR_SURGE}, /* Emaciator alt surge */
    {1023, PRESET_BURSTER_VAPOR},   /* Chest Burster primary */
    {1025, PRESET_FLARE_SMOKE},     /* Flare Gun primary */
    {1027, PRESET_FLARE_SMOKE},     /* Flare Gun alt super-flare */
    {1029, PRESET_FREEZE_MIST},     /* Freeze Gun primary */
    {1032, PRESET_INFLATOR_VAPOR},  /* Inflator primary */
    {1044, PRESET_RAZOR_SHIMMER},   /* Razor Wind primary */
    {1046, PRESET_PLASMA_VAPOR},    /* Plasma Rifle alt stream */
    {1049, PRESET_BURSTER_BURST},   /* Chest Burster alt burst */
    {1051, PRESET_FREEZE_NOVA},     /* Freeze Gun alt cryo-nova */
    {1061, PRESET_GAS_HAZE},        /* Grenade alt tranquilizer gas */
    {1065, PRESET_MINIGUN_SHOT},    /* first-person rapid muzzle flash */
    {1066, PRESET_MAG60_BURST},     /* Mag 60 burst flash */
    {1067, PRESET_RIFLE_SHOT},      /* Assault Rifle muzzle flash */
    {1068, PRESET_RIFLE_SHOT},      /* Assault Rifle secondary flash */
    {1069, PRESET_RAZOR_SHIMMER},   /* Razor Wind alt charged */
    {1070, PRESET_ROCKET_BLAST},    /* flare / warhead blast */
    {1072, PRESET_ROCKET_BLAST},    /* PFM mine blast */
    {1073, PRESET_MAG60_BURST},     /* Mag 60 alt burst */
    {1074, PRESET_INFLATOR_BURST},  /* Inflator alt burst */
    {1075, PRESET_RIFLE_SHOT},      /* Assault Rifle primary */
    {1079, PRESET_RIFLE_SCOPED},    /* Assault Rifle alt scoped */
    {1081, PRESET_SHREDDER_SHOT},   /* Shotgun alt Shredder */
    {1200, PRESET_TEKBOW_BOLT},     /* AI Tek Crossbow primary */
    {1201, PRESET_TEKBOW_LAUNCH},   /* AI Tek Crossbow alt */
    {1204, PRESET_ROCKET_LAUNCH},   /* AI Scorpion Rocket Launcher */
    {1206, PRESET_ROCKET_BLAST},    /* match rocket blast */
    {1211, PRESET_MAG60_SHOT},      /* AI Mag 60 primary */
    {1212, PRESET_MAG60_BURST},     /* AI Mag 60 alt */
    {1217, PRESET_RIFLE_SHOT},      /* AI Assault Rifle primary */
    {1218, PRESET_RIFLE_SCOPED},    /* AI Assault Rifle alt */
    {1220, PRESET_SHREDDER_SHOT},   /* AI Shredder */
    {1221, PRESET_PLASMA_VAPOR},    /* AI Plasma Rifle */
    {1225, PRESET_GRENADE_LAUNCH},  /* AI Grenade launch */
    {1226, PRESET_GAS_HAZE},        /* AI Tranquilizer gas */
    {1227, PRESET_MINIGUN_SHOT},    /* AI Minigun */
    {1229, PRESET_EMACIATOR_VAPOR}, /* AI Emaciator primary */
    {1231, PRESET_EMACIATOR_VAPOR}, /* AI Emaciator beam */
    {1232, PRESET_EMACIATOR_SURGE}, /* AI Emaciator alt */
    {1233, PRESET_BURSTER_VAPOR},   /* AI Chest Burster primary */
    {1235, PRESET_BURSTER_BURST},   /* AI Chest Burster alt */
    {1242, PRESET_FREEZE_MIST},     /* AI Freeze Gun primary */
    {1245, PRESET_FREEZE_NOVA},     /* AI Freeze Gun alt */
    {1248, PRESET_INFLATOR_VAPOR},  /* AI Inflator primary */
    {1251, PRESET_INFLATOR_BURST},  /* AI Inflator alt */
    {1283, PRESET_IMPACT_DUST},     /* metallic bullet impact spark 1 */
    {1284, PRESET_IMPACT_DUST},     /* metallic bullet impact spark 2 */
    {1285, PRESET_IMPACT_DUST},     /* metallic bullet impact spark 3 */
    {1286, PRESET_IMPACT_DUST},     /* metallic bullet impact spark 4 */
};

typedef struct Puff {
    float offset[3];
    float delay, life, turn, spin;
} Puff;

typedef struct Plume {
    float origin[3];
    float age, end;
    R_SmokeProfile profile;
    Puff puffs[R_SMOKE_PUFFS];
    bool live;
} Plume;

static atomic_int g_particles_level = R_PARTICLES_ENHANCED;
static Plume s_plumes[R_SMOKE_PLUMES];
static uint32_t s_random = 0x6C078965u;

static float random_unit(void) {
    s_random ^= s_random << 13u;
    s_random ^= s_random >> 17u;
    s_random ^= s_random << 5u;
    return (float)(s_random >> 8u) / 16777216.0f;
}

bool R_Smoke_SetLevel(int level) {
    if (level < R_PARTICLES_ORIGINAL || level > R_PARTICLES_ENHANCED)
        return false;
    atomic_store(&g_particles_level, level);
    return true;
}

int R_Smoke_GetLevel(void) {
    return atomic_load(&g_particles_level);
}

void R_Smoke_Reset(void) {
    for (int i = 0; i < R_SMOKE_PLUMES; ++i)
        s_plumes[i].live = false;
    s_random = 0x6C078965u;
}

static bool positive_finite(float v) { return isfinite(v) && v > 0.0f; }
static bool nonneg_finite(float v) { return isfinite(v) && v >= 0.0f; }

static bool color_ok(const float rgb[3]) {
    for (int k = 0; k < 3; ++k) {
        if (!isfinite(rgb[k]) || rgb[k] < 0.0f || rgb[k] > 1.0f)
            return false;
    }
    return true;
}

static bool vec3_finite(const float v[3]) {
    if (!v)
        return false;
    return isfinite(v[0]) && isfinite(v[1]) && isfinite(v[2]);
}

static bool timing_ok(const R_SmokeProfile *p) {
    if (!positive_finite(p->life_min) || !isfinite(p->life_max))
        return false;
    if (p->life_max < p->life_min || !positive_finite(p->swell))
        return false;
    return nonneg_finite(p->cool_seconds) && nonneg_finite(p->settle_seconds);
}

static bool motion_ok(const R_SmokeProfile *p) {
    if (!nonneg_finite(p->spread) || !isfinite(p->rise))
        return false;
    return nonneg_finite(p->dedup_metres) && nonneg_finite(p->dedup_seconds);
}

static bool colors_ok(const R_SmokeProfile *p) {
    if (!color_ok(p->start_light) || !color_ok(p->start_dark))
        return false;
    if (!color_ok(p->mid_light) || !color_ok(p->mid_dark))
        return false;
    return color_ok(p->end_light) && color_ok(p->end_dark);
}

bool R_Smoke_ValidateProfile(const R_SmokeProfile *p) {
    if (!p || (unsigned)p->style >= R_SMOKE_STYLES)
        return false;
    if (p->puffs < 1u || p->puffs > R_SMOKE_PUFFS)
        return false;
    if (!positive_finite(p->scale) || !positive_finite(p->alpha))
        return false;
    if (p->alpha > 1.0f)
        return false;
    return timing_ok(p) && motion_ok(p) && colors_ok(p);
}

const R_SmokeProfile *R_Smoke_ProfileFor(unsigned type) {
    size_t low = 0, high = sizeof k_spawn_map / sizeof k_spawn_map[0];
    while (low < high) {
        const size_t middle = low + (high - low) / 2u;
        if (k_spawn_map[middle].type == type)
            return &k_presets[k_spawn_map[middle].preset];
        if (k_spawn_map[middle].type < type)
            low = middle + 1u;
        else
            high = middle;
    }
    return nullptr;
}

const R_SmokeProfile *R_Smoke_ImpactProfileFor(unsigned type) {
    const R_SmokeProfile *spawn = R_Smoke_ProfileFor(type);
    if (!spawn || spawn->style == R_SMOKE_STYLE_BLAST)
        return nullptr;
    if (spawn->style == R_SMOKE_STYLE_VAPOR)
        return spawn;
    return &k_presets[PRESET_IMPACT_DUST];
}

static bool covered_by(const Plume *plume, const float position[3], const R_SmokeProfile *profile) {
    if (plume->profile.style != profile->style || !(profile->dedup_seconds > 0.0f) || !(profile->dedup_metres > 0.0f))
        return false;
    if (plume->age >= profile->dedup_seconds)
        return false;
    const float dx = position[0] - plume->origin[0];
    const float dy = position[1] - plume->origin[1];
    const float dz = position[2] - plume->origin[2];
    return sqrtf(dx * dx + dy * dy + dz * dz) < profile->dedup_metres * UNITS;
}

bool R_Smoke_SpawnProfile(const float position[3], const R_SmokeProfile *profile) {
    if (R_Smoke_GetLevel() != R_PARTICLES_ENHANCED || !vec3_finite(position) || !R_Smoke_ValidateProfile(profile))
        return false;
    Plume *room = nullptr;
    for (int i = 0; i < R_SMOKE_PLUMES; ++i) {
        Plume *plume = &s_plumes[i];
        if (!plume->live) {
            room = room ? room : plume;
            continue;
        }
        if (covered_by(plume, position, profile))
            return false;
    }
    if (!room)
        return false;
    *room = (Plume){.origin = {position[0], position[1], position[2]}, .profile = *profile, .live = true};
    const float first_turn = random_unit();
    const float stagger = profile->style == R_SMOKE_STYLE_BLAST ? PUFF_STAGGER : WISP_STAGGER;
    const float lift = profile->style == R_SMOKE_STYLE_BLAST ? LIFT_METRES * profile->scale : 0.2f * profile->scale;
    for (uint32_t i = 0; i < profile->puffs; ++i) {
        Puff *puff = &room->puffs[i];
        /* A spiral from the middle out leaves no gap and no two puffs on one place. */
        const float around = (first_turn + (float)i * GOLDEN_TURN + 0.2f * random_unit()) * TURN;
        const float away = sqrtf(((float)i + random_unit()) / (float)profile->puffs) * profile->spread * UNITS * profile->scale;
        const float end = profile->life_min + random_unit() * (profile->life_max - profile->life_min);
        puff->offset[0] = cosf(around) * away;
        puff->offset[1] = random_unit() * lift * UNITS;
        puff->offset[2] = sinf(around) * away;
        puff->delay = fminf((float)i * stagger, end * 0.25f);
        puff->life = end - puff->delay;
        puff->turn = random_unit() * TURN;
        puff->spin = (random_unit() - 0.5f) * 0.5f;
        room->end = fmaxf(room->end, end);
    }
    return true;
}

void R_Smoke_Advance(float seconds) {
    if (!(seconds > 0.0f))
        return;
    for (int i = 0; i < R_SMOKE_PLUMES; ++i) {
        Plume *plume = &s_plumes[i];
        if (!plume->live)
            continue;
        plume->age += seconds;
        if (plume->age >= plume->end)
            plume->live = false;
    }
}

float R_Smoke_AlphaWith(float age, float life, float swell, float peak_alpha) {
    if (!(age > 0.0f) || !(age < life) || !(swell > 0.0f))
        return 0.0f;
    const float in = fminf(age / swell, 1.0f);
    const float left = 1.0f - age / life;
    /* Each factor eases both ways: the plume still reads at half its life and leaves with no step. */
    return peak_alpha * Com_Smoothstep(in) * Com_Smoothstep(fminf(left * HOLD, 1.0f));
}

float R_Smoke_Alpha(float age, float life) {
    return R_Smoke_AlphaWith(age, life, DEFAULT_SWELL_SECONDS, DEFAULT_PEAK_ALPHA);
}

/* From 0 to 1 while a value goes from one place to another. */
static float ramp(float value, float from, float to) {
    if (!(to > from))
        return value >= to ? 1.0f : 0.0f;
    return Com_Smoothstep(fminf(fmaxf((value - from) / (to - from), 0.0f), 1.0f));
}

float R_Smoke_NearShare(float depth) { return ramp(depth, NEAR_GONE_METRES * UNITS, NEAR_FULL_METRES * UNITS); }

float R_Smoke_Pull(float depth, float blast_depth) { return fmaxf(depth - (blast_depth - OFF_WALL_METRES * UNITS), 0.0f); }

static float between(float from, float to, float share) { return from + (to - from) * share; }

/* Transitions each plume across its own three colour stops over its profile's cool and settle times. */
static void tint_at(const R_SmokeProfile *p, float age, float light[3], float dark[3]) {
    const float cool = ramp(age, 0.0f, p->cool_seconds);
    const float settle = ramp(age, p->cool_seconds, p->cool_seconds + p->settle_seconds);
    for (int k = 0; k < 3; ++k) {
        light[k] = between(between(p->start_light[k], p->mid_light[k], cool), p->end_light[k], settle);
        dark[k] = between(between(p->start_dark[k], p->mid_dark[k], cool), p->end_dark[k], settle);
    }
}

/* Places a puff of a plume. False for one that does not show. */
static bool puff_at(const Plume *plume, const Puff *puff, R_SmokePuff *out) {
    const R_SmokeProfile *p = &plume->profile;
    const float age = plume->age - puff->delay;
    const float alpha = R_Smoke_AlphaWith(age, puff->life, p->swell, p->alpha);
    if (!(alpha > 0.0f))
        return false;
    /* Fast at first, slowing as it goes. */
    const float left = 1.0f - age / puff->life, eased = 1.0f - left * left * left;
    const float radius = (FIRST_RADIUS_METRES + GROWTH_METRES * eased) * UNITS * p->scale;
    const float foot = p->style == R_SMOKE_STYLE_BLAST || p->style == R_SMOKE_STYLE_DUST ? BLAST_FOOT_SHARE : WISP_FOOT_SHARE;
    *out = (R_SmokePuff){.radius = radius, .alpha = alpha, .turn = puff->turn + puff->spin * age};
    for (int k = 0; k < 3; ++k)
        out->position[k] = plume->origin[k] + puff->offset[k];
    out->position[1] += radius * foot + p->rise * UNITS * p->scale * eased;
    return true;
}

size_t R_Smoke_Clouds(R_SmokeCloud *out, size_t capacity) {
    size_t count = 0;
    if (!out || R_Smoke_GetLevel() != R_PARTICLES_ENHANCED)
        return 0;
    for (int i = 0; i < R_SMOKE_PLUMES && count < capacity; ++i) {
        const Plume *plume = &s_plumes[i];
        if (!plume->live)
            continue;
        R_SmokeCloud *cloud = &out[count];
        *cloud = (R_SmokeCloud){.origin = {plume->origin[0], plume->origin[1], plume->origin[2]}};
        for (uint32_t p = 0; p < plume->profile.puffs; ++p)
            cloud->puff_count += puff_at(plume, &plume->puffs[p], &cloud->puffs[cloud->puff_count]) ? 1u : 0u;
        if (!cloud->puff_count)
            continue;
        tint_at(&plume->profile, plume->age, cloud->light, cloud->dark);
        ++count;
    }
    return count;
}

void R_Smoke_Corners(const R_SmokePuff *puff, const float right[3], const float up[3], float corners[4][3]) {
    const float c = cosf(puff->turn) * puff->radius, s = sinf(puff->turn) * puff->radius;
    static constexpr float SIDE[4][2] = {{-1, 1}, {1, 1}, {1, -1}, {-1, -1}};
    for (int i = 0; i < 4; ++i) {
        const float x = SIDE[i][0] * c - SIDE[i][1] * s, y = SIDE[i][0] * s + SIDE[i][1] * c;
        for (int k = 0; k < 3; ++k)
            corners[i][k] = puff->position[k] + right[k] * x + up[k] * y;
    }
}

/* A cloud of round lumps, each brightest in its middle, as the smoke of the cartridge is drawn. */
static float billow_at(float x, float y) {
    /* The middle and the radius of each lump. None reaches the border. */
    static constexpr float LUMPS[][3] = {{0.00f, 0.02f, 0.60f},  {0.34f, -0.24f, 0.42f}, {-0.30f, -0.34f, 0.44f},
                                         {-0.46f, 0.10f, 0.40f}, {0.44f, 0.20f, 0.40f},  {0.08f, 0.48f, 0.42f},
                                         {-0.30f, 0.44f, 0.36f}, {0.10f, -0.56f, 0.36f}, {-0.10f, -0.12f, 0.34f}};
    float clear = 1.0f;
    for (size_t i = 0; i < sizeof LUMPS / sizeof LUMPS[0]; ++i) {
        const float dx = x - LUMPS[i][0], dy = y - LUMPS[i][1], reach = LUMPS[i][2];
        const float height = fmaxf(1.0f - (dx * dx + dy * dy) / (reach * reach), 0.0f);
        clear *= 1.0f - 0.75f * height * sqrtf(height);
    }
    const float grain = 0.86f + 0.14f * sinf(9.0f * x + 2.0f * sinf(7.0f * y)) * sinf(8.0f * y + 2.0f * sinf(6.0f * x));
    return (1.0f - clear) * grain;
}

static float stroke_at(float x, float y) {
    const float inside = fmaxf(1.0f - (x * x + y * y), 0.0f);
    const float billow = 0.75f + 0.15f * sinf(7.0f * x + 3.0f * sinf(5.0f * y)) + 0.10f * sinf(11.0f * y + 2.0f * sinf(9.0f * x));
    return inside * inside * billow;
}

const uint8_t *R_Smoke_Mask(R_SmokeMask kind) {
    static uint8_t masks[R_SMOKE_MASKS][R_SMOKE_MASK_SIZE * R_SMOKE_MASK_SIZE];
    static bool made;
    assert((unsigned)kind < R_SMOKE_MASKS);
    if (!made) {
        /* The outer texels stay 0. */
        for (int row = 1; row < R_SMOKE_MASK_SIZE - 1; ++row) {
            for (int column = 1; column < R_SMOKE_MASK_SIZE - 1; ++column) {
                const float x = ((float)column + 0.5f) / (float)R_SMOKE_MASK_SIZE * 2.0f - 1.0f;
                const float y = ((float)row + 0.5f) / (float)R_SMOKE_MASK_SIZE * 2.0f - 1.0f;
                const int at = row * R_SMOKE_MASK_SIZE + column;
                masks[R_SMOKE_MASK_BILLOW][at] = (uint8_t)(255.0f * billow_at(x, y));
                masks[R_SMOKE_MASK_STROKE][at] = (uint8_t)(255.0f * stroke_at(x, y));
            }
        }
        made = true;
    }
    return masks[kind];
}
