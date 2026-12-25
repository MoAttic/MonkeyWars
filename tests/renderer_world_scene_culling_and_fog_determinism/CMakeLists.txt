# SPDX-License-Identifier: GPL-3.0-or-later
# World draw submission, pass order, fog and scissor state and frame determinism of the real renderer on a platform that
# only answers. The target renderer_world_scene builds all of it.
set(prefix renderer_world_scene)
add_custom_target(${prefix})
foreach(name pass_order fog_scissor frames_views determinism)
    set(target test_${prefix}_${name})
    add_executable(${target} test_${name}.c)
    target_link_libraries(${target} PRIVATE rw_engine)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(${target})
    add_dependencies(${prefix} ${target})
endforeach()
foreach(name pass_order fog_scissor frames_views)
    add_test(NAME ${prefix}_${name} COMMAND test_${prefix}_${name})
    set_tests_properties(${prefix}_${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
# The determinism matrix fills fresh memory through the linker's symbol wrapping, one test a resolution.
target_link_options(test_${prefix}_determinism PRIVATE -Wl,--wrap=malloc,--wrap=realloc)
foreach(size 20000x10984 1337x777 419x1999 640x480)
    string(REPLACE "x" ";" edges "${size}")
    add_test(NAME ${prefix}_determinism_${size} COMMAND test_${prefix}_determinism ${edges})
    set_tests_properties(${prefix}_determinism_${size} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
