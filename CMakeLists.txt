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

option(SUNROOM_BUILD_SUNFOIL_GLIB "Build the Sunfoil GIO integration")
if(SUNROOM_BUILD_SUNFOIL_GLIB)
    if(NOT TARGET sunfoil)
        message(FATAL_ERROR "SUNROOM_BUILD_SUNFOIL_GLIB requires SUNROOM_BUILD_SUNFOIL")
    endif()
    add_subdirectory(sunfoil-glib)
endif()

option(SUNROOM_BUILD_SUNPANE "Build the Sunpane application launcher")
if(SUNROOM_BUILD_SUNPANE)
    if(NOT TARGET sunfoil-glib)
        message(FATAL_ERROR "SUNROOM_BUILD_SUNPANE requires SUNROOM_BUILD_SUNFOIL_GLIB")
    endif()
    add_subdirectory(sunpane)
endif()

if(BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING AND TARGET sunward AND TARGET daylight)
    add_test(NAME sunward.daylight
        COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/sunward/tests/headless.sh" "$<TARGET_FILE:sunward>"
            sh "${CMAKE_CURRENT_SOURCE_DIR}/sunward/tests/daylight.sh" "$<TARGET_FILE:daylight>"
    )
    set_tests_properties(sunward.daylight PROPERTIES TIMEOUT 20)
endif()

if(BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING AND TARGET sunward AND TARGET sunfoil-windows-test)
    foreach(window IN ITEMS first second)
        add_test(NAME sunfoil.windows.close-${window}
            COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/sunward/tests/headless.sh" "$<TARGET_FILE:sunward>"
                sh "${CMAKE_CURRENT_SOURCE_DIR}/sunfoil/tests/wayland.sh" "$<TARGET_FILE:sunfoil-windows-test>" ${window}
        )
        set_tests_properties(sunfoil.windows.close-${window} PROPERTIES TIMEOUT 20)
    endforeach()
endif()

if(BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING AND TARGET sunfoil-glib-app-test)
    find_program(DBUS_RUN_SESSION dbus-run-session REQUIRED)
    find_program(GDBUS gdbus REQUIRED)
    add_test(NAME sunfoil-glib.application
        COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/sunward/tests/headless.sh" "$<TARGET_FILE:sunward>"
            sh "${CMAKE_CURRENT_SOURCE_DIR}/sunfoil/tests/wayland.sh" "${DBUS_RUN_SESSION}"
            "--config-file=${CMAKE_CURRENT_SOURCE_DIR}/sunfoil-glib/tests/session.conf" --
            sh "${CMAKE_CURRENT_SOURCE_DIR}/sunfoil-glib/tests/application.sh" "$<TARGET_FILE:sunfoil-glib-app-test>" "${GDBUS}"
    )
    set_tests_properties(sunfoil-glib.application PROPERTIES TIMEOUT 20)
endif()
