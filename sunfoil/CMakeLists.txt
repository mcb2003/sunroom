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
if(NOT DEFINED SUNROOM_BUILD_DATADIR)
    include(cmake/BuildLayout.cmake)
endif()

find_package(SDL3 3.4 CONFIG REQUIRED)
find_package(SDL3_image 3.4 CONFIG REQUIRED)
find_package(Freetype REQUIRED)
find_package(harfbuzz CONFIG REQUIRED)
find_package(Vulkan REQUIRED)

# Build the plugin and its pinned RmlUi together. Use the HarfBuzz sample
# sources from that same revision.
set(CPM_USE_LOCAL_PACKAGES OFF)
# Link source dependencies into the application so an installed example does
# not depend on libraries in the build tree.
set(BUILD_SHARED_LIBS OFF)
set(RMLUI_FONT_ENGINE none CACHE STRING "RmlUi built-in font engine")
FetchContent_Declare(rmlui_accessibility
    GIT_REPOSITORY https://github.com/mcb2003/RmlUi-Accessibility.git
    GIT_TAG e1bb3733210775768168bb1e9368ba62bf349c09
    EXCLUDE_FROM_ALL
)
FetchContent_MakeAvailable(rmlui_accessibility)
FetchContent_GetProperties(RmlUi SOURCE_DIR rmlui_source)
if(NOT EXISTS "${rmlui_source}/Samples/basic/harfbuzz/src/FontEngineInterfaceHarfBuzz.cpp")
    message(FATAL_ERROR "Sunfoil requires the RmlUi source tree")
endif()

set(CMAKE_CXX_EXTENSIONS OFF)
add_library(sunfoil
    src/Application.cpp
    src/Images.cpp
    src/Resources.cpp
    src/UiResources.cpp
    src/Window.cpp
    src/sdl/SdlPlatform.cpp
    src/sdl/SdlResources.cpp
    src/vulkan/VulkanRenderer.cpp
)
add_library(Sunfoil::Sunfoil ALIAS sunfoil)
target_compile_features(sunfoil PUBLIC cxx_std_20)
target_include_directories(sunfoil
    PUBLIC "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    PRIVATE src "${CMAKE_CURRENT_BINARY_DIR}"
)
target_compile_definitions(sunfoil PRIVATE RMLUI_SDL_VERSION_MAJOR=3)
target_link_libraries(sunfoil
    PUBLIC RmlUi::RmlUi
    PRIVATE SDL3::SDL3 SDL3_image::SDL3_image RmlUi::Accessibility Vulkan::Vulkan
)
set_property(TARGET sunfoil PROPERTY SPDX_LICENSE "${PROJECT_SPDX_LICENSE}")

include(cmake/HarfBuzz.cmake)

set(default_rcss "${rmlui_source}/Samples/assets/rml.rcss")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${default_rcss}")
file(READ "${default_rcss}" RMLUI_DEFAULT_STYLE)
configure_file(src/Defaults.h.in "${CMAKE_CURRENT_BINARY_DIR}/Defaults.h" @ONLY)

option(SUNFOIL_BUILD_DAYLIGHT "Build the Daylight example" ON)
if(SUNFOIL_BUILD_DAYLIGHT)
    add_subdirectory(examples/daylight)
endif()

if(BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING)
    add_subdirectory(tests)
endif()
