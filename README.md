# Sunroom

Sunroom is an experimental Wayland desktop for Linux on the big screen.
[Sunward](sunward/) is its Wayland compositor.
[Sunfoil](sunfoil/) is its C++ application framework.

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

Enter the build environment with `nix develop` and run the development workflow
from the repository root.

```sh
cmake --workflow --preset dev
./build/dev/sunward/sunward -s 'foot'
```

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
