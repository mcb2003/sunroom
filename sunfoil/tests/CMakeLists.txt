# SPDX-License-Identifier: MIT

add_executable(sunfoil-resource-test resources.cpp)
target_include_directories(sunfoil-resource-test PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(sunfoil-resource-test PRIVATE Sunfoil::Sunfoil)
set(fixtures "${CMAKE_CURRENT_BINARY_DIR}/resource-fixtures")
add_test(NAME sunfoil.resources COMMAND sunfoil-resource-test "${fixtures}")
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set_tests_properties(sunfoil.resources PROPERTIES
        ENVIRONMENT "XDG_DATA_HOME=${fixtures}/user-storage;SDL_STORAGE_USER_DRIVER=generic"
    )
endif()

if(TARGET sunward)
    find_package(Threads REQUIRED)
    add_executable(sunfoil-windows-test windows.cpp)
    target_link_libraries(sunfoil-windows-test PRIVATE Sunfoil::Sunfoil SDL3::SDL3 Threads::Threads)
endif()
