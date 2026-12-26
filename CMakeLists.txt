# SPDX-License-Identifier: GPL-3.0-only

cmake_minimum_required(VERSION 4.3...4.5)

# CMake requires the numeric part of the version, without a suffix such as -dev.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS VERSION)
file(STRINGS VERSION SUNROOM_VERSION LIMIT_COUNT 1)
string(REGEX MATCH "^[0-9]+\\.[0-9]+\\.[0-9]+" SUNROOM_VERSION_CORE "${SUNROOM_VERSION}")

project(Sunroom
    VERSION "${SUNROOM_VERSION_CORE}"
    SPDX_LICENSE "GPL-3.0-only"
    DESCRIPTION "A Wayland desktop for the big screen"
    LANGUAGES C
)

include(GNUInstallDirs)
include(sunfoil/cmake/BuildLayout.cmake)
include(CTest)

option(SUNROOM_BUILD_SUNWARD "Build the Sunward Wayland compositor" ON)
if(SUNROOM_BUILD_SUNWARD)
    add_subdirectory(sunward)
endif()

option(SUNROOM_INSTALL_SESSION "Install the UWSM Wayland login session" ${SUNROOM_BUILD_SUNWARD})
if(SUNROOM_INSTALL_SESSION)
    add_subdirectory(session)
endif()

option(SUNROOM_BUILD_SUNFOIL "Build the Sunfoil framework and its Daylight example")
if(SUNROOM_BUILD_SUNFOIL)
    add_subdirectory(sunfoil)
endif()
