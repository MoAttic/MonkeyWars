# SPDX-License-Identifier: GPL-3.0-or-later
# The one package version rule. The deb, the tarball, the loose installer, the Windows zip and the release tag of a build all
# carry CPACK_PACKAGE_VERSION, and the deb takes its Debian form from rage_deb_version below, so each later main build
# ranks above the one before it under dpkg --compare-versions.
#   tagged build (HEAD is the release tag v<version>): the tag's own version, for example 1.0.0.
#   untagged build: <base>+<count>.g<sha7>, count = commits since the nearest release tag (v*) that HEAD contains.
#   no release tag in HEAD's history: <base>+<count>.g<sha7>, count = every commit HEAD contains.
# The count rises with every commit on main. The sha only keeps two builds of one count apart, so a commit time is not
# used: a rebase or a commit with an old author date can put a later main head at an earlier time, and a clock set wrong
# breaks the order, while the count never goes down on a linear main.
# A release (1.0.0) ranks above every untagged build of its prerelease (1.0.0~beta.1+<count>.g<sha7>) because "~" sorts
# below the end of the string.
# A shallow clone has no count: the rule stops with a message, it never guesses.
#   cmake -DSOURCE=<repo> -DVERSION=<base> [-DOVERRIDE=<version>] -DOUT=<file> -P cmake/package_version.cmake
# writes "version=" and "deb=" lines to <file>. The test packaging/linux/test_version.sh runs it that way.

# rage_package_version(<out> <base> <source dir> <override>): override (-DRAGE_PACKAGE_VERSION, a tagged run) wins.
function(rage_package_version out base source_dir override)
    if(NOT override STREQUAL "")
        if(NOT override MATCHES "^[0-9]+[.][0-9]+[.][0-9]+([-+~][0-9A-Za-z.+~-]+)?$")
            message(FATAL_ERROR "package version: override '${override}' is not <major>.<minor>.<patch> with an "
                "optional -, + or ~ suffix")
        endif()
        set(${out} "${override}" PARENT_SCOPE)
        return()
    endif()
    execute_process(COMMAND git -C "${source_dir}" rev-parse --is-shallow-repository
        OUTPUT_VARIABLE shallow OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE status ERROR_VARIABLE detail)
    if(NOT status EQUAL 0)
        message(FATAL_ERROR "package version: ${source_dir} is not a git checkout (${detail}). "
            "The version needs the commit count since the release tag. Build from a checkout, or pass "
            "-DRAGE_PACKAGE_VERSION=<version> for a tagged release.")
    endif()
    if(shallow STREQUAL "true")
        message(FATAL_ERROR "package version: ${source_dir} is a shallow clone, so the commit count since the release "
            "tag is unknown and the build will not guess it. Run git fetch --unshallow --tags, then build again.")
    endif()
    execute_process(COMMAND git -C "${source_dir}" tag --merged HEAD --list "v[0-9]*"
        OUTPUT_VARIABLE reachable OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE status ERROR_VARIABLE detail)
    if(NOT status EQUAL 0)
        message(FATAL_ERROR "package version: cannot read the release tags of ${source_dir} (${detail})")
    endif()
    if(reachable STREQUAL "")
        execute_process(COMMAND git -C "${source_dir}" rev-list --count HEAD
            OUTPUT_VARIABLE count OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
        execute_process(COMMAND git -C "${source_dir}" rev-parse --short=7 HEAD
            OUTPUT_VARIABLE sha OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
        message(STATUS "package version: no release tag in the history of HEAD, counting all ${count} commits")
        set(${out} "${base}+${count}.g${sha}" PARENT_SCOPE)
        return()
    endif()
    execute_process(COMMAND git -C "${source_dir}" describe --tags --long --abbrev=7 --match "v[0-9]*" HEAD
        OUTPUT_VARIABLE described OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE status ERROR_VARIABLE detail)
    if(NOT status EQUAL 0 OR NOT described MATCHES "^v(.+)-([0-9]+)-g([0-9a-f]+)$")
        message(FATAL_ERROR "package version: cannot describe HEAD of ${source_dir} from its release tag (${detail})")
    endif()
    set(tag_version "${CMAKE_MATCH_1}")
    set(count "${CMAKE_MATCH_2}")
    set(sha "${CMAKE_MATCH_3}")
    if(count EQUAL 0)
        set(${out} "${tag_version}" PARENT_SCOPE)
    else()
        set(${out} "${base}+${count}.g${sha}" PARENT_SCOPE)
    endif()
endfunction()

# rage_deb_version(<out> <version>): Debian orders a prerelease before its release only with "~".
function(rage_deb_version out version)
    if(version MATCHES "^([0-9]+[.][0-9]+[.][0-9]+)-(.+)$")
        set(version "${CMAKE_MATCH_1}~${CMAKE_MATCH_2}")
    endif()
    set(${out} "${version}" PARENT_SCOPE)
endfunction()

if(CMAKE_SCRIPT_MODE_FILE STREQUAL CMAKE_CURRENT_LIST_FILE)
    rage_package_version(version "${VERSION}" "${SOURCE}" "${OVERRIDE}")
    rage_deb_version(deb "${version}")
    file(WRITE "${OUT}" "version=${version}\ndeb=${deb}\n")
endif()
