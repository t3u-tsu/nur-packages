{
  pkgs ? import <nixpkgs> { },
  lib ? pkgs.lib,
}:

{
  lib = import ./lib { inherit lib; };
  nixosModules = import ./nixos-modules;
  overlays = import ./overlays;

  brscan2 = pkgs.callPackage ./pkgs/brscan2 { };
  cups-brother-dcp750cn = pkgs.callPackage ./pkgs/cups-brother-dcp750cn { };
  intuos3-pad-remap = pkgs.callPackage ./pkgs/intuos3-pad-remap { };
  niri-tablet-output = pkgs.callPackage ./pkgs/niri-tablet-output { };
}
