# Sunfoil

Sunfoil started as the application framework for Sunroom, a desktop designed
for the TV. It handles windows, input, Vulkan rendering and accessibility so
your app can work directly with RmlUi.

## Building

From the Sunroom root, run the development workflow.

```sh
nix develop -c cmake --workflow --preset dev
```

### Standalone build

For a standalone build, you'll need these tools and libraries. The
[CMake configuration](CMakeLists.txt) has the minimum versions.

- A C compiler and a C++20 compiler
- CMake and Ninja
- SDL3 and SDL3_image with PNG support
- FreeType and HarfBuzz
- Git
- Rust and Cargo for AccessKit
- A Vulkan loader and driver to run applications

Run these commands from the Sunfoil directory.

```sh
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
```

## Example

The [Daylight example](examples/daylight/) shows how to set up a Sunfoil app,
from linking the library in CMake to loading a document.

After building with the dev preset, you can run it from the Sunroom root.

```sh
nix develop -c ./build/dev/sunfoil/examples/daylight/daylight
```

## License

Sunfoil is available under the [MIT License](LICENSE). The dependencies and
bundled assets have their own license notices.
