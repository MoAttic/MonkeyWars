# SPDX-License-Identifier: GPL-3.0-or-later
# Pinned ISO C23 MoTech engine core linked by every MonkeyWars subsystem slice.
set(MOTECH_BUILD_PHYSICS ON CACHE BOOL "" FORCE)
set(MOTECH_BUILD_JOLT OFF CACHE BOOL "" FORCE)
set(MOTECH_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(MOTECH_GIT_URL "https://github.com/MoAttic/MoTech.git" CACHE STRING "MoTech repository URL")
set(MOTECH_GIT_TAG "8335b475c03a9788f20bfcf6074308ab8e0f94de" CACHE STRING "Pinned MoTech commit SHA")

rage_dep(MoTech "${MOTECH_GIT_URL}" "${MOTECH_GIT_TAG}" GIT_SHALLOW FALSE)
set(CMAKE_COMPILE_WARNING_AS_ERROR OFF)
FetchContent_MakeAvailable(MoTech)
unset(CMAKE_COMPILE_WARNING_AS_ERROR)
