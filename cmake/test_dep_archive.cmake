# SPDX-License-Identifier: GPL-3.0-or-later
# rage_dep_publish_archive lays an archive as FetchContent does: one top directory becomes the dependency directory, and
# several top entries (mesa-dist-win) all land inside it. Run with cmake -DWORK=<scratch dir> -P.
include("${CMAKE_CURRENT_LIST_DIR}/dep_archive.cmake")
if(NOT WORK)
    message(FATAL_ERROR "WORK is required")
endif()
file(REMOVE_RECURSE "${WORK}")

function(expect_file path text)
    if(NOT EXISTS "${path}")
        message(FATAL_ERROR "dep archive: ${text}: no ${path}")
    endif()
endfunction()

# One top directory: its contents are the dependency.
file(MAKE_DIRECTORY "${WORK}/one/glew-2.2.0/src")
file(WRITE "${WORK}/one/glew-2.2.0/src/glew.c" "glew\n")
execute_process(COMMAND "${CMAKE_COMMAND}" -E tar czf "${WORK}/one.tar.gz" glew-2.2.0
    WORKING_DIRECTORY "${WORK}/one" COMMAND_ERROR_IS_FATAL ANY)
rage_dep_publish_archive(glew "${WORK}/one.tar.gz" "${WORK}/stage-one" "${WORK}/deps/glew")
expect_file("${WORK}/deps/glew/src/glew.c" "one top directory becomes the dependency directory")

# Several top entries, as a 7z: all of them sit inside the dependency.
file(MAKE_DIRECTORY "${WORK}/many/x64" "${WORK}/many/x86")
file(WRITE "${WORK}/many/x64/opengl32.dll" "x64 gl\n")
file(WRITE "${WORK}/many/x86/opengl32.dll" "x86 gl\n")
file(WRITE "${WORK}/many/readme.txt" "readme\n")
execute_process(COMMAND "${CMAKE_COMMAND}" -E tar cf "${WORK}/many.7z" --format=7zip x64 x86 readme.txt
    WORKING_DIRECTORY "${WORK}/many" COMMAND_ERROR_IS_FATAL ANY)
rage_dep_publish_archive(mesa "${WORK}/many.7z" "${WORK}/stage-many" "${WORK}/deps/mesa")
expect_file("${WORK}/deps/mesa/x64/opengl32.dll" "the x64 folder of a many entry archive is kept")
expect_file("${WORK}/deps/mesa/x86/opengl32.dll" "the x86 folder too")
expect_file("${WORK}/deps/mesa/readme.txt" "and its top files")
file(READ "${WORK}/deps/mesa/x64/opengl32.dll" body)
if(NOT body STREQUAL "x64 gl\n")
    message(FATAL_ERROR "dep archive: the bytes survive: read ${body}")
endif()

# A single top file is not a top directory: it lands inside the dependency.
file(MAKE_DIRECTORY "${WORK}/file")
file(WRITE "${WORK}/file/only.txt" "only\n")
execute_process(COMMAND "${CMAKE_COMMAND}" -E tar cf "${WORK}/file.tar" only.txt
    WORKING_DIRECTORY "${WORK}/file" COMMAND_ERROR_IS_FATAL ANY)
rage_dep_publish_archive(file "${WORK}/file.tar" "${WORK}/stage-file" "${WORK}/deps/file")
expect_file("${WORK}/deps/file/only.txt" "a single top file sits inside the dependency")

# Another configure published first: its tree stays as it is, and the late copy is removed.
file(MAKE_DIRECTORY "${WORK}/late")
file(WRITE "${WORK}/late/mark" "late\n")
file(MAKE_DIRECTORY "${WORK}/deps/raced")
file(WRITE "${WORK}/deps/raced/mark" "first\n")
rage_dep_publish(raced "${WORK}/late" "${WORK}/deps/raced")
file(READ "${WORK}/deps/raced/mark" body)
if(NOT body STREQUAL "first\n" OR EXISTS "${WORK}/late")
    message(FATAL_ERROR "dep archive: the first tree stays and the late one goes: read ${body}")
endif()
rage_dep_publish_archive(glew "${WORK}/one.tar.gz" "${WORK}/stage-again" "${WORK}/deps/raced")
file(READ "${WORK}/deps/raced/mark" body)
if(NOT body STREQUAL "first\n")
    message(FATAL_ERROR "dep archive: a late archive leaves the first tree: read ${body}")
endif()

# A rename that fails with no finished tree in place stops the configure.
file(WRITE "${WORK}/refused.cmake" "include(\"${CMAKE_CURRENT_LIST_DIR}/dep_archive.cmake\")
rage_dep_publish(gone \"${WORK}/no-such-tree\" \"${WORK}/deps/gone\")\n")
execute_process(COMMAND "${CMAKE_COMMAND}" -P "${WORK}/refused.cmake" RESULT_VARIABLE refused ERROR_VARIABLE why)
if(refused EQUAL 0 OR NOT why MATCHES "dependency gone: could not publish")
    message(FATAL_ERROR "dep archive: a failed rename is refused: ${refused} ${why}")
endif()
# A concurrent configure published the dependency first: the later one keeps the finished tree.
rage_dep_publish_archive(glew "${WORK}/one.tar.gz" "${WORK}/stage-second" "${WORK}/deps/glew")
expect_file("${WORK}/deps/glew/src/glew.c" "the first publisher's tree stays")

# A remote repository gives the pinned commit without its history, one on this machine the whole of it.
find_package(Git QUIET REQUIRED)
set(origin "${WORK}/origin")
function(origin_git)
    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${origin}" ${ARGN} OUTPUT_VARIABLE said
        OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
    set(said "${said}" PARENT_SCOPE)
endfunction()
file(MAKE_DIRECTORY "${origin}")
origin_git(init --quiet)
origin_git(config uploadpack.allowAnySHA1InWant true)
foreach(number IN ITEMS 1 2 3)
    file(WRITE "${origin}/file" "${number}")
    origin_git(add file)
    origin_git(-c user.name=t -c user.email=t@sources.invalid commit --quiet -m ${number})
    origin_git(rev-parse HEAD)
    set(commit${number} "${said}")
endforeach()
set(ENV{GIT_CONFIG_COUNT} 1)
set(ENV{GIT_CONFIG_KEY_0} "url.file://${origin}.insteadOf")
set(ENV{GIT_CONFIG_VALUE_0} "https://sources.invalid/lib.git")
function(expect_commits repo dir wanted)
    rage_dep_fetch("${repo}" "${commit2}" "${dir}")
    file(READ "${dir}/file" body)
    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${dir}" rev-list --count HEAD OUTPUT_VARIABLE count
        OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
    if(NOT body STREQUAL "2" OR NOT count EQUAL wanted)
        message(FATAL_ERROR "dep fetch: ${repo}: read ${body} with ${count} commits, wanted 2 with ${wanted}")
    endif()
endfunction()
expect_commits("https://sources.invalid/lib.git" "${WORK}/deps/remote" 1)
expect_commits("${origin}" "${WORK}/deps/local" 2)
file(REMOVE_RECURSE "${WORK}")
message(STATUS "dep archive: ok")
