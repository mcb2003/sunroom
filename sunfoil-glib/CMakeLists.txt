# SPDX-License-Identifier: MIT

find_package(SDL3 3.4 CONFIG REQUIRED)
find_package(Threads REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(GIOMM REQUIRED IMPORTED_TARGET giomm-2.68)

add_library(sunfoil-glib src/Application.cpp src/PollBridge.cpp)
add_library(Sunfoil::GLib ALIAS sunfoil-glib)
target_include_directories(sunfoil-glib PUBLIC "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_link_libraries(sunfoil-glib
    PUBLIC Sunfoil::Sunfoil PkgConfig::GIOMM
    PRIVATE SDL3::SDL3 Threads::Threads
)

if(BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING AND TARGET sunward)
    add_executable(sunfoil-glib-app-test tests/application.cpp)
    target_link_libraries(sunfoil-glib-app-test PRIVATE Sunfoil::GLib SDL3::SDL3 Threads::Threads)
endif()
