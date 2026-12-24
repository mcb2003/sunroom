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
                --replace-fail 'sunroom-compositor' "$out/bin/sunroom-compositor"
            '';
            passthru.providedSessions = [ "sunroom" ];

            meta = {
              description = "Sunroom Wayland compositor";
              license = pkgs.lib.licenses.gpl3Only;
              mainProgram = "sunroom-compositor";
            };
          };
        }
      );

      checks = forLinux (system: {
        compositor = self.packages.${system}.default;
      });

      devShells = forLinux (system: {
        default = nixpkgs.legacyPackages.${system}.mkShell {
          inputsFrom = [ self.packages.${system}.default ];
          packages = [ nixpkgs.legacyPackages.${system}.gdb ];
        };
      });
    };
}
