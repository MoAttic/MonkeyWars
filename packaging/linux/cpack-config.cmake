# SPDX-License-Identifier: GPL-3.0-or-later
# The deb's layout (CPACK_PROJECT_CONFIG_FILE): the system component under /usr.
set(CPACK_COMPONENTS_GROUPING ALL_COMPONENTS_IN_ONE)
if(NOT CPACK_RAGE_LINUX_TRIPLE)
    set(CPACK_RAGE_LINUX_TRIPLE linux-i386)
endif()
if(NOT CPACK_RAGE_LINUX_DEB_ARCH)
    set(CPACK_RAGE_LINUX_DEB_ARCH i386)
endif()
if(CPACK_GENERATOR STREQUAL "DEB")
    set(CPACK_COMPONENTS_ALL deb)
    set(CPACK_DEB_COMPONENT_INSTALL ON)
    set(CPACK_PACKAGING_INSTALL_PREFIX /usr)
    # Debian orders the prerelease before the corresponding final release (cmake/package_version.cmake).
    include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/package_version.cmake")
    rage_deb_version(CPACK_DEBIAN_PACKAGE_VERSION "${CPACK_PACKAGE_VERSION}")
    set(CPACK_DEBIAN_FILE_NAME "${CPACK_PACKAGE_NAME}_${CPACK_DEBIAN_PACKAGE_VERSION}_${CPACK_RAGE_LINUX_DEB_ARCH}.deb")
    set(CPACK_DEBIAN_PACKAGE_NAME "${CPACK_PACKAGE_NAME}")
endif()
