# SPDX-License-Identifier: GPL-3.0-only

find_package(SDL3 3.4 CONFIG REQUIRED)

add_executable(sunpane src/main.cpp)
set_target_properties(sunpane PROPERTIES CXX_EXTENSIONS OFF SPDX_LICENSE "GPL-3.0-only")
target_link_libraries(sunpane PRIVATE Sunfoil::GLib SDL3::SDL3)

file(RELATIVE_PATH assets_from_binary "${CMAKE_INSTALL_FULL_BINDIR}" "${CMAKE_INSTALL_FULL_DATADIR}/sunpane")
target_compile_definitions(sunpane PRIVATE SUNPANE_ASSET_PATH="${assets_from_binary}")

set(assets "${SUNROOM_BUILD_DATADIR}/sunpane")
foreach(file IN ITEMS sunpane.rml sunpane.rcss)
    configure_file("data/${file}" "${assets}/${file}" COPYONLY)
endforeach()
# Use the same bundled UI font as Daylight.
include(FetchContent)
FetchContent_GetProperties(RmlUi SOURCE_DIR rmlui_source)
configure_file("${rmlui_source}/Samples/assets/LatoLatin-Regular.ttf" "${assets}/fonts/LatoLatin-Regular.ttf" COPYONLY)
configure_file("${rmlui_source}/Samples/assets/LICENSE.txt" "${assets}/fonts/Lato-LICENSE.txt" COPYONLY)

install(TARGETS sunpane)
install(DIRECTORY "${assets}/" DESTINATION "${CMAKE_INSTALL_DATADIR}/sunpane")
