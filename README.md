# nur-packages

**t3u-tsu's personal [NUR](https://github.com/nix-community/NUR) repository**

![Build and check](https://github.com/t3u-tsu/nur-packages/workflows/Build%20and%20check/badge.svg)

## Packages

| Package | Description |
| --- | --- |
| `brscan2` | Brother brscan2 SANE backend driver |
| `cups-brother-dcp750cn` | Brother DCP-750CN LPR and CUPS printer driver |
| `niri-tablet-output` | Cycle niri pen tablet output mapping with a Wayland border flash |

## NixOS modules

| Module | Option | Description |
| --- | --- | --- |
| `brscan2` | `hardware.sane.brscan2` | Brother brscan2 SANE backend and network scanner configuration |

## Usage

### Flake

```nix
{
  inputs.nur-packages.url = "github:t3u-tsu/nur-packages";

  outputs = { self, nixpkgs, nur-packages, ... }: {
    nixosConfigurations.my-host = nixpkgs.lib.nixosSystem {
      system = "x86_64-linux";
      modules = [
        nur-packages.nixosModules.brscan2
        {
          nixpkgs.overlays = [ nur-packages.overlays.default ];
        }
      ];
    };
  };
}
```

```console
nix shell github:t3u-tsu/nur-packages#niri-tablet-output
```

### NUR

```nix
{
  inputs.nur.url = "github:nix-community/NUR";

  outputs = { self, nixpkgs, nur, ... }: {
    nixosConfigurations.my-host = nixpkgs.lib.nixosSystem {
      system = "x86_64-linux";
      modules = [
        nur.modules.nixos.default
        nur.repos.t3u-tsu.modules.nixos.brscan2
      ];
    };
  };
}
```

Packages are available as `pkgs.nur.repos.t3u-tsu.<package>`.
