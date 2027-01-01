{ pkgs ? import <nixpkgs> { } }:

{
  lib = import ./lib { inherit pkgs; };
  nixosModules = import ./nixos-modules;
  overlays = import ./overlays;

  brscan2 = pkgs.callPackage ./pkgs/brscan2 { };
  cups-brother-dcp750cn = pkgs.callPackage ./pkgs/cups-brother-dcp750cn { };
  niri-tablet-output = pkgs.callPackage ./pkgs/niri-tablet-output { };
}
