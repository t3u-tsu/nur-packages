{
  lib,
  ...
}:
let
  isFreeLicense =
    license:
    if builtins.isList license then
      builtins.all isFreeLicense license
    else if builtins.isAttrs license && license ? licenseType then
      lib.licenses.isFree license
    else
      license.free or true;
in
{
  perSystem =
    { pkgs, ... }:
    let
      nurAttrs = import ../default.nix { inherit pkgs; };
      isExposedPackage =
        v:
        lib.isDerivation v
        && lib.meta.availableOn pkgs.stdenv.hostPlatform v
        && isFreeLicense (v.meta.license or [ ]);
    in
    {
      legacyPackages = nurAttrs;
      packages = lib.filterAttrs (_: isExposedPackage) nurAttrs;
    };
}
