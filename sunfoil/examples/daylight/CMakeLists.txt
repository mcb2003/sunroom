# SPDX-License-Identifier: MIT

add_executable(daylight main.cpp)
target_link_libraries(daylight PRIVATE Sunfoil::Sunfoil SDL3::SDL3)
set_property(TARGET daylight PROPERTY SPDX_LICENSE "${PROJECT_SPDX_LICENSE}")

file(RELATIVE_PATH installed_assets "${CMAKE_INSTALL_FULL_BINDIR}" "${CMAKE_INSTALL_FULL_DATADIR}/daylight")
target_compile_definitions(daylight PRIVATE DAYLIGHT_INSTALLED_ASSETS="${installed_assets}")

set(assets "${CMAKE_CURRENT_BINARY_DIR}/daylight-assets")
# Keep the executable beside its assets with multi-config generators.
set_target_properties(daylight PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/$<0:>")
foreach(file daylight.rml daylight.rcss)
    configure_file("${file}" "${assets}/${file}" COPYONLY)
endforeach()
foreach(file LatoLatin-Regular.ttf LatoLatin-Bold.ttf)
    configure_file("${rmlui_source}/Samples/assets/${file}" "${assets}/fonts/${file}" COPYONLY)
endforeach()
foreach(file Cairo-Regular.ttf Poppins-Regular.ttf)
    configure_file("${rmlui_source}/Samples/basic/harfbuzz/data/${file}" "${assets}/fonts/${file}" COPYONLY)
endforeach()
configure_file("${rmlui_source}/Samples/assets/LICENSE.txt" "${assets}/fonts/Lato-LICENSE.txt" COPYONLY)
configure_file("${rmlui_source}/Samples/basic/harfbuzz/data/LICENSE.txt" "${assets}/fonts/Arabic-Hindi-LICENSE.txt" COPYONLY)
configure_file("${PROJECT_SOURCE_DIR}/LICENSE" "${assets}/Sunfoil-LICENSE.txt" COPYONLY)
configure_file("${rmlui_source}/LICENSE.txt" "${assets}/RmlUi-LICENSE.txt" COPYONLY)
configure_file("${PROJECT_SOURCE_DIR}/src/vulkan/RmlUi_Vulkan/LICENSE.txt" "${assets}/Vulkan-backend-LICENSE.txt" COPYONLY)
configure_file("${PROJECT_SOURCE_DIR}/LICENSES/Glad.txt" "${assets}/Glad-LICENSE.txt" COPYONLY)
configure_file("${PROJECT_SOURCE_DIR}/LICENSES/Apache-2.0.txt" "${assets}/Apache-2.0.txt" COPYONLY)

install(TARGETS daylight)
install(DIRECTORY "${assets}/" DESTINATION "${CMAKE_INSTALL_DATADIR}/daylight")
