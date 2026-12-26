# SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 4.3...4.5)
project(Sunfoil
    DESCRIPTION "An accessible SDL and RmlUi application framework"
    SPDX_LICENSE "MIT"
)

if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
endif()
include(FetchContent)
include(GNUInstallDirs)

find_package(SDL3 3.4 CONFIG REQUIRED)
find_package(SDL3_image 3.4 CONFIG REQUIRED)
find_package(Freetype REQUIRED)
find_package(harfbuzz CONFIG REQUIRED)

# Build the plugin and its pinned RmlUi together.
set(CPM_USE_LOCAL_PACKAGES OFF)
# Build third-party dependencies as static libraries.
set(BUILD_SHARED_LIBS OFF)
set(RMLUI_FONT_ENGINE none CACHE STRING "RmlUi built-in font engine")
FetchContent_Declare(rmlui_accessibility
    GIT_REPOSITORY https://github.com/mcb2003/RmlUi-Accessibility.git
    GIT_TAG e1bb3733210775768168bb1e9368ba62bf349c09
    EXCLUDE_FROM_ALL
)
FetchContent_MakeAvailable(rmlui_accessibility)

set(CMAKE_CXX_EXTENSIONS OFF)
add_library(sunfoil src/Resources.cpp)
add_library(Sunfoil::Sunfoil ALIAS sunfoil)
target_compile_features(sunfoil PUBLIC cxx_std_20)
target_include_directories(sunfoil PUBLIC "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_link_libraries(sunfoil PUBLIC RmlUi::RmlUi PRIVATE SDL3::SDL3 RmlUi::Accessibility)
set_property(TARGET sunfoil PROPERTY SPDX_LICENSE "${PROJECT_SPDX_LICENSE}")
