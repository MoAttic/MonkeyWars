# SPDX-License-Identifier: GPL-3.0-or-later
# Install rules and the deb, without any game data:
#   deb: /usr/lib/games/monkeywars/{monkeywars, lib/, docs, licenses/, VERSION}, /usr/games/monkeywars,
#   desktop file, icon, and the dedicated server {monkeywars_server, /usr/games/monkeywars_server}.
#   MonkeyWars Setup (cmake/game.cmake) is the desktop install of every other player.
# The build tree keeps the target name monkeywars. The deb names the program RAGE_GAME (monkeywars).
foreach(tool release_audit bundle_check)
    string(TOUPPER "RAGE_${tool}" tool_variable)
    rage_host_tool(${tool_variable} ${tool} cmake/tools/${tool}.c "${CMAKE_CURRENT_LIST_DIR}/tools/host_run.c"
        DEPENDS "${CMAKE_CURRENT_LIST_DIR}/tools/host_run.h")
endforeach()
# The deb inspection of tools/ci/linux-*.sh and .abu/ci/depot. The package jobs run on Linux.
if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
    rage_host_tool(RAGE_DEB_RECORD deb_record cmake/tools/deb_record.c "${CMAKE_CURRENT_LIST_DIR}/tools/host_run.c"
        -D_XOPEN_SOURCE=700 "-I${RAGE_PORT_DIR}" "-I${PROJECT_SOURCE_DIR}/code"
        "${PROJECT_SOURCE_DIR}/code/qcommon/com_json.c" -pthread -lm
        DEPENDS "${CMAKE_CURRENT_LIST_DIR}/tools/host_run.h")
