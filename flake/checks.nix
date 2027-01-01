{
  inputs,
  ...
}:
let
  inherit (inputs.nixpkgs) lib;
  moduleCheck =
    system: pkgs: name: modules:
    let
      evaluated = lib.nixosSystem {
        modules = [
          {
            nixpkgs.hostPlatform = system;
            nixpkgs.config.allowUnfree = true;
            system.stateVersion = lib.trivial.release;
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
      pkgs.runCommand "module-eval-${name}" { } ''
        touch $out
      ''
    );
in
{
  perSystem =
    { system, pkgs, ... }:
    lib.optionalAttrs (lib.hasSuffix "linux" system) {
      checks = {
        module-eval-brscan2 = moduleCheck system pkgs "brscan2" [
          inputs.self.nixosModules.brscan2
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
        module-eval-intuos3-pad-remap = moduleCheck system pkgs "intuos3-pad-remap" [
          inputs.self.nixosModules.intuos3-pad-remap
          {
            services.intuos3-pad-remap = {
              enable = true;
              buttons.btn0 = "ctrl+z";
            };
          }
        ];
      };
    };
}
