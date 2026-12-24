# Sunroom

Sunroom is an experimental Wayland desktop for Linux on the big screen.

## Build and run with Nix

Run these commands from the repository root in an existing Wayland session.
Replace `foot` with a Wayland terminal installed on your system.

```sh
nix build
./result/bin/sunroom-compositor -s 'foot'
```

## Wayland login session

The `sunroom.desktop` session uses [UWSM](https://github.com/Vladimir-csp/uwsm)
to manage the graphical session and start XDG autostart applications. Install
UWSM and its systemd user units alongside Sunroom. On NixOS, enable
`programs.uwsm.enable` and add the Sunroom package to
`services.displayManager.sessionPackages`.

To start an application only when logging into Sunroom, add
`OnlyShowIn=X-Sunroom;` to its entry in `~/.config/autostart/`. Running
`sunroom-compositor` directly leaves the surrounding desktop session alone.
To omit the login entry, configure with `-DSUNROOM_INSTALL_SESSION=OFF`.

## Development

Enter the build environment with `nix develop`. For a manual build, install a
C11 compiler with GNU extensions, CMake 4.3 or newer, Ninja, pkg-config and
the development files for wlroots 0.20, Wayland, wayland-protocols 1.47 or
newer, Pixman and libxkbcommon. The headless test uses `wayland-info` from
`wayland-utils` and skips itself if the tool is unavailable.

```sh
cmake --workflow --preset dev
./build/dev/compositor/sunroom-compositor -s 'foot'
```

The `dev` workflow configures, builds and tests with optimizations and debug
symbols. To repeat individual steps, use `cmake --preset dev`,
`cmake --build --preset dev` or `ctest --preset dev`.

Both presets generate `compile_commands.json` in their build directories.
To build and install a release under your home directory, run

```sh
cmake --preset release
cmake --build --preset release
cmake --install build/release --prefix "$HOME/.local"
```

### VS Code

Open the repository root with the development environment active
(`nix develop -c code .` on Nix). Install the recommended extensions and
select **Development** when CMake Tools asks for a configure preset.
**Run Build Task** builds the compositor, **Run Test Task** builds and runs
the tests, and **F5** launches the compositor under GDB.

## License

Sunroom is licensed under the [GNU General Public License, version 3 only](LICENSE)
(`GPL-3.0-only`). All contributions to Sunroom use this license.

The starting point for the compositor is [TinyWL from wlroots 0.20.3](https://gitlab.freedesktop.org/wlroots/wlroots/-/tree/0.20.3/tinywl).
The original TinyWL source is available under its upstream [CC0 dedication](LICENSES/CC0-1.0.txt).
