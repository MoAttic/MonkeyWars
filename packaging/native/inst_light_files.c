/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The tracked light files, as the game carries them. The private baker writes them (code/assets/light/README.md). A build names their digest,
 * so a changed file compiles this unit again. */
#include "packaging/native/inst_light.h"

const char inst_light_files_digest[] = RAGE_LIGHT_DIGEST;

static const uint8_t k_tiles_00[] = {
#embed "../../code/assets/light/0000.tiles"
};
static const uint8_t k_air_00[] = {
#embed "../../code/assets/light/0000.air"
};
static const uint8_t k_json_00[] = {
#embed "../../code/assets/light/0000.json"
};

static const uint8_t k_tiles_01[] = {
#embed "../../code/assets/light/0001.tiles"
};
static const uint8_t k_air_01[] = {
#embed "../../code/assets/light/0001.air"
};
static const uint8_t k_json_01[] = {
#embed "../../code/assets/light/0001.json"
};

static const uint8_t k_tiles_02[] = {
#embed "../../code/assets/light/0002.tiles"
};
static const uint8_t k_air_02[] = {
#embed "../../code/assets/light/0002.air"
};
static const uint8_t k_json_02[] = {
#embed "../../code/assets/light/0002.json"
};

static const uint8_t k_tiles_03[] = {
#embed "../../code/assets/light/0003.tiles"
};
static const uint8_t k_air_03[] = {
#embed "../../code/assets/light/0003.air"
};
static const uint8_t k_json_03[] = {
#embed "../../code/assets/light/0003.json"
};

static const uint8_t k_tiles_04[] = {
#embed "../../code/assets/light/0004.tiles"
};
static const uint8_t k_air_04[] = {
#embed "../../code/assets/light/0004.air"
};
static const uint8_t k_json_04[] = {
#embed "../../code/assets/light/0004.json"
};

static const uint8_t k_tiles_05[] = {
#embed "../../code/assets/light/0005.tiles"
};
static const uint8_t k_air_05[] = {
#embed "../../code/assets/light/0005.air"
};
static const uint8_t k_json_05[] = {
#embed "../../code/assets/light/0005.json"
};

static const uint8_t k_tiles_06[] = {
#embed "../../code/assets/light/0006.tiles"
};
static const uint8_t k_air_06[] = {
#embed "../../code/assets/light/0006.air"
};
static const uint8_t k_json_06[] = {
#embed "../../code/assets/light/0006.json"
};

static const uint8_t k_tiles_07[] = {
#embed "../../code/assets/light/0007.tiles"
};
static const uint8_t k_air_07[] = {
#embed "../../code/assets/light/0007.air"
};
static const uint8_t k_json_07[] = {
#embed "../../code/assets/light/0007.json"
};

static const uint8_t k_tiles_08[] = {
#embed "../../code/assets/light/0008.tiles"
};
static const uint8_t k_air_08[] = {
#embed "../../code/assets/light/0008.air"
};
static const uint8_t k_json_08[] = {
#embed "../../code/assets/light/0008.json"
};

static const uint8_t k_tiles_09[] = {
#embed "../../code/assets/light/0009.tiles"
};
static const uint8_t k_air_09[] = {
#embed "../../code/assets/light/0009.air"
};
static const uint8_t k_json_09[] = {
#embed "../../code/assets/light/0009.json"
};

static const uint8_t k_tiles_10[] = {
#embed "../../code/assets/light/0010.tiles"
};
static const uint8_t k_air_10[] = {
#embed "../../code/assets/light/0010.air"
};
static const uint8_t k_json_10[] = {
#embed "../../code/assets/light/0010.json"
};

static const uint8_t k_tiles_11[] = {
#embed "../../code/assets/light/0011.tiles"
};
static const uint8_t k_air_11[] = {
#embed "../../code/assets/light/0011.air"
};
static const uint8_t k_json_11[] = {
#embed "../../code/assets/light/0011.json"
};

