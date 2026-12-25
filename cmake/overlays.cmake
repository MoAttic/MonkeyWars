# SPDX-License-Identifier: GPL-3.0-or-later
# Embeds the lighting overlay pair of every arena (code/assets/overlays/levels/NNNN) in generated/overlay_table.h. The
# table is written when CMake configures, and CMake configures again when an overlay changes.
set(overlay_dir "${CMAKE_CURRENT_SOURCE_DIR}/code/assets/overlays/levels")
set(overlay_header "${CMAKE_CURRENT_BINARY_DIR}/generated/overlay_table.h")
set(overlay_bytes "")
set(overlay_rows "")

foreach(level RANGE 35)
    string(LENGTH "${level}" digits)
    math(EXPR zeros "4 - ${digits}")
    string(REPEAT "0" ${zeros} padding)
    set(name "${padding}${level}")
    set(row "")
    foreach(part lights atmosphere)
        set(source "${overlay_dir}/${name}/${part}.json")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}")
        file(READ "${source}" hex HEX)
        string(REGEX REPLACE "(..)" "0x\\1," hex "${hex}")
        string(APPEND overlay_bytes "static const unsigned char k_${part}_${name}[] = {${hex}};\n")
        string(APPEND row "k_${part}_${name}, sizeof k_${part}_${name}, ")
    endforeach()
    string(APPEND overlay_rows "    {${row}},\n")
endforeach()

file(CONFIGURE OUTPUT "${overlay_header}" CONTENT "/* Generated lighting overlays. */
#include <stddef.h>

${overlay_bytes}
typedef struct {
    const unsigned char *lights;
    size_t lights_size;
    const unsigned char *atmosphere;
    size_t atmosphere_size;
} OverlayPair;

static const OverlayPair k_overlays[] = {
${overlay_rows}};
" @ONLY)
