# SPDX-License-Identifier: GPL-3.0-or-later
# CPack emits the standalone GUI setup installer beside the internal archives it builds.
set(installer "${CPACK_RAGE_BUILD}/MonkeyWarsInstaller")
file(READ "${CPACK_RAGE_BUILD}/decomp-boot/image.json" image)
string(JSON rom_checked GET "${image}" rom_checked)
string(JSON code_words LENGTH "${image}" code_words)
if(rom_checked OR code_words)
    message(FATAL_ERROR "Release installer requires a ROM-free boot image")
endif()
execute_process(COMMAND "${CPACK_RAGE_AUDIT}" sdk
    "${installer}" "${CPACK_RAGE_SOURCE}/tools/ci/sdk-deny.txt" --nm "${CPACK_RAGE_NM}"
    COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${CPACK_RAGE_AUDIT}" switches
    "${installer}" "${CPACK_RAGE_SOURCE}/tools/ci/switch-census.txt" "${CPACK_RAGE_SOURCE}/tools/ci/switch-keep.txt"
    COMMAND_ERROR_IS_FATAL ANY)

if(NOT CPACK_RAGE_LINUX_TRIPLE)
    set(CPACK_RAGE_LINUX_TRIPLE linux-i386)
endif()
# The hosted release name of the GUI setup installer: <Product>-<Version>-<Platform>-<Arch>.run.
set(name "MonkeyWars-${CPACK_PACKAGE_VERSION}-${CPACK_RAGE_LINUX_TRIPLE}.run")
set(destination "${CPACK_PACKAGE_DIRECTORY}/${name}")
file(COPY_FILE "${installer}" "${destination}.tmp")
file(CHMOD "${destination}.tmp" PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE
    WORLD_READ WORLD_EXECUTE)
file(RENAME "${destination}.tmp" "${destination}")
file(SHA256 "${destination}" checksum)
file(WRITE "${CPACK_PACKAGE_DIRECTORY}/SHA256SUMS.tmp" "${checksum}  ${name}\n")
file(RENAME "${CPACK_PACKAGE_DIRECTORY}/SHA256SUMS.tmp" "${CPACK_PACKAGE_DIRECTORY}/SHA256SUMS")
