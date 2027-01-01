{
  config,
  lib,
  pkgs,
  utils,
  ...
}:

let
  cfg = config.services.intuos3-pad-remap;

  singleLineStr = lib.types.strMatching "[^\n#]+";

  stripActionType = lib.types.enum [
    "none"
    "wheel"
    "ctrl+wheel"
    "shift+wheel"
  ];

  validButtons = map (n: "btn${toString n}") (lib.range 0 7);

  buttonLines = map (name: "${name} = ${cfg.buttons.${name}}") (
    lib.sort builtins.lessThan (builtins.attrNames cfg.buttons)
  );

  configFile = pkgs.writeText "intuos3-pad-remap.conf" (
    lib.concatStringsSep "\n" (
      [ "device = ${cfg.deviceName}" ]
      ++ buttonLines
      ++ [
        "left_strip = ${cfg.leftStrip}"
        "right_strip = ${cfg.rightStrip}"
      ]
    )
    + "\n"
  );
in
{
  options.services.intuos3-pad-remap = {
    enable = lib.mkEnableOption "Wacom Intuos3 pad ExpressKeys and touch strips remapping";

    package = lib.mkOption {
      type = lib.types.package;
      default = pkgs.callPackage ../pkgs/intuos3-pad-remap { };
      defaultText = lib.literalExpression "pkgs.nur.repos.t3u-tsu.intuos3-pad-remap";
      description = "The intuos3-pad-remap package to use.";
    };

    deviceName = lib.mkOption {
      type = singleLineStr;
      default = "Wacom Intuos3 6x8 Pad";
      description = "Exact evdev device name of the tablet pad to remap.";
    };

    buttons = lib.mkOption {
      type = lib.types.attrsOf singleLineStr;
      default = { };
      example = {
        btn0 = "ctrl+z";
        btn2 = "hold:space";
      };
      description = "Mapping from ExpressKey names (btn0 through btn7) to key actions.";
    };

    leftStrip = lib.mkOption {
      type = stripActionType;
      default = "none";
      description = "Action mapped to the left touch strip.";
    };

    rightStrip = lib.mkOption {
      type = stripActionType;
      default = "none";
      description = "Action mapped to the right touch strip.";
    };
  };

  config = lib.mkIf cfg.enable {
    assertions = lib.mapAttrsToList (name: _: {
      assertion = lib.elem name validButtons;
      message = "services.intuos3-pad-remap.buttons.${name}: button name must be one of btn0 through btn7";
    }) cfg.buttons;

    hardware.uinput.enable = true;

    systemd.services.intuos3-pad-remap = {
      description = "Remap Wacom Intuos3 pad ExpressKeys and touch strips";
      wantedBy = [ "multi-user.target" ];
      serviceConfig = {
        ExecStartPre = utils.escapeSystemdExecArgs [
          (lib.getExe cfg.package)
          "--check"
          "-c"
          configFile
        ];
        ExecStart = utils.escapeSystemdExecArgs [
          (lib.getExe cfg.package)
          "-c"
          configFile
        ];
        Restart = "on-failure";
        RestartSec = 3;
        NoNewPrivileges = true;
        ProtectSystem = "strict";
        ProtectHome = true;
        PrivateTmp = true;
        PrivateNetwork = true;
      };
    };
  };
}
