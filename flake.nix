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
              wayland-scanner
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
          SUNROOM_TEST_VULKAN_ICD = let
            pkgs = nixpkgs.legacyPackages.${system};
            arch = pkgs.lib.removeSuffix "-linux" system;
          in "${pkgs.mesa}/share/vulkan/icd.d/lvp_icd.${arch}.json";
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
            glibmm_2_68
            libsysprof-capture
            dbus
            vulkan-headers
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
