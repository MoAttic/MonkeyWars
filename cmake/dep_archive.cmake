# SPDX-License-Identifier: GPL-3.0-or-later
# rage_dep_publish(<name> <from> <dir>): renames the finished tree <from> to <dir>. When another configure published the
# same dependency first, its tree is as finished as this one, so <from> is removed and <dir> is used as it stands. Any
# other failed rename stops the configure naming the dependency.
function(rage_dep_publish name from dir)
    file(RENAME "${from}" "${dir}" RESULT renamed)
    if(renamed STREQUAL "0")
        return()
    endif()
    # Another configure may have published first: a directory with entries is its finished tree.
    file(GLOB published LIST_DIRECTORIES TRUE "${dir}/*")
    if(NOT published)
        message(FATAL_ERROR "dependency ${name}: could not publish ${dir}: ${renamed}")
    endif()
    file(REMOVE_RECURSE "${from}")
endfunction()

# rage_dep_fetch(<repo> <pin> <dir>): lays the commit or tag <pin> of <repo> in the new directory <dir>. A remote repository
# gives that one commit without its history. One on this machine is cloned whole: that costs no network, and git gives a
# commit from there only when a branch or tag names it.
function(rage_dep_fetch repo pin dir)
    if(repo MATCHES "^https?://")
        execute_process(COMMAND "${GIT_EXECUTABLE}" init --quiet "${dir}" COMMAND_ERROR_IS_FATAL ANY)
        execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${dir}" fetch --quiet --depth 1 "${repo}" "${pin}"
            COMMAND_ERROR_IS_FATAL ANY)
        set(pin FETCH_HEAD)
    else()
        execute_process(COMMAND "${GIT_EXECUTABLE}" clone --quiet "${repo}" "${dir}" COMMAND_ERROR_IS_FATAL ANY)
    endif()
    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${dir}" -c advice.detachedHead=false checkout --quiet "${pin}"
        COMMAND_ERROR_IS_FATAL ANY)
endfunction()

# rage_dep_publish_archive(<name> <archive> <stage> <dir>): extracts <archive> under the empty <stage> and publishes the
# result as <dir>, as FetchContent lays an archive: one top directory becomes <dir> itself, and an archive of several top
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
        rage_dep_publish(${name} "${top}" "${dir}")
    else()
        rage_dep_publish(${name} "${stage}/x" "${dir}")
    endif()
endfunction()
