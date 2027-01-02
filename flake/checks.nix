{
  inputs,
  ...
}:
let
  inherit (inputs.nixpkgs) lib;

  evalNixos =
    system: modules:
    lib.nixosSystem {
      modules = [
        {
          nixpkgs.hostPlatform = system;
          nixpkgs.config.allowUnfree = true;
          system.stateVersion = lib.trivial.release;
          fileSystems."/" = {
            device = "/dev/null";
            fsType = "ext4";
          };
          boot.loader.grub.enable = false;
        }
      ]
      ++ modules;
    };

  moduleCheck =
    system: pkgs: name: modules:
    let
      toplevel = (evalNixos system modules).config.system.build.toplevel;
    in
    builtins.seq toplevel.drvPath (
      pkgs.runCommand "module-eval-${name}" { } ''
        touch "$out"
      ''
    );

  yshWritersCheck =
    pkgs:
    let
      yshPkgs = pkgs.extend inputs.self.overlays.ysh-writers;
      controlSample = builtins.fromJSON ''"\u0001\u001b\u007f"'';
      sampleInput = "it's a \\test\n\t\r" + controlSample;
      app = yshPkgs.writeYshApplication {
        name = "test-ysh-app";
        runtimeInputs = [ pkgs.coreutils ];
        text = ''
          const VALUE = ${yshPkgs.toYshString sampleInput}
          write --end "" -- $VALUE | od -An -tx1 -v | tr -d ' \n'
        '';
      };
      bin = yshPkgs.writeYshBin "test-ysh-bin" ''
        echo 'ok-bin'
      '';
      script = yshPkgs.writeYsh "test-ysh-script" ''
        echo 'ok-script'
      '';
    in
    pkgs.runCommand "check-ysh-writers" { } ''
      expected="697427732061205c746573740a090d011b7f"
      actual=$("${lib.getExe app}")
      if [ "$actual" != "$expected" ]; then
        echo "toYshString roundtrip mismatch: expected $expected, got $actual" >&2
        exit 1
      fi
      [ "$("${bin}/bin/test-ysh-bin")" = "ok-bin" ]
      [ "$("${script}")" = "ok-script" ]
      touch "$out"
    '';

  brscan2OutputCheck =
    system: pkgs:
    let
      mockBrscan2 = pkgs.runCommand "mock-brscan2" { } ''
        mkdir -p "$out/usr/local/Brother/sane/models2"
        cat > "$out/usr/local/Brother/sane/Brsane2.ini" <<'EOF'
        0x01be, 14, 1, "DCP-750CN", 131, 4
        EOF
      '';
      evaluated = evalNixos system [
        inputs.self.nixosModules.brscan2
        {
          hardware.sane.brscan2 = {
            enable = true;
            package = mockBrscan2;
            netDevices.test = {
              model = "DCP-750CN";
              ip = "192.0.2.1";
            };
          };
        }
      ];
      saneDir =
        evaluated.config.systemd.tmpfiles.settings."10-brscan2"."/usr/local/Brother/sane"."L+".argument;
    in
    pkgs.runCommand "check-module-brscan2-output" { } ''
      grep -Fx 'DEVICE=test , "DCP-750CN" , 0x4f9:0x1be , IP-ADDRESS=192.0.2.1 ' "${saneDir}/brsanenetdevice2.cfg" >/dev/null
      touch "$out"
    '';

  intuos3OutputCheck =
    system: pkgs:
    let
      evaluated = evalNixos system [
        inputs.self.nixosModules.intuos3-pad-remap
        {
          services.intuos3-pad-remap = {
            enable = true;
            buttons = {
              btn0 = "ctrl+z";
              btn2 = "hold:space";
            };
            leftStrip = "ctrl+wheel";
            rightStrip = "wheel";
          };
        }
      ];
      execStartPre = evaluated.config.systemd.services.intuos3-pad-remap.serviceConfig.ExecStartPre;
      intuos3Pkg = evaluated.config.services.intuos3-pad-remap.package;
    in
    pkgs.runCommand "check-module-intuos3-output"
      {
        inherit execStartPre;
        passAsFile = [ "execStartPre" ];
      }
      ''
        configPath=$(grep -oE '/nix/store/[0-9a-z]+-intuos3-pad-remap\.conf' "$execStartPrePath" | head -n1)
        test -n "$configPath"
        "${lib.getExe intuos3Pkg}" --check -c "$configPath"
        grep -Fx 'btn0 = ctrl+z' "$configPath" >/dev/null
        grep -Fx 'btn2 = hold:space' "$configPath" >/dev/null
        touch "$out"
      '';
in
{
  perSystem =
    { system, pkgs, ... }:
    {
      checks =
        lib.optionalAttrs (lib.meta.availableOn pkgs.stdenv.hostPlatform pkgs.oils-for-unix) {
          ysh-writers = yshWritersCheck pkgs;
        }
        // lib.optionalAttrs (system == "x86_64-linux") {
          module-eval-brscan2 = moduleCheck system pkgs "brscan2" [
            inputs.self.nixosModules.brscan2
            {
              hardware.sane.brscan2 = {
                enable = true;
                netDevices.test = {
                  model = "DCP-750CN";
                  ip = "192.0.2.1";
                };
              };
            }
          ];
        }
        # NixOS system evaluation requires Tier-1 Linux platforms (e.g., armv6l lacks GHC).
        //
          lib.optionalAttrs
            (lib.elem system [
              "x86_64-linux"
              "aarch64-linux"
            ])
            {
              module-eval-intuos3-pad-remap = moduleCheck system pkgs "intuos3-pad-remap" [
                inputs.self.nixosModules.intuos3-pad-remap
                {
                  services.intuos3-pad-remap = {
                    enable = true;
                    buttons.btn0 = "ctrl+z";
                  };
                }
              ];
              module-output-brscan2 = brscan2OutputCheck system pkgs;
              module-output-intuos3-pad-remap = intuos3OutputCheck system pkgs;
            };
    };
}
