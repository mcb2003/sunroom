# SPDX-License-Identifier: GPL-3.0-only

cmake_pkg_config(IMPORT wlroots-0.20 REQUIRED)
cmake_pkg_config(IMPORT wayland-server REQUIRED)
cmake_pkg_config(IMPORT wayland-protocols ">=1.47" REQUIRED)
cmake_pkg_config(IMPORT pixman-1 REQUIRED)
cmake_pkg_config(IMPORT xkbcommon REQUIRED)

add_executable(sunroom-compositor
    src/main.c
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
set_target_properties(sunroom-compositor PROPERTIES
    C_STANDARD 11
    C_STANDARD_REQUIRED YES
    C_EXTENSIONS YES
    SPDX_LICENSE "${PROJECT_SPDX_LICENSE}"
)
target_compile_definitions(sunroom-compositor PRIVATE WLR_USE_UNSTABLE)
target_link_libraries(sunroom-compositor PRIVATE
    PkgConfig::wlroots-0.20
    PkgConfig::wayland-server
    PkgConfig::wayland-protocols
    PkgConfig::pixman-1
    PkgConfig::xkbcommon
    m
)

if(CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "GNU")
    target_compile_options(sunroom-compositor PRIVATE
        -Wall -Wextra -Wpedantic
        # Wayland callbacks have fixed signatures.
        -Wno-unused-parameter
    )
endif()

install(TARGETS sunroom-compositor RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")

if(BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING)
    add_test(NAME compositor.headless
        COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/tests/headless.sh" "$<TARGET_FILE:sunroom-compositor>"
    )
    set_tests_properties(compositor.headless PROPERTIES TIMEOUT 15 SKIP_RETURN_CODE 77)

    add_executable(sunroom-slide-test tests/slide.c src/slide.c)
    target_compile_features(sunroom-slide-test PRIVATE c_std_11)
    target_include_directories(sunroom-slide-test PRIVATE src)
    target_link_libraries(sunroom-slide-test PRIVATE m)
    add_test(NAME compositor.slide COMMAND sunroom-slide-test)
endif()
