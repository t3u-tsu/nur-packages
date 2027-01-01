# nur-packages

**My personal [NUR](https://github.com/nix-community/NUR) repository**

![Build and check](https://github.com/t3u-tsu/nur-packages/workflows/Build%20and%20check/badge.svg)

## Packages

| Package | Description | Note |
| --- | --- | --- |
| `brscan2` | Brother brscan2 SANE backend driver | unfree |
| `cups-brother-dcp750cn` | Brother DCP-750CN LPR and CUPS printer driver | unfree |
| `intuos3-pad-remap` | Wacom Intuos3 pad ExpressKeys and touch strips remapper | |
| `niri-tablet-output` | Cycle niri pen tablet output mapping with a Wayland border flash | |

## NixOS modules

| Module | Option | Description |
| --- | --- | --- |
| `brscan2` | `hardware.sane.brscan2` | Brother brscan2 SANE backend and network scanner configuration |
| `intuos3-pad-remap` | `services.intuos3-pad-remap` | Wacom Intuos3 pad ExpressKeys and touch strips remapping service |

## Overlays

| Overlay | Exports | Description |
| --- | --- | --- |
| `default` | Packages from this repository | Package overlay for `pkgs` |
| `ysh-writers` | `writeYsh`, `writeYshBin`, `writeYshApplication`, `toYshString`; `writers.writeYsh`, `writers.writeYshBin` | YSH script writer helpers |

## Library

| Function | Description |
| --- | --- |
| `toYshString` | Escape a string into a YSH `u'...'` literal for generated scripts |

