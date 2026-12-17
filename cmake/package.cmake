# SPDX-License-Identifier: GPL-3.0-or-later
# Install rules and the deb (DESIGN 6), without any game data:
#   deb: /usr/lib/games/monkeywars/{monkeywars, lib/, fast3d-shaders.o2r, docs, licenses/, VERSION}, /usr/games/monkeywars,
#   desktop file, icon. MonkeyWars Setup (cmake/decomp.cmake) is the desktop install of every other player.
# The build tree keeps the target name ragewars. The deb names the program RAGE_GAME (monkeywars).
rage_host_tool(RAGE_RELEASE_AUDIT release_audit cmake/tools/release_audit.c)
rage_host_tool(RAGE_BUNDLE_CHECK bundle_check cmake/tools/bundle_check.c)
rage_host_tool(RAGE_APP_RECORD app_record cmake/tools/app_record.c
    "-I${RAGE_PORT_DIR}" "-I${N64C_SHIM_DIR}/afile" "${RAGE_PORT_DIR}/native_json.c"
    "${N64C_SHIM_DIR}/afile/n64c_afile.c" -pthread -lm)
if(BUILD_TESTING)
    add_test(NAME bundle_check COMMAND sh "${CMAKE_CURRENT_LIST_DIR}/test_bundle_check.sh" "${RAGE_BUNDLE_CHECK}" "${RAGE_HOST_CC}")
    set_tests_properties(bundle_check PROPERTIES LABELS unit)
    add_test(NAME release_audit COMMAND "${CMAKE_COMMAND}" "-DAUDIT=${RAGE_RELEASE_AUDIT}"
        -P "${CMAKE_CURRENT_LIST_DIR}/test_release_audit.cmake")
    set_tests_properties(release_audit PROPERTIES LABELS unit)
