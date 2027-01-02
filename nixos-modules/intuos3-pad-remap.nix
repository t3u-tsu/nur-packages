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

  # Mirrors the key and modifier tables in pkgs/intuos3-pad-remap/src/intuos3-pad-remap.c.
  validModifiers = [
    "CTRL"
    "LEFTCTRL"
    "SHIFT"
    "LEFTSHIFT"
    "ALT"
    "LEFTALT"
    "SUPER"
    "META"
    "LEFTMETA"
  ];

  validKeys =
    lib.stringToCharacters "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"
    ++ map (n: "F${toString n}") (lib.range 1 12)
    ++ [
      "SPACE"
      "ENTER"
      "TAB"
      "ESC"
      "BACKSPACE"
      "DELETE"
      "UP"
      "DOWN"
      "LEFT"
      "RIGHT"
      "HOME"
      "END"
      "PAGEUP"
      "PAGEDOWN"
      "MINUS"
      "EQUAL"
      "LEFTBRACE"
      "RIGHTBRACE"
      "SEMICOLON"
      "APOSTROPHE"
      "GRAVE"
      "BACKSLASH"
      "COMMA"
      "DOT"
      "SLASH"
      "LEFTCTRL"
      "CTRL"
      "RIGHTSHIFT"
      "LEFTSHIFT"
      "SHIFT"
      "LEFTALT"
      "ALT"
      "LEFTMETA"
      "SUPER"
      "META"
      "RIGHTMETA"
    ];

  normalizeKeyToken =
    raw:
    let
      upper = lib.toUpper (lib.trim raw);
    in
    lib.removePrefix "KEY_" upper;

  isValidButtonAction =
    raw:
    let
      trimmed = lib.trim raw;
      upper = lib.toUpper trimmed;
      parts = lib.splitString "+" trimmed;
      modParts = lib.init parts;
      keyPart = lib.last parts;
    in
    trimmed != ""
    && (
      upper == "NONE"
      || (
        lib.hasPrefix "HOLD:" upper
        && lib.elem (normalizeKeyToken (
          lib.substring 5 (builtins.stringLength trimmed - 5) trimmed
        )) validKeys
      )
      || (
        lib.length modParts <= 8
        && lib.all (m: lib.elem (normalizeKeyToken m) validModifiers) modParts
        && lib.elem (normalizeKeyToken keyPart) validKeys
      )
    );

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
      defaultText = lib.literalExpression "pkgs.nur.repos.t3u.intuos3-pad-remap";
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
    assertions =
      lib.mapAttrsToList (name: _: {
        assertion = lib.elem name validButtons;
        message = "services.intuos3-pad-remap.buttons.${name}: button name must be one of btn0 through btn7";
      }) cfg.buttons
      ++ lib.mapAttrsToList (name: action: {
        assertion = isValidButtonAction action;
        message = "services.intuos3-pad-remap.buttons.${name}: invalid button action '${action}'";
      }) cfg.buttons;

    hardware.uinput.enable = true;

    systemd.services.intuos3-pad-remap = {
      description = "Remap Wacom Intuos3 pad ExpressKeys and touch strips";
      wantedBy = [ "multi-user.target" ];
      unitConfig = {
        StartLimitIntervalSec = 60;
        StartLimitBurst = 5;
      };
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
        # Exit 2 (CLI error) and 78 (EX_CONFIG from --check) will not recover on retry.
        RestartPreventExitStatus = [
          2
          78
        ];
        NoNewPrivileges = true;
        ProtectSystem = "strict";
        ProtectHome = true;
        PrivateTmp = true;
        PrivateNetwork = true;
        ProtectKernelTunables = true;
        ProtectKernelModules = true;
        ProtectControlGroups = true;
        RestrictNamespaces = true;
        RestrictRealtime = true;
        RestrictSUIDSGID = true;
        LockPersonality = true;
        MemoryDenyWriteExecute = true;
        SystemCallArchitectures = "native";
      };
    };
  };
}
