# SPDX-License-Identifier: GPL-3.0-or-later
# n64c_source_files(<output> <original source tree>): the boot tools' suffix contract,
# including mixed case, with CMake's normal new/deleted-file reconfigure tracking.
include_guard(GLOBAL)
function(n64c_source_files output source)
    get_filename_component(source "${source}" ABSOLUTE)
    file(GLOB_RECURSE inputs CONFIGURE_DEPENDS LIST_DIRECTORIES false RELATIVE "${source}/src"
        "${source}/src/*.[cC]" "${source}/src/*.[cC][cC]"
        "${source}/src/*.[cC][pP][pP]" "${source}/src/*.[cC][xX][xX]")
    # Host compiler supplies its runtime; original MIPS libgcc is never a native input.
    list(FILTER inputs EXCLUDE REGEX "(^|/)libgcc/")
    list(TRANSFORM inputs PREPEND "${source}/src/")
    list(SORT inputs)
    set(${output} "${inputs}" PARENT_SCOPE)
endfunction()
