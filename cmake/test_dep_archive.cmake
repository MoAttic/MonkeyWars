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
file(REMOVE_RECURSE "${WORK}")
message(STATUS "dep archive: ok")
