# SPDX-License-Identifier: GPL-3.0-or-later
# Default parent directory for the decomp object caches.
# Never defaults to the user home cache directory so build caches stay off small home volumes:
#   1. RAGE_DECOMP_CACHE_DIR (CMake variable, then environment variable)
#   2. Parent directory of CCACHE_DIR (environment variable), beside ccache
#   3. ${CMAKE_BINARY_DIR}/.cache
include_guard(GLOBAL)

function(rage_decomp_default_cache_root out_var)
    set(cache_root "")
    if(DEFINED RAGE_DECOMP_CACHE_DIR AND NOT "${RAGE_DECOMP_CACHE_DIR}" STREQUAL "")
        set(cache_root "${RAGE_DECOMP_CACHE_DIR}")
    elseif(DEFINED ENV{RAGE_DECOMP_CACHE_DIR} AND NOT "$ENV{RAGE_DECOMP_CACHE_DIR}" STREQUAL "")
        set(cache_root "$ENV{RAGE_DECOMP_CACHE_DIR}")
    elseif(DEFINED ENV{CCACHE_DIR} AND NOT "$ENV{CCACHE_DIR}" STREQUAL "")
        set(ccache_dir "$ENV{CCACHE_DIR}")
        string(REGEX REPLACE "[/\\\\]+$" "" ccache_dir "${ccache_dir}")
        if(NOT "${ccache_dir}" STREQUAL "")
            cmake_path(GET ccache_dir ROOT_PATH ccache_root_path)
            cmake_path(GET ccache_dir PARENT_PATH ccache_parent)
            if(NOT "${ccache_parent}" STREQUAL ""
               AND NOT "${ccache_parent}" STREQUAL "${ccache_dir}"
               AND NOT "${ccache_parent}" STREQUAL "${ccache_root_path}")
                set(cache_root "${ccache_parent}")
            endif()
        endif()
    endif()
    if("${cache_root}" STREQUAL "")
        set(cache_root "${CMAKE_BINARY_DIR}/.cache")
    endif()
    string(REGEX REPLACE "[/\\\\]+$" "" cache_root "${cache_root}")
    set(${out_var} "${cache_root}" PARENT_SCOPE)
endfunction()

macro(rage_decomp_configure_caches)
    rage_decomp_default_cache_root(decomp_cache_root)
    # A coverage tree configured before its units kept the cache holds it forced empty (an entry with no help string):
    # that tree takes the default again.
    get_property(decomp_cache_help CACHE RAGE_DECOMP_OBJECT_CACHE PROPERTY HELPSTRING)
    if(DEFINED CACHE{RAGE_DECOMP_OBJECT_CACHE} AND RAGE_DECOMP_OBJECT_CACHE STREQUAL "" AND decomp_cache_help STREQUAL "")
        unset(RAGE_DECOMP_OBJECT_CACHE CACHE)
    endif()
    set(RAGE_DECOMP_OBJECT_CACHE "${decomp_cache_root}/rage-decomp-objects" CACHE PATH
        "Shared cache of built original units (empty: none)")
endmacro()
