# Sunroom

Sunroom is an experimental Wayland desktop for Linux on the big screen.
[Sunward](sunward/) is its Wayland compositor.

## Build and run with Nix

Run these commands from the repository root in an existing Wayland session.
Replace `foot` with a Wayland terminal installed on your system.

```sh
nix build
./result/bin/sunward -s 'foot'
```

## Wayland login session

The `sunroom.desktop` session uses [UWSM](https://github.com/Vladimir-csp/uwsm)
to manage the graphical session and start XDG autostart applications. Install
UWSM and its systemd user units alongside Sunroom. On NixOS, enable
`programs.uwsm.enable` and add the Sunroom package to
`services.displayManager.sessionPackages`.

To start an application only when logging into Sunroom, add
`OnlyShowIn=X-Sunroom;` to its entry in `~/.config/autostart/`. Running
`sunward` directly leaves the surrounding desktop session alone.
To omit the login entry, configure with `-DSUNROOM_INSTALL_SESSION=OFF`.

## Development

Enter the build environment with `nix develop`. See the
[Sunward build instructions](sunward/README.md#build) for manual dependencies
and a standalone build.

```sh
cmake --workflow --preset dev
./build/dev/sunward/sunward -s 'foot'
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
**Run Build Task** builds Sunward, **Run Test Task** builds and runs
the tests, and **F5** launches Sunward under GDB.

## License

Sunroom is licensed under the [GNU General Public License, version 3 only](LICENSE)
(`GPL-3.0-only`). [Sunfoil is available under the MIT License](sunfoil/LICENSE).
