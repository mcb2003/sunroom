# SPDX-License-Identifier: GPL-3.0-only
{
  description = "Sunroom, a Wayland desktop for the big screen";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-26.11";

  outputs =
    { self, nixpkgs }:
    let
      forLinux = nixpkgs.lib.genAttrs [
        "x86_64-linux"
        "aarch64-linux"
      ];
    in
    {
      packages = forLinux (
        system:
        let
          pkgs = nixpkgs.legacyPackages.${system};
        in
        {
          default = pkgs.stdenv.mkDerivation {
            pname = "sunroom";
            version = pkgs.lib.trim (builtins.readFile ./VERSION);
            src = ./.;
            strictDeps = true;

            nativeBuildInputs = with pkgs; [
              cmake
              ninja
              pkg-config
            ];
            buildInputs = with pkgs; [
              wlroots_0_20
              wayland
              wayland-protocols
              pixman
              libxkbcommon
            ];

            doCheck = true;
            nativeCheckInputs = [ pkgs.wayland-utils ];

            # GDM starts sessions with a restricted PATH on NixOS.
            postInstall = ''
              substituteInPlace "$out/share/wayland-sessions/sunroom.desktop" \
                --replace-fail 'uwsm' '${pkgs.lib.getExe pkgs.uwsm}' \
                --replace-fail 'sunward' "$out/bin/sunward"
            '';
            passthru.providedSessions = [ "sunroom" ];

            meta = {
              description = "Sunroom desktop with the Sunward Wayland compositor";
              license = pkgs.lib.licenses.gpl3Only;
              mainProgram = "sunward";
            };
          };
        }
      );

      checks = forLinux (system: {
        sunward = self.packages.${system}.default;
      });

      devShells = forLinux (system: {
        default = nixpkgs.legacyPackages.${system}.mkShell {
          inputsFrom = [ self.packages.${system}.default ];
          packages = with nixpkgs.legacyPackages.${system}; [
            gdb
            git
            cargo
            rustc
            sdl3
            sdl3-image
            freetype
            harfbuzz
            vulkan-loader
            vulkan-validation-layers
          ];
          shellHook = let
            vulkanLoader = nixpkgs.legacyPackages.${system}.vulkan-loader;
          in ''
            export LD_LIBRARY_PATH="${nixpkgs.lib.makeLibraryPath [ vulkanLoader ]}''${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
          '';
        };
      });
    };
}
