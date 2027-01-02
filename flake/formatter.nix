{ inputs, lib, ... }:
let
  formatterSystems = lib.filter (s: lib.elem s inputs.nixpkgs.lib.systems.flakeExposed) [
    "x86_64-linux"
    "aarch64-linux"
    "x86_64-darwin"
    "aarch64-darwin"
  ];
in
{
  # nixfmt depends on GHC, which cannot bootstrap on all flakeExposed systems (e.g. armv6l-linux).
  flake.formatter = lib.genAttrs formatterSystems (
    system: inputs.nixpkgs.legacyPackages.${system}.nixfmt-tree
  );
}
