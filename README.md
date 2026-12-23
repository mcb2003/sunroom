# Sunroom

Sunroom is an experimental Wayland desktop for Linux on the big screen.

## Build and run with Nix

Run these commands from the repository root in an existing Wayland session.
Replace `foot` with a Wayland terminal installed on your system.

```sh
nix build
./result/bin/sunroom-compositor -s 'foot'
```

## Development

Use `nix develop` to enter the build environment. For a manual build, install
a C compiler, Meson 1.1 or newer, Ninja, pkg-config and the development files
for wlroots 0.20, Wayland, wayland-protocols 1.47 or newer, Pixman and
libxkbcommon.

```sh
meson setup build
meson compile -C build
./build/compositor/sunroom-compositor -s 'foot'
```

## License

Sunroom is licensed under the [GNU General Public License, version 3 only](LICENSE)
(`GPL-3.0-only`). All contributions to Sunroom use this license.

The starting point for the compositor is [TinyWL from wlroots 0.20.3](https://gitlab.freedesktop.org/wlroots/wlroots/-/tree/0.20.3/tinywl).
The original TinyWL source is available under its upstream [CC0 dedication](LICENSES/CC0-1.0.txt).