static const uint8_t k_tiles_12[] = {
#embed "../../code/assets/light/0012.tiles"
};
static const uint8_t k_air_12[] = {
#embed "../../code/assets/light/0012.air"
};
static const uint8_t k_json_12[] = {
#embed "../../code/assets/light/0012.json"
};

static const uint8_t k_tiles_13[] = {
#embed "../../code/assets/light/0013.tiles"
};
static const uint8_t k_air_13[] = {
#embed "../../code/assets/light/0013.air"
};
static const uint8_t k_json_13[] = {
#embed "../../code/assets/light/0013.json"
};

static const uint8_t k_tiles_14[] = {
#embed "../../code/assets/light/0014.tiles"
};
static const uint8_t k_air_14[] = {
#embed "../../code/assets/light/0014.air"
};
static const uint8_t k_json_14[] = {
#embed "../../code/assets/light/0014.json"
};

static const uint8_t k_tiles_15[] = {
#embed "../../code/assets/light/0015.tiles"
};
static const uint8_t k_air_15[] = {
#embed "../../code/assets/light/0015.air"
};
static const uint8_t k_json_15[] = {
#embed "../../code/assets/light/0015.json"
};

static const uint8_t k_tiles_16[] = {
#embed "../../code/assets/light/0016.tiles"
};
static const uint8_t k_air_16[] = {
#embed "../../code/assets/light/0016.air"
};
static const uint8_t k_json_16[] = {
#embed "../../code/assets/light/0016.json"
};

static const uint8_t k_tiles_17[] = {
#embed "../../code/assets/light/0017.tiles"
};
static const uint8_t k_air_17[] = {
#embed "../../code/assets/light/0017.air"
};
static const uint8_t k_json_17[] = {
#embed "../../code/assets/light/0017.json"
};

static const uint8_t k_tiles_18[] = {
#embed "../../code/assets/light/0018.tiles"
};
static const uint8_t k_air_18[] = {
#embed "../../code/assets/light/0018.air"
};
static const uint8_t k_json_18[] = {
#embed "../../code/assets/light/0018.json"
};

static const uint8_t k_tiles_19[] = {
#embed "../../code/assets/light/0019.tiles"
};
static const uint8_t k_air_19[] = {
#embed "../../code/assets/light/0019.air"
};
static const uint8_t k_json_19[] = {
#embed "../../code/assets/light/0019.json"
};

static const uint8_t k_tiles_20[] = {
#embed "../../code/assets/light/0020.tiles"
};
static const uint8_t k_air_20[] = {
#embed "../../code/assets/light/0020.air"
};
static const uint8_t k_json_20[] = {
#embed "../../code/assets/light/0020.json"
};

static const uint8_t k_tiles_21[] = {
#embed "../../code/assets/light/0021.tiles"
};
static const uint8_t k_air_21[] = {
#embed "../../code/assets/light/0021.air"
};
static const uint8_t k_json_21[] = {
#embed "../../code/assets/light/0021.json"
};

static const uint8_t k_tiles_22[] = {
#embed "../../code/assets/light/0022.tiles"
};
static const uint8_t k_air_22[] = {
#embed "../../code/assets/light/0022.air"
};
static const uint8_t k_json_22[] = {
#embed "../../code/assets/light/0022.json"
};

static const uint8_t k_tiles_23[] = {
#embed "../../code/assets/light/0023.tiles"
};
static const uint8_t k_air_23[] = {
#embed "../../code/assets/light/0023.air"
};
static const uint8_t k_json_23[] = {
#embed "../../code/assets/light/0023.json"
};

static const uint8_t k_tiles_24[] = {
#embed "../../code/assets/light/0024.tiles"
};
static const uint8_t k_air_24[] = {
#embed "../../code/assets/light/0024.air"
};
static const uint8_t k_json_24[] = {
#embed "../../code/assets/light/0024.json"
};

static const uint8_t k_tiles_25[] = {
#embed "../../code/assets/light/0025.tiles"
};
static const uint8_t k_air_25[] = {
#embed "../../code/assets/light/0025.air"
};
static const uint8_t k_json_25[] = {
#embed "../../code/assets/light/0025.json"
};

