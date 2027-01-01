{
  lib,
  stdenv,
}:

stdenv.mkDerivation (finalAttrs: {
  pname = "intuos3-pad-remap";
  version = "0.1.0";

  src = ./src;

  strictDeps = true;

  makeFlags = [
    "PREFIX=$(out)"
  ];

  doCheck = true;

  checkPhase = ''
    runHook preCheck

    valid_config="$TMPDIR/valid.conf"
    cat > "$valid_config" <<'EOF'
    device = Wacom Intuos3 6x8 Pad
    btn0 = ctrl+z
    btn2 = hold:space
    btn3 = shift+tab
    left_strip = ctrl+wheel
    right_strip = wheel
    EOF
    ./intuos3-pad-remap --check -c "$valid_config"

    invalid_key_config="$TMPDIR/invalid-key.conf"
    echo 'unknown_key = ctrl+z' > "$invalid_key_config"
    if ./intuos3-pad-remap --check -c "$invalid_key_config" 2>/dev/null; then
      echo "expected unknown config key to fail" >&2
      exit 1
    fi

    invalid_action_config="$TMPDIR/invalid-action.conf"
    echo 'btn0 = ctrl+notakey' > "$invalid_action_config"
    if ./intuos3-pad-remap --check -c "$invalid_action_config" 2>/dev/null; then
      echo "expected unknown key name to fail" >&2
      exit 1
    fi

    runHook postCheck
  '';

  meta = {
    description = "Remap Wacom Intuos3 pad ExpressKeys and touch strips via evdev/uinput";
    homepage = "https://github.com/t3u-tsu/nur-packages/tree/main/pkgs/intuos3-pad-remap";
    license = lib.licenses.mit;
    platforms = lib.platforms.linux;
    mainProgram = "intuos3-pad-remap";
    maintainers = [
      {
        name = "t3u";
        github = "t3u-tsu";
        githubId = 193224854;
      }
    ];
  };
})
