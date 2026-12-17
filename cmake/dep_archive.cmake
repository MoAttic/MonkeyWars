# SPDX-License-Identifier: GPL-3.0-or-later
# rage_dep_publish_archive(<name> <archive> <stage> <dir>): extracts <archive> under the empty <stage> and renames the
# result to <dir>, as FetchContent lays an archive: one top directory becomes <dir> itself, and an archive of several top
# entries (mesa-dist-win's 7z holds x64/, x86/ and its scripts) becomes <dir> holding them all. An empty archive stops
# the configure naming the dependency. The caller removes <stage>.
function(rage_dep_publish_archive name archive stage dir)
    file(MAKE_DIRECTORY "${stage}/x")
    file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${stage}/x")
    file(GLOB top LIST_DIRECTORIES TRUE "${stage}/x/*")
    list(LENGTH top count)
    if(count EQUAL 0)
        message(FATAL_ERROR "dependency ${name}: the archive is empty")
    endif()
    get_filename_component(parent "${dir}" DIRECTORY)
    file(MAKE_DIRECTORY "${parent}")
    if(count EQUAL 1 AND IS_DIRECTORY "${top}")
        file(RENAME "${top}" "${dir}")
    else()
        file(RENAME "${stage}/x" "${dir}")
    endif()
    if(NOT IS_DIRECTORY "${dir}")
        message(FATAL_ERROR "dependency ${name}: could not publish ${dir}")
    endif()
endfunction()
