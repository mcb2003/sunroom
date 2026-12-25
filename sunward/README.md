# Sunward

Sunward is a Wayland compositor for the big screen, developed as part of Sunroom.
It can also be built and run independently.

## Build

Install a C11 compiler with GNU extensions, CMake 4.3 or newer, Ninja,
pkg-config and the development files for wlroots 0.20, Wayland,
wayland-protocols 1.47 or newer, Pixman and libxkbcommon. The headless
test uses `wayland-info` from `wayland-utils` and skips itself if the tool
is unavailable.

From this directory, run

```sh
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
```

To run Sunward nested in an existing Wayland session, replace `foot` with
a Wayland terminal installed on your system.

```sh
./build/sunward -s 'foot'
```

## License

Sunward is licensed under the [GNU General Public License, version 3 only](LICENSE)
(`GPL-3.0-only`).

The starting point for the compositor is [TinyWL from wlroots 0.20.3](https://gitlab.freedesktop.org/wlroots/wlroots/-/tree/0.20.3/tinywl).
The original TinyWL source is available under its upstream [CC0 dedication](LICENSES/CC0-1.0.txt).
