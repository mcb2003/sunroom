# SPDX-License-Identifier: MIT

set(harfbuzz_sample "${rmlui_source}/Samples/basic/harfbuzz/src")
target_sources(sunfoil PRIVATE
    "${harfbuzz_sample}/FontEngineInterfaceHarfBuzz.cpp"
    "${harfbuzz_sample}/FontFace.cpp"
    "${harfbuzz_sample}/FontFaceHandleHarfBuzz.cpp"
    "${harfbuzz_sample}/FontFaceLayer.cpp"
    "${harfbuzz_sample}/FontFamily.cpp"
    "${harfbuzz_sample}/FontProvider.cpp"
    "${harfbuzz_sample}/FreeTypeInterface.cpp"
    "${rmlui_source}/Source/Core/FontEngineDefault/FreeTypeInterface.cpp"
    "${harfbuzz_sample}/TextureLayout.cpp"
    "${harfbuzz_sample}/TextureLayoutRectangle.cpp"
    "${harfbuzz_sample}/TextureLayoutRow.cpp"
    "${harfbuzz_sample}/TextureLayoutTexture.cpp"
)
target_include_directories(sunfoil PRIVATE
    "${harfbuzz_sample}" "${rmlui_source}/Source/Core"
)
target_link_libraries(sunfoil PRIVATE Freetype::Freetype harfbuzz::harfbuzz)
