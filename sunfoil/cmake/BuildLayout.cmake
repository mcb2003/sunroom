# SPDX-License-Identifier: MIT

# Mirror the paths relative to the install prefix. If a destination is
# outside that prefix, mirror from the filesystem root to preserve the layout.
set(layout_prefix "${CMAKE_INSTALL_PREFIX}")
foreach(dir IN ITEMS BINDIR LIBDIR DATADIR)
    cmake_path(IS_PREFIX layout_prefix "${CMAKE_INSTALL_FULL_${dir}}" NORMALIZE inside_prefix)
    if(NOT inside_prefix)
        cmake_path(GET layout_prefix ROOT_PATH layout_prefix)
        break()
    endif()
endforeach()

cmake_path(RELATIVE_PATH CMAKE_INSTALL_FULL_BINDIR BASE_DIRECTORY "${layout_prefix}" OUTPUT_VARIABLE build_bindir)
cmake_path(RELATIVE_PATH CMAKE_INSTALL_FULL_LIBDIR BASE_DIRECTORY "${layout_prefix}" OUTPUT_VARIABLE build_libdir)
cmake_path(RELATIVE_PATH CMAKE_INSTALL_FULL_DATADIR BASE_DIRECTORY "${layout_prefix}" OUTPUT_VARIABLE build_datadir)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/${build_bindir}")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/${build_libdir}")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_LIBRARY_OUTPUT_DIRECTORY}")
set(SUNROOM_BUILD_DATADIR "${PROJECT_BINARY_DIR}/${build_datadir}")
