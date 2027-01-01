{
  inputs,
  lib,
  ...
}:
{
  perSystem =
    { system, ... }:
    let
      # Flake outputs are evaluated by `nix flake check` without the host's
      # nixpkgs config; allow the repository's unfree drivers there as well.
      pkgs = import inputs.nixpkgs {
        inherit system;
        config.allowUnfree = true;
      };
      nurAttrs = import ../default.nix { inherit pkgs; };
    in
    {
      legacyPackages = nurAttrs;
      packages = lib.filterAttrs (_: v: lib.isDerivation v) nurAttrs;
    };
}
