# SPDX-License-Identifier: GPL-3.0-only

cmake_minimum_required(VERSION 4.3...4.5)

project(Sunward
    SPDX_LICENSE "GPL-3.0-only"
    DESCRIPTION "A Wayland compositor for the big screen"
    LANGUAGES C
)

include(GNUInstallDirs)
if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
endif()

cmake_pkg_config(IMPORT wlroots-0.20 REQUIRED)
cmake_pkg_config(IMPORT wayland-server REQUIRED)
cmake_pkg_config(IMPORT wayland-protocols ">=1.47" REQUIRED)
cmake_pkg_config(IMPORT pixman-1 REQUIRED)
cmake_pkg_config(IMPORT xkbcommon REQUIRED)

add_library(sunward-core OBJECT
    src/cursor.c src/cursor.h
    src/keyboard.c src/keyboard.h
    src/output.c src/output.h
    src/pointer.c src/pointer.h
    src/popup.c src/popup.h
    src/seat.c src/seat.h
    src/server.c src/server.h
    src/slide.c src/slide.h
    src/toplevel.c src/toplevel.h
    src/workspace.c src/workspace.h
)
add_executable(sunward src/main.c)
target_link_libraries(sunward PRIVATE sunward-core)
set_target_properties(sunward sunward-core PROPERTIES
    C_STANDARD 11
    C_STANDARD_REQUIRED YES
    C_EXTENSIONS YES
    SPDX_LICENSE "${PROJECT_SPDX_LICENSE}"
)
target_compile_definitions(sunward-core PUBLIC WLR_USE_UNSTABLE)
target_link_libraries(sunward-core PUBLIC
    PkgConfig::wlroots-0.20
    PkgConfig::wayland-server
    PkgConfig::wayland-protocols
    PkgConfig::pixman-1
    PkgConfig::xkbcommon
    m
)

if(CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "GNU")
    target_compile_options(sunward-core PUBLIC
        -Wall -Wextra -Wpedantic
        # Wayland callbacks have fixed signatures.
        -Wno-unused-parameter
    )
endif()

install(TARGETS sunward)

if(BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING)
    add_test(NAME sunward.headless
        COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/tests/headless.sh" "$<TARGET_FILE:sunward>"
    )
    set_tests_properties(sunward.headless PROPERTIES TIMEOUT 15 SKIP_RETURN_CODE 77)

    add_executable(sunward-input-test tests/input.c)
    target_compile_features(sunward-input-test PRIVATE c_std_11)
    target_include_directories(sunward-input-test PRIVATE src)
    target_link_libraries(sunward-input-test PRIVATE sunward-core)
    add_test(NAME sunward.input COMMAND sunward-input-test)

    add_executable(sunward-slide-test tests/slide.c src/slide.c)
    target_compile_features(sunward-slide-test PRIVATE c_std_11)
    target_include_directories(sunward-slide-test PRIVATE src)
    target_link_libraries(sunward-slide-test PRIVATE m)
    add_test(NAME sunward.slide COMMAND sunward-slide-test)

    cmake_pkg_config(IMPORT wayland-client REQUIRED)
    find_package(PkgConfig REQUIRED)
    pkg_get_variable(protocol_dir wayland-protocols pkgdatadir)
    find_program(WAYLAND_SCANNER NAMES wayland-scanner REQUIRED)
    set(xdg_shell "${protocol_dir}/stable/xdg-shell/xdg-shell.xml")
    add_custom_command(
        OUTPUT xdg-shell-client.h xdg-shell-client.c
        COMMAND "${WAYLAND_SCANNER}" client-header "${xdg_shell}" xdg-shell-client.h
        COMMAND "${WAYLAND_SCANNER}" private-code "${xdg_shell}" xdg-shell-client.c
        DEPENDS "${xdg_shell}"
        VERBATIM
    )
    add_executable(sunward-workspaces-test
        tests/workspaces.c xdg-shell-client.h xdg-shell-client.c
    )
    target_include_directories(sunward-workspaces-test PRIVATE src "${CMAKE_CURRENT_BINARY_DIR}")
    target_link_libraries(sunward-workspaces-test PRIVATE sunward-core PkgConfig::wayland-client)
    foreach(case lifecycle dialogs history)
        add_test(NAME sunward.workspaces.${case} COMMAND sunward-workspaces-test "${case}")
        set_tests_properties(sunward.workspaces.${case} PROPERTIES
            TIMEOUT 10
            ENVIRONMENT "WLR_BACKENDS=headless;WLR_HEADLESS_OUTPUTS=1;WLR_RENDERER=pixman;XKB_DEFAULT_LAYOUT=us;XKB_DEFAULT_VARIANT=;XKB_DEFAULT_OPTIONS="
        )
    endforeach()
endif()
