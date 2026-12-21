# SPDX-License-Identifier: GPL-3.0-or-later
# Profiling build (preset "profile"): Tracy client (BSD-3-Clause, pinned) linked into the shim and the game, so every run
# can be captured headless by a Tracy capture client: sampled call stacks for every function, zones at the platform
# boundaries (code/debug/dbg_prof.h) and the frame mark. Off by default; a release build contains no Tracy code.
option(RAGE_PROFILE "Link the Tracy profiler client (zones at the shim/platform boundaries, sampling, frame marks)" OFF)
# Zone-only captures instrument the owners; sampled builds also need consumer frame pointers.
function(rage_profile_attach)
    if(RAGE_PROFILE)
        foreach(t IN LISTS ARGN)
            if(TRACY_NO_SAMPLING)
                target_link_libraries(${t} PRIVATE rage_profile)
            else()
                target_link_libraries(${t} PUBLIC rage_profile)
            endif()
        endforeach()
    endif()
endfunction()
if(NOT RAGE_PROFILE)
    return()
endif()
set(TRACY_ENABLE ON CACHE BOOL "" FORCE)
set(TRACY_ON_DEMAND OFF CACHE BOOL "" FORCE)
set(TRACY_DELAYED_INIT ON CACHE BOOL "" FORCE) # started by NATIVE_PROFILE_START once the guest windows are mapped
set(TRACY_MANUAL_LIFETIME ON CACHE BOOL "" FORCE)
set(TRACY_NO_CRASH_HANDLER ON CACHE BOOL "" FORCE) # the shim owns SIGSEGV (guest TLB-miss emulation)
set(TRACY_ONLY_LOCALHOST ON CACHE BOOL "" FORCE)
set(TRACY_NO_BROADCAST ON CACHE BOOL "" FORCE)
if(ANDROID)
    # App sandboxes cannot access perf/tracefs; zones and RSS use the same exporter as every other target.
    set(TRACY_TIMER_FALLBACK ON CACHE BOOL "" FORCE) # emulated x86 does not promise invariant TSC
    set(TRACY_NO_SYSTEM_TRACING ON CACHE BOOL "" FORCE)
    set(TRACY_NO_SAMPLING ON CACHE BOOL "" FORCE)
endif()
enable_language(CXX) # the client is C++ (-m32 through CMAKE_CXX_FLAGS)
rage_dep(tracy https://github.com/wolfpld/tracy.git v0.13.1 GIT_SHALLOW FALSE)
set(CMAKE_COMPILE_WARNING_AS_ERROR OFF)
FetchContent_MakeAvailable(tracy)
unset(CMAKE_COMPILE_WARNING_AS_ERROR)
if(WIN32)
    # Instrumentation uses Tracy's C ABI exclusively. Its timer is private to the
    # client; QPC works on virtual CPUs that do not advertise invariant TSC.
    target_compile_definitions(TracyClient PRIVATE TRACY_TIMER_QPC)
endif()
add_library(rage_profile INTERFACE)
target_link_libraries(rage_profile INTERFACE Tracy::TracyClient)
target_compile_definitions(rage_profile INTERFACE NATIVE_PROFILE=1)
# Frame pointers and symbols stay: sampled stacks and function names come from the binary itself.
target_compile_options(rage_profile INTERFACE -fno-omit-frame-pointer -g)
