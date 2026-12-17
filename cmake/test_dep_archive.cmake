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
file(REMOVE_RECURSE "${WORK}")
message(STATUS "dep archive: ok")