static const uint8_t k_tiles_26[] = {
#embed "../../code/assets/light/0026.tiles"
};
static const uint8_t k_air_26[] = {
#embed "../../code/assets/light/0026.air"
};
static const uint8_t k_json_26[] = {
#embed "../../code/assets/light/0026.json"
};

static const uint8_t k_tiles_27[] = {
#embed "../../code/assets/light/0027.tiles"
};
static const uint8_t k_air_27[] = {
#embed "../../code/assets/light/0027.air"
};
static const uint8_t k_json_27[] = {
#embed "../../code/assets/light/0027.json"
};

static const uint8_t k_tiles_28[] = {
#embed "../../code/assets/light/0028.tiles"
};
static const uint8_t k_air_28[] = {
#embed "../../code/assets/light/0028.air"
};
static const uint8_t k_json_28[] = {
#embed "../../code/assets/light/0028.json"
};

static const uint8_t k_tiles_29[] = {
#embed "../../code/assets/light/0029.tiles"
};
static const uint8_t k_air_29[] = {
#embed "../../code/assets/light/0029.air"
};
static const uint8_t k_json_29[] = {
#embed "../../code/assets/light/0029.json"
};

static const uint8_t k_tiles_30[] = {
#embed "../../code/assets/light/0030.tiles"
};
static const uint8_t k_air_30[] = {
#embed "../../code/assets/light/0030.air"
};
static const uint8_t k_json_30[] = {
#embed "../../code/assets/light/0030.json"
};

static const uint8_t k_tiles_31[] = {
#embed "../../code/assets/light/0031.tiles"
};
static const uint8_t k_air_31[] = {
#embed "../../code/assets/light/0031.air"
};
static const uint8_t k_json_31[] = {
#embed "../../code/assets/light/0031.json"
};

static const uint8_t k_tiles_32[] = {
#embed "../../code/assets/light/0032.tiles"
};
static const uint8_t k_air_32[] = {
#embed "../../code/assets/light/0032.air"
};
static const uint8_t k_json_32[] = {
#embed "../../code/assets/light/0032.json"
};

static const uint8_t k_tiles_33[] = {
#embed "../../code/assets/light/0033.tiles"
};
static const uint8_t k_air_33[] = {
#embed "../../code/assets/light/0033.air"
};
static const uint8_t k_json_33[] = {
#embed "../../code/assets/light/0033.json"
};

static const uint8_t k_tiles_34[] = {
#embed "../../code/assets/light/0034.tiles"
};
static const uint8_t k_air_34[] = {
#embed "../../code/assets/light/0034.air"
};
static const uint8_t k_json_34[] = {
#embed "../../code/assets/light/0034.json"
};

static const uint8_t k_tiles_35[] = {
#embed "../../code/assets/light/0035.tiles"
};
static const uint8_t k_air_35[] = {
#embed "../../code/assets/light/0035.air"
};
static const uint8_t k_json_35[] = {
#embed "../../code/assets/light/0035.json"
};

#define LEVEL(number)                                                                                                       \
    {k_tiles_##number,        k_air_##number,        k_json_##number,                                                       \
     sizeof k_tiles_##number, sizeof k_air_##number, sizeof k_json_##number}

const InstLightFiles inst_light_files[] = {
    LEVEL(00), LEVEL(01), LEVEL(02), LEVEL(03), LEVEL(04), LEVEL(05),
    LEVEL(06), LEVEL(07), LEVEL(08), LEVEL(09), LEVEL(10), LEVEL(11),
    LEVEL(12), LEVEL(13), LEVEL(14), LEVEL(15), LEVEL(16), LEVEL(17),
    LEVEL(18), LEVEL(19), LEVEL(20), LEVEL(21), LEVEL(22), LEVEL(23),
    LEVEL(24), LEVEL(25), LEVEL(26), LEVEL(27), LEVEL(28), LEVEL(29),
    LEVEL(30), LEVEL(31), LEVEL(32), LEVEL(33), LEVEL(34), LEVEL(35),
};
const size_t inst_light_file_count = sizeof inst_light_files / sizeof *inst_light_files;
