# SPDX-License-Identifier: GPL-3.0-or-later
# Windows ships MonkeyWars Setup alone (cmake/game.cmake): no archive. The host tool checks the PE manifests of the
# game and of Setup (tools/ci/windows-x64.sh).
include("${CMAKE_CURRENT_LIST_DIR}/host_tool.cmake")
rage_host_tool(RAGE_CHECK_PE_MANIFEST check_pe_manifest tools/win/check_pe_manifest.c)
include("${CMAKE_CURRENT_LIST_DIR}/package_version.cmake")
rage_package_version(RAGE_PACKAGE_VERSION win_deb_version "${PROJECT_VERSION}" "${CMAKE_CURRENT_SOURCE_DIR}" "${RAGE_PACKAGE_VERSION}")
# The hosted name of Setup carries this version: tools/ci/windows-x64.sh reads it from package-version.txt.
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/package-version.txt" "${RAGE_PACKAGE_VERSION}\n")
