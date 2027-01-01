{
  description = "t3u-tsu's personal NUR repository";
  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixpkgs-unstable";
  outputs =
    { self, nixpkgs }:
    let
      inherit (nixpkgs) lib;
      forAllSystems = lib.genAttrs lib.systems.flakeExposed;
      # Flake outputs are evaluated by `nix flake check` with a plain nixpkgs;
      # allow the repository's unfree drivers there as well.
      pkgsFor = system: import nixpkgs {
        inherit system;
        config.allowUnfree = true;
      };
      moduleCheck =
        system: name: modules:
        let
          evaluated = lib.nixosSystem {
            modules = [
              {
                nixpkgs.hostPlatform = system;
                nixpkgs.config.allowUnfree = true;
                system.stateVersion = "25.11";
                fileSystems."/" = {
                  device = "/dev/null";
                  fsType = "ext4";
                };
                boot.loader.grub.enable = false;
              }
            ]
            ++ modules;
          };
          toplevel = evaluated.config.system.build.toplevel;
        in
        builtins.seq toplevel.drvPath (
          (pkgsFor system).runCommand "module-eval-${name}" { } ''
            touch $out
          ''
        );
    in
    {
      lib = import ./lib { inherit lib; };
      legacyPackages = forAllSystems (system: import ./default.nix { pkgs = pkgsFor system; });
      packages = forAllSystems (
        system: lib.filterAttrs (_: v: lib.isDerivation v) self.legacyPackages.${system}
      );
      overlays = import ./overlays;
      nixosModules = import ./nixos-modules;
      checks = forAllSystems (
        system:
        lib.optionalAttrs (lib.hasSuffix "linux" system) {
          module-eval-brscan2 = moduleCheck system "brscan2" [
            self.nixosModules.brscan2
            {
              hardware.sane.brscan2 = {
                enable = true;
                netDevices.test = {
                  model = "DCP-750CN";
                  ip = "192.0.2.1";
                };
              };
            }
          ];
          module-eval-intuos3-pad-remap = moduleCheck system "intuos3-pad-remap" [
            self.nixosModules.intuos3-pad-remap
            {
              services.intuos3-pad-remap = {
                enable = true;
                buttons.btn0 = "ctrl+z";
              };
            }
          ];
        }
      );
    };
}
