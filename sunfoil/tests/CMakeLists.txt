# SPDX-License-Identifier: MIT

add_executable(sunfoil-resource-test resources.cpp)
target_include_directories(sunfoil-resource-test PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(sunfoil-resource-test PRIVATE Sunfoil::Sunfoil)
add_test(NAME sunfoil.resources COMMAND sunfoil-resource-test)