endif()
function(rage_install_release_audit component)
    set(rules "${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/sdk-deny.txt")
    set(pe_map "")
    if(WIN32)
        set(pe_map "--pe-map")
    endif()
    set(programs monkeywars)
    if(NOT WIN32) # no dedicated server on Windows (cmake/server.cmake)
        list(APPEND programs monkeywars_server)
    endif()
    foreach(program IN LISTS programs)
        install(CODE "
            execute_process(COMMAND \"${RAGE_RELEASE_AUDIT}\" sdk
                \"${CMAKE_CURRENT_BINARY_DIR}/${program}.map\" \"${rules}\" ${pe_map}
                COMMAND_ERROR_IS_FATAL ANY)
            execute_process(COMMAND \"${RAGE_RELEASE_AUDIT}\" sdk
                \"$<TARGET_FILE:${program}>\" \"${rules}\" --nm \"${CMAKE_NM}\"
                COMMAND_ERROR_IS_FATAL ANY)
        " COMPONENT ${component})
        if(NOT WIN32) # the Windows-only names are not in the census yet
            install(CODE "
                execute_process(COMMAND \"${RAGE_RELEASE_AUDIT}\" switches
                    \"$<TARGET_FILE:${program}>\" \"${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/switch-census.txt\"
                    \"${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/switch-keep.txt\"
                    COMMAND_ERROR_IS_FATAL ANY)
            " COMPONENT ${component})
        endif()
    endforeach()
endfunction()

function(rage_install_mod_example prog component)
    install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/examples/mods/Arcade"
        DESTINATION "${prog}/examples/mods" COMPONENT ${component})
endfunction()

if(WIN32) # Windows: MonkeyWars Setup only (cmake/package_win.cmake)
    include("${CMAKE_CURRENT_LIST_DIR}/package_win.cmake")
    return()
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT CMAKE_CROSSCOMPILING)
    # A step of the build: no built program links X11, by the rule of Shimmy.
    if(BUILD_TESTING)
        set(shimmy_no_x11_bins "$<TARGET_FILE:monkeywars>")
        if(TARGET MonkeyWarsInstaller)
            list(APPEND shimmy_no_x11_bins "$<TARGET_FILE:MonkeyWarsInstaller>")
        endif()
        if(TARGET test_x11_backend)
            list(APPEND shimmy_no_x11_bins "$<TARGET_FILE:test_x11_backend>")
        endif()
        set(shimmy_no_x11_needs monkeywars)
        foreach(target MonkeyWarsInstaller test_x11_backend)
            if(TARGET ${target})
                list(APPEND shimmy_no_x11_needs ${target})
            endif()
        endforeach()
        add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/shimmy_no_x11.stamp"
            COMMAND "${CMAKE_COMMAND}" "-DBINARIES=${shimmy_no_x11_bins}"
                -P "${shimmy_SOURCE_DIR}/cmake/ShimmyCheckNoX11.cmake"
            COMMAND "${CMAKE_COMMAND}" -E touch "${CMAKE_CURRENT_BINARY_DIR}/shimmy_no_x11.stamp"
            DEPENDS ${shimmy_no_x11_needs} VERBATIM)
        add_custom_target(check_shimmy_no_x11 ALL DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/shimmy_no_x11.stamp")
    endif()
endif()
set(package_dir "${CMAKE_CURRENT_SOURCE_DIR}/packaging/linux")
set(package_generated "${CMAKE_CURRENT_BINARY_DIR}/package")
file(MAKE_DIRECTORY "${package_generated}")
set(CMAKE_INSTALL_DEFAULT_DIRECTORY_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE
    WORLD_READ WORLD_EXECUTE)
set(prog_deb "lib/games/${RAGE_PACKAGE}")
foreach(layout deb)
    set(prog "${prog_deb}")
    set(program_name "${RAGE_GAME}")
    rage_install_release_audit(${layout})
    rage_install_mod_example("${prog}" ${layout})
    install(PROGRAMS "$<TARGET_FILE:monkeywars>" DESTINATION "${prog}" RENAME "${program_name}" COMPONENT ${layout})
    # Links only libc, libm and the loader, so it brings no dependency to the package.
    install(PROGRAMS "$<TARGET_FILE:monkeywars_server>" DESTINATION "${prog}" COMPONENT ${layout})
    install(FILES "${install_generated}/VERSION"
        "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE" "${CMAKE_CURRENT_SOURCE_DIR}/SOURCES.md"
        "${CMAKE_CURRENT_SOURCE_DIR}/README.md"
        DESTINATION "${prog}" COMPONENT ${layout})
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/PROVENANCE.md")
        install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/PROVENANCE.md" DESTINATION "${prog}" COMPONENT ${layout})
    endif()
    # License texts of the components built into the game (SDL3, renderer, ImGui, ...) and of the software Vulkan
    # runtime the self-test uses; packaging/linux/licenses/<name>/ (SOURCES.md lists each).
    install(DIRECTORY "${package_dir}/licenses/" DESTINATION "${prog}/licenses" COMPONENT ${layout})
    install(FILES "${package_dir}/README.md" DESTINATION "${prog}" RENAME LINUX-INSTALL.md COMPONENT ${layout})
    if(CMAKE_SIZEOF_VOID_P EQUAL 4)
        set(RAGE_LINUX_DEB_ARCH i386)
        set(RAGE_LINUX_TRIPLE linux-i386)
        set(RAGE_LINUX_LIBDIR "/usr/lib/i386-linux-gnu;/lib/i386-linux-gnu")
    else()
        set(RAGE_LINUX_DEB_ARCH amd64)
        set(RAGE_LINUX_TRIPLE linux-x86_64)
        set(RAGE_LINUX_LIBDIR "/usr/lib/x86_64-linux-gnu;/lib/x86_64-linux-gnu")
    endif()
    # Third-party shared libraries the game needs beyond the system's libc and GL stack, with their copyright.
    install(CODE "set(RAGE_BUNDLE_EXE \"$<TARGET_FILE:monkeywars>\")
        set(RAGE_BUNDLE_DIR \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${prog}\")
        set(RAGE_BUNDLE_LIBDIR \"${RAGE_LINUX_LIBDIR}\")
        include(\"${package_dir}/bundle.cmake\")" COMPONENT ${layout})
endforeach()
install(CODE "file(MAKE_DIRECTORY \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/games\")
    file(CHMOD \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/games\" PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE
        GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
    file(CREATE_LINK \"../${prog_deb}/${RAGE_GAME}\" \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/games/${RAGE_GAME}\" SYMBOLIC)
    file(CREATE_LINK \"../${prog_deb}/monkeywars_server\" \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/games/monkeywars_server\"
        SYMBOLIC)"
    COMPONENT deb)
install(FILES "${package_dir}/default.cfg" DESTINATION "${prog_deb}" COMPONENT deb)
install(PROGRAMS "${package_dir}/launch" DESTINATION "${prog_deb}" COMPONENT deb)
install(FILES "${package_dir}/${RAGE_PACKAGE}.desktop" DESTINATION share/applications COMPONENT deb)
install(FILES "${package_dir}/${RAGE_PACKAGE}.png" DESTINATION share/icons/hicolor/256x256/apps COMPONENT deb)
install(FILES "${package_dir}/${RAGE_PACKAGE}.svg" DESTINATION share/icons/hicolor/scalable/apps COMPONENT deb)
install(FILES "${package_dir}/copyright" DESTINATION "share/doc/${RAGE_PACKAGE}" COMPONENT deb)
# Optional launcher declaration under share/${RAGE_SCREENCAST_APPS_DIR} and a 600x900 cover in /usr/share/pixmaps.
# Set RAGE_SCREENCAST_APPS_DIR in the environment or CMake cache to override the default games/apps.d path.
if(NOT "$ENV{RAGE_SCREENCAST_APPS_DIR}" STREQUAL "")
    set(RAGE_SCREENCAST_APPS_DIR "$ENV{RAGE_SCREENCAST_APPS_DIR}")
elseif(NOT RAGE_SCREENCAST_APPS_DIR)
    set(RAGE_SCREENCAST_APPS_DIR "games/apps.d")
endif()
install(FILES "${package_dir}/monkeywars.json" DESTINATION "share/${RAGE_SCREENCAST_APPS_DIR}" COMPONENT deb)
install(FILES "${package_dir}/monkeywars-cover.png" DESTINATION share/pixmaps COMPONENT deb)

# Version: the tag's version for releases (-DRAGE_PACKAGE_VERSION=1.2.3), else <cmake version>+<count>.g<sha7>
# (cmake/package_version.cmake). Not cached: a stale count would outlive a rebase in an existing build tree.
include("${CMAKE_CURRENT_LIST_DIR}/package_version.cmake")
rage_package_version(RAGE_PACKAGE_VERSION CPACK_RAGE_DEB_VERSION "${RAGE_VERSION}" "${CMAKE_CURRENT_SOURCE_DIR}" "${RAGE_PACKAGE_VERSION}")
set(CPACK_PACKAGE_NAME "${RAGE_PACKAGE}")
set(CPACK_PACKAGE_VERSION "${RAGE_PACKAGE_VERSION}")
set(CPACK_PACKAGE_VENDOR "${RAGE_PRODUCT}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${RAGE_PRODUCT}: restoration of Turok: Rage Wars (bring your own ROM)")
set(CPACK_PACKAGE_DESCRIPTION "${RAGE_PRODUCT} runs the game's original C code natively. It contains no game data: on \
first start it asks for your own dump of the game and prepares its data from it.")
set(CPACK_PACKAGE_CONTACT "${RAGE_PRODUCT} maintainers <noreply@users.noreply.github.com>")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
set(CPACK_GENERATOR "DEB")
set(CPACK_PACKAGE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/packages")
set(CPACK_PROJECT_CONFIG_FILE "${package_dir}/cpack-config.cmake")
set(CPACK_STRIP_FILES OFF)
set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE ${RAGE_LINUX_DEB_ARCH})
set(CPACK_RAGE_LINUX_DEB_ARCH "${RAGE_LINUX_DEB_ARCH}")
set(CPACK_RAGE_LINUX_TRIPLE "${RAGE_LINUX_TRIPLE}")
set(CPACK_DEBIAN_PACKAGE_SECTION games)
set(CPACK_DEBIAN_PACKAGE_PRIORITY optional)
set(CPACK_DEBIAN_PACKAGE_HOMEPAGE "https://github.com/MoAttic/MonkeyWars")
# GLVND libopengl0 satisfies the direct libOpenGL.so.0 link; libgl1 provides the X11 GLX runtime SDL loads via dlopen.
set(CPACK_DEBIAN_PACKAGE_DEPENDS
    "libc6 (>= 2.41), libopengl0, libgl1, libegl1, libgl1-mesa-dri | libgl1-amber-dri")
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "${SHIMMY_LINUX_DEB_RECOMMENDS}")
if(TARGET MonkeyWarsInstaller)
    set(installer_deb "lib/${RAGE_PACKAGE}")
    install(PROGRAMS "$<TARGET_FILE:MonkeyWarsInstaller>" DESTINATION "${installer_deb}" COMPONENT deb)
    install(CODE "
        set(directory \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${installer_deb}\")
        file(SHA256 \"\${directory}/MonkeyWarsInstaller\" checksum)
        file(WRITE \"\${directory}/MonkeyWarsInstaller.sha256\"
            \"\${checksum}  MonkeyWarsInstaller\\n\")
    " COMPONENT deb)
    set(CPACK_RAGE_BUILD "${CMAKE_CURRENT_BINARY_DIR}")
    set(CPACK_RAGE_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}")
    set(CPACK_RAGE_AUDIT "${RAGE_RELEASE_AUDIT}")
    set(CPACK_RAGE_NM "${CMAKE_NM}")
    set(CPACK_POST_BUILD_SCRIPTS "${package_dir}/cpack-installer.cmake")
endif()
include(CPack)