endif()
function(rage_install_release_audit component)
    if(NOT RAGE_NO_SDK_AUDIO)
        return()
    endif()
    set(rules "${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/sdk-deny.txt")
    set(pe_map "")
    if(WIN32)
        set(pe_map "--pe-map")
    endif()
    install(CODE "
        execute_process(COMMAND \"${RAGE_RELEASE_AUDIT}\" sdk
            \"${CMAKE_CURRENT_BINARY_DIR}/ragewars.map\" \"${rules}\" ${pe_map}
            COMMAND_ERROR_IS_FATAL ANY)
        execute_process(COMMAND \"${RAGE_RELEASE_AUDIT}\" sdk
            \"$<TARGET_FILE:ragewars>\" \"${rules}\" --nm \"${CMAKE_NM}\"
            COMMAND_ERROR_IS_FATAL ANY)
    " COMPONENT ${component})
    if(NOT WIN32) # the Windows-only names (N64C_LAUNCHED, os_win32.c) are not in the census yet
        install(CODE "
            execute_process(COMMAND \"${RAGE_RELEASE_AUDIT}\" switches
                \"$<TARGET_FILE:ragewars>\" \"${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/switch-census.txt\"
                \"${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/switch-keep.txt\"
                COMMAND_ERROR_IS_FATAL ANY)
        " COMPONENT ${component})
    endif()
endfunction()

function(rage_install_mod_example prog component)
    if(RAGE_NATIVE_SETTINGS)
        install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/examples/mods/Arcade"
            DESTINATION "${prog}/examples/mods" COMPONENT ${component})
    endif()
endfunction()

function(rage_install_raster_licenses destination component)
    if(native_shadow_licenses)
        install(DIRECTORY "${native_shadow_licenses}/" DESTINATION "${destination}" COMPONENT ${component})
    endif()
endfunction()

if(WIN32) # Windows: MonkeyWars Setup only (cmake/package_win.cmake)
    include("${CMAKE_CURRENT_LIST_DIR}/package_win.cmake")
    return()
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT CMAKE_CROSSCOMPILING)
    rage_host_tool(RAGE_X11_DIALOG_CHECK x11_dialog_check
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/install/x11_dialog_check.c" -ldl)
    if(BUILD_TESTING)
        set(shimmy_no_x11_bins "$<TARGET_FILE:ragewars>")
        if(TARGET MonkeyWarsInstaller)
            list(APPEND shimmy_no_x11_bins "$<TARGET_FILE:MonkeyWarsInstaller>")
        endif()
        if(TARGET test_x11_backend)
            list(APPEND shimmy_no_x11_bins "$<TARGET_FILE:test_x11_backend>")
        endif()
        add_test(NAME shimmy_no_x11
            COMMAND "${CMAKE_COMMAND}" "-DBINARIES=${shimmy_no_x11_bins}"
                -P "${shimmy_SOURCE_DIR}/cmake/ShimmyCheckNoX11.cmake")
        set_tests_properties(shimmy_no_x11 PROPERTIES LABELS "unit;install")
        if(TARGET MonkeyWarsInstaller)
            add_test(NAME install_x11_dialogs
                COMMAND "${RAGE_X11_DIALOG_CHECK}"
                    --work "${CMAKE_CURRENT_BINARY_DIR}/x11-dialogs"
                    --deb-game "$<TARGET_FILE:ragewars>"
                    --setup-installer "$<TARGET_FILE:MonkeyWarsInstaller>")
            set_tests_properties(install_x11_dialogs PROPERTIES
                LABELS install TIMEOUT 60 SKIP_RETURN_CODE 77)
        endif()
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
    install(PROGRAMS "$<TARGET_FILE:ragewars>" DESTINATION "${prog}" RENAME "${program_name}" COMPONENT ${layout})
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/fast3d-shaders.o2r" "${install_generated}/VERSION"
        "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE" "${CMAKE_CURRENT_SOURCE_DIR}/SOURCES.md"
        "${CMAKE_CURRENT_SOURCE_DIR}/README.md"
        DESTINATION "${prog}" COMPONENT ${layout})
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/PROVENANCE.md")
        install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/PROVENANCE.md" DESTINATION "${prog}" COMPONENT ${layout})
    endif()
    # License texts of the components built into the game (SDL3, renderer, ImGui, ...) and of the software Vulkan
    # runtime the self-test uses; packaging/linux/licenses/<name>/ (SOURCES.md lists each).
    install(DIRECTORY "${package_dir}/licenses/" DESTINATION "${prog}/licenses" COMPONENT ${layout})
    rage_install_raster_licenses("${prog}/licenses" ${layout})
    install(FILES "${package_dir}/README.md" DESTINATION "${prog}" RENAME LINUX-INSTALL.md COMPONENT ${layout})
    if(RAGE_N64COMPAT_M32)
        set(RAGE_LINUX_DEB_ARCH i386)
        set(RAGE_LINUX_TRIPLE linux-i386)
        set(RAGE_LINUX_LIBDIR "/usr/lib/i386-linux-gnu;/lib/i386-linux-gnu")
    else()
        set(RAGE_LINUX_DEB_ARCH amd64)
        set(RAGE_LINUX_TRIPLE linux-x86_64)
        set(RAGE_LINUX_LIBDIR "/usr/lib/x86_64-linux-gnu;/lib/x86_64-linux-gnu")
    endif()
    # Third-party shared libraries the game needs beyond the system's libc and GL stack, with their copyright.
    install(CODE "set(RAGE_BUNDLE_EXE \"$<TARGET_FILE:ragewars>\")
        set(RAGE_BUNDLE_DIR \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${prog}\")
        set(RAGE_BUNDLE_LIBDIR \"${RAGE_LINUX_LIBDIR}\")
        include(\"${package_dir}/bundle.cmake\")" COMPONENT ${layout})
endforeach()
install(CODE "file(MAKE_DIRECTORY \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/games\")
    file(CHMOD \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/games\" PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE
        GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
    file(CREATE_LINK \"../${prog_deb}/${RAGE_GAME}\" \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/games/${RAGE_GAME}\" SYMBOLIC)"
    COMPONENT deb)
if(RAGE_NATIVE_SETTINGS)
    install(FILES "${package_dir}/default.cfg" DESTINATION "${prog_deb}" COMPONENT deb)
endif()
install(PROGRAMS "${package_dir}/launch" DESTINATION "${prog_deb}" COMPONENT deb)
install(FILES "${package_dir}/${RAGE_PACKAGE}.desktop" DESTINATION share/applications COMPONENT deb)
install(FILES "${package_dir}/${RAGE_PACKAGE}.png" DESTINATION share/icons/hicolor/256x256/apps COMPONENT deb)
install(FILES "${package_dir}/${RAGE_PACKAGE}.svg" DESTINATION share/icons/hicolor/scalable/apps COMPONENT deb)
install(FILES "${package_dir}/copyright" DESTINATION "share/doc/${RAGE_PACKAGE}" COMPONENT deb)
# The deb declares the game to Streaming: one App record under share/${RAGE_STREAMING_APPS_DIR} and its 600x900 cover.
# RAGE_STREAMING_APPS_DIR is the path of the Streaming declaration directory below share (the environment sets it when
# the cache does not). Unset, the deb ships no declaration and packaging/linux/test_deb_record.sh refuses it.
# The cover sits in /usr/share/pixmaps, an art root punktfunk-host accepts (PUNKTFUNK_LIBRARY_ART_ROOTS).
set(RAGE_STREAMING_APPS_DIR "$ENV{RAGE_STREAMING_APPS_DIR}" CACHE STRING "Streaming App declaration directory below share, for the deb")
if(RAGE_STREAMING_APPS_DIR)
    install(FILES "${package_dir}/monkeywars.json" DESTINATION "share/${RAGE_STREAMING_APPS_DIR}" COMPONENT deb)
endif()
install(FILES "${package_dir}/monkeywars-cover.png" DESTINATION share/pixmaps COMPONENT deb)

# Version: the tag's version for releases (-DRAGE_PACKAGE_VERSION=1.2.3), else <cmake version>+<count>.g<sha7>
# (cmake/package_version.cmake). Not cached: a stale count would outlive a rebase in an existing build tree.
include("${CMAKE_CURRENT_LIST_DIR}/package_version.cmake")
rage_package_version(RAGE_PACKAGE_VERSION "${RAGE_VERSION}" "${CMAKE_CURRENT_SOURCE_DIR}" "${RAGE_PACKAGE_VERSION}")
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
# 32-bit builds also dynamically link fast3d system libraries (spdlog, fmt, tinyxml2, libzip).
if(RAGE_N64COMPAT_M32)
    set(CPACK_DEBIAN_PACKAGE_DEPENDS
        "libc6 (>= 2.41), libopengl0, libgl1, libegl1, libgl1-mesa-dri | libgl1-amber-dri, libspdlog1.15, libfmt10, libtinyxml2-11, libzip5")
else()
    set(CPACK_DEBIAN_PACKAGE_DEPENDS
        "libc6 (>= 2.41), libopengl0, libgl1, libegl1, libgl1-mesa-dri | libgl1-amber-dri")
endif()
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "${SHIMMY_LINUX_DEB_RECOMMENDS}")
if(RAGE_NO_SDK_AUDIO AND TARGET MonkeyWarsInstaller)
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
