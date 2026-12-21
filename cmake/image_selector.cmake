# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.20)
# The standalone ABI gate and the game build use the same selector and flags.
include("${CMAKE_CURRENT_LIST_DIR}/host_tool.cmake")
get_filename_component(image_selector_root "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(image_selector_adapter "${image_selector_root}/shim/boot")
set(image_selector_port "${image_selector_root}/code/sys/n64")
rage_host_tool(RAGE_IMAGE_SELECT image_select "${image_selector_adapter}/image_select.c"
    DEPENDS "${image_selector_adapter}/image_layout.h" "${image_selector_adapter}/trace_table.h"
        "${image_selector_adapter}/linkall.h" "${image_selector_adapter}/link_bindings.h"
        "${image_selector_adapter}/link_layout.h" ARGS
    "-I${image_selector_port}" "-I${image_selector_root}/code/afile" "${image_selector_root}/code/qcommon/com_json.c"
    "${image_selector_root}/code/afile/fs_async.c" -pthread -lm)
unset(image_selector_root)
unset(image_selector_adapter)
unset(image_selector_port)
