# SPDX-License-Identifier: GPL-3.0-only

find_package(SDL3 3.4 CONFIG REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(GIO REQUIRED IMPORTED_TARGET gio-2.0)

include(FetchContent)
FetchContent_Declare(libnkutils
    URL https://codeload.github.com/sardemff7/libnkutils/tar.gz/d436ee7a35eae0a6f926f375727bb3f99bc285f4
    URL_HASH SHA256=761610f759fc330c75847d94307a74625fa04a560bca8e7452632c750e43da12
)
FetchContent_MakeAvailable(libnkutils)

# Build the XDG theme module and its dependencies from the upstream Meson source list.
set(nk_core "${libnkutils_SOURCE_DIR}/core")
add_library(sunpane-nkutils STATIC
    "${nk_core}/src/enum.c"
    "${nk_core}/src/gtk-settings.c"
    "${nk_core}/src/xdg-de.c"
    "${nk_core}/src/xdg-theme.c"
)
target_include_directories(sunpane-nkutils PUBLIC "${nk_core}/include")
target_compile_definitions(sunpane-nkutils PRIVATE NK_EXPORT= SYSCONFDIR="/etc")
target_link_libraries(sunpane-nkutils PUBLIC PkgConfig::GIO)

add_executable(sunpane src/main.cpp)
set_target_properties(sunpane PROPERTIES CXX_EXTENSIONS OFF SPDX_LICENSE "GPL-3.0-only")
target_link_libraries(sunpane PRIVATE Sunfoil::GLib SDL3::SDL3 sunpane-nkutils)

file(RELATIVE_PATH assets_from_binary "${CMAKE_INSTALL_FULL_BINDIR}" "${CMAKE_INSTALL_FULL_DATADIR}/sunpane")
target_compile_definitions(sunpane PRIVATE SUNPANE_ASSET_PATH="${assets_from_binary}")

set(assets "${SUNROOM_BUILD_DATADIR}/sunpane")
foreach(file IN ITEMS sunpane.rml sunpane.rcss)
    configure_file("data/${file}" "${assets}/${file}" COPYONLY)
endforeach()
# Use the same bundled UI font as Daylight.
FetchContent_GetProperties(RmlUi SOURCE_DIR rmlui_source)
configure_file("${rmlui_source}/Samples/assets/LatoLatin-Regular.ttf" "${assets}/fonts/LatoLatin-Regular.ttf" COPYONLY)
configure_file("${rmlui_source}/Samples/assets/LICENSE.txt" "${assets}/fonts/Lato-LICENSE.txt" COPYONLY)
configure_file("data/libnkutils-LICENSE.txt" "${assets}/libnkutils-LICENSE.txt" COPYONLY)

install(TARGETS sunpane)
install(DIRECTORY "${assets}/" DESTINATION "${CMAKE_INSTALL_DATADIR}/sunpane")
