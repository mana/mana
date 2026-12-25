{
  description = "2D MMORPG client for The Mana World and related games";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixpkgs-unstable";

    # Guichan is not packaged in nixpkgs, so the submodule is used
    self.submodules = true;
  };

  outputs =
    { self, nixpkgs }:
    let
      inherit (nixpkgs) lib;
      systems = [
        "x86_64-linux"
        "aarch64-linux"
      ];
      forAllSystems =
        f: lib.genAttrs systems (system: f nixpkgs.legacyPackages.${system});
    in
    {
      packages = forAllSystems (pkgs: {
        default = pkgs.stdenv.mkDerivation {
          pname = "mana";
          version = self.shortRev or "dirty";
          src = self;

          nativeBuildInputs = with pkgs; [
            cmake
            gettext
            pkg-config
          ];

          buildInputs = with pkgs; [
            SDL2
            SDL2_image
            SDL2_mixer
            SDL2_net
            SDL2_ttf
            curl
            enet
            libGL
            libxml2
            physfs
            zlib
          ];

          cmakeFlags = [ "-DUSE_SYSTEM_GUICHAN=OFF" ];

          meta = {
            description = "2D MMORPG client";
            homepage = "https://www.manasource.org";
            license = lib.licenses.gpl2Plus;
            mainProgram = "mana";
            platforms = systems;
          };
        };
      });

      devShells = forAllSystems (pkgs: {
        default = pkgs.mkShell {
          inputsFrom = [
            self.packages.${pkgs.stdenv.hostPlatform.system}.default
          ];
        };
      });
    };
}
