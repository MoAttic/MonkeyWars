# SPDX-License-Identifier: GPL-3.0-or-later
# Build the CPU cores from pinned source views. Only the detached native shadow
# calls them. The source cache remains intact across configurations.
n64c_dep(cxd4 https://github.com/mupen64plus/mupen64plus-rsp-cxd4.git 2a4a30094fdb9f593157cfec978c6560212752fd
    GIT_SHALLOW FALSE GIT_SUBMODULES "" SOURCE_SUBDIR fetch-only)
n64c_dep(softrdp https://github.com/PixelMechanic0/softrdp.git 8444c312a4c135d7928ddabd3a48250234c1288c
    GIT_SHALLOW FALSE GIT_SUBMODULES "" SOURCE_SUBDIR fetch-only)
FetchContent_MakeAvailable(cxd4 softrdp)
find_package(Git REQUIRED)

set(native_shadow_views "${CMAKE_CURRENT_BINARY_DIR}/fast3d-native-shadow")
set(native_cxd4 "${native_shadow_views}/cxd4")
set(native_softrdp "${native_shadow_views}/softrdp")
file(MAKE_DIRECTORY "${native_cxd4}" "${native_softrdp}/src")
file(REAL_PATH "${cxd4_SOURCE_DIR}" cxd4_checkout)
file(COPY "${cxd4_checkout}/" DESTINATION "${native_cxd4}" PATTERN ".git" EXCLUDE)
file(COPY "${softrdp_SOURCE_DIR}/src/core" DESTINATION "${native_softrdp}/src")
foreach(source module.c su.c)
    configure_file("${cxd4_checkout}/${source}" "${native_cxd4}/${source}" COPYONLY)
endforeach()
foreach(source rdp_commands.c stage_back.h)
    configure_file("${softrdp_SOURCE_DIR}/src/core/${source}" "${native_softrdp}/src/core/${source}" COPYONLY)
endforeach()

function(native_shadow_patch source patch)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/${patch}")
    execute_process(COMMAND "${CMAKE_COMMAND}" -E env "GIT_CEILING_DIRECTORIES=${native_shadow_views}"
        "${GIT_EXECUTABLE}" apply --no-index --whitespace=nowarn "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/${patch}"
        WORKING_DIRECTORY "${source}" COMMAND_ERROR_IS_FATAL ANY)
endfunction()
native_shadow_patch("${native_cxd4}" cxd4-embedded.patch)
native_shadow_patch("${native_softrdp}" softrdp-ordered-read.patch)

set(native_shadow_licenses "${CMAKE_CURRENT_BINARY_DIR}/native-shadow-licenses")
configure_file("${cxd4_SOURCE_DIR}/COPYING" "${native_shadow_licenses}/cxd4/COPYING" COPYONLY)
foreach(notice LICENSE THIRD_PARTY_NOTICES.md LICENSES/cen64-rdp-BSD-3-Clause.txt LICENSES/parallel-rdp-MIT.txt)
    configure_file("${softrdp_SOURCE_DIR}/${notice}" "${native_shadow_licenses}/softrdp/${notice}" COPYONLY)
endforeach()

set(soft_core "${native_softrdp}/src/core")
set(soft_sources sr rdp_commands rdp_memory framebuffer raster tmem primitive kernel blend_divider vi sr_threads_vi sr_async)
if(WIN32)
    list(APPEND soft_sources sr_threads_win32)
    set_property(SOURCE "${native_cxd4}/lto.c" APPEND PROPERTY COMPILE_DEFINITIONS WIN32)
else()
    list(APPEND soft_sources sr_threads_posix)
endif()
list(TRANSFORM soft_sources PREPEND "${soft_core}/")
list(TRANSFORM soft_sources APPEND ".c")

add_library(n64c_raster_shadow STATIC "${fast3d_dir}/f3d_native_shadow.c" "${native_cxd4}/lto.c" ${soft_sources})
target_compile_features(n64c_raster_shadow PRIVATE c_std_17)
target_include_directories(n64c_raster_shadow PRIVATE "${N64C_SHIM_DIR}" "${N64C_SHIM_DIR}/../code" "${native_cxd4}" "${soft_core}")
target_link_libraries(n64c_raster_shadow PRIVATE Threads::Threads)
set_property(SOURCE "${native_cxd4}/lto.c" APPEND PROPERTY COMPILE_DEFINITIONS RAGE_CXD4_EMBEDDED USE_CLIENT_ENDIAN)
if(NOT ANDROID OR CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86|i[3-6]86)")
    set_property(SOURCE "${native_cxd4}/lto.c" APPEND PROPERTY COMPILE_DEFINITIONS ARCH_MIN_SSE2)
    target_compile_options(n64c_raster_shadow PRIVATE -msse2 -mfpmath=sse)
endif()
target_compile_options(n64c_raster_shadow PRIVATE -Wno-attributes)
target_sources(n64c_fast3d PRIVATE "${fast3d_dir}/f3d_native_shadow.cpp")
target_link_libraries(n64c_fast3d PRIVATE n64c_raster_shadow)
