{
  description = "Personal NUR repository for Brother printer/scanner drivers, Wacom/niri utilities, and YSH helpers";
  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixpkgs-unstable";
    flake-parts.url = "github:hercules-ci/flake-parts";
  };
  outputs =
    inputs@{ flake-parts, ... }:
    flake-parts.lib.mkFlake { inherit inputs; } {
      imports = [
        ./flake/checks.nix
        ./flake/formatter.nix
        ./flake/lib.nix
        ./flake/nixos-modules.nix
        ./flake/overlays.nix
        ./flake/packages.nix
      ];
      systems = inputs.nixpkgs.lib.systems.flakeExposed;
    };
}
