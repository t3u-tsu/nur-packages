{
  lib,
  stdenv,
  coreutils,
  makeBinaryWrapper,
  oils-for-unix,
  pkg-config,
  wayland,
  wayland-protocols,
  wayland-scanner,
  wlr-protocols,
}:

stdenv.mkDerivation (finalAttrs: {
  pname = "niri-tablet-output";
  version = "0.1.0";

  src = ./src;

  strictDeps = true;

  nativeBuildInputs = [
    pkg-config
    wayland-scanner
    makeBinaryWrapper
  ];

  nativeCheckInputs = [
    oils-for-unix
  ];

  buildInputs = [
    wayland
    oils-for-unix
  ];

  makeFlags = [
    "PREFIX=$(out)"
    "WAYLAND_PROTOCOLS_DIR=${wayland-protocols}/share/wayland-protocols"
    "WLR_PROTOCOLS_DIR=${wlr-protocols}/share/wlr-protocols"
  ];

  doCheck = true;

  checkPhase = ''
    runHook preCheck
    ysh -n tablet-output.ysh >/dev/null
    ysh tablet-output.ysh --help >/dev/null
    if ./niri-output-flash >/dev/null 2>&1; then
      echo "expected niri-output-flash without arguments to fail" >&2
      exit 1
    fi
    if ./niri-output-flash DP-1 not-a-color >/dev/null 2>&1; then
      echo "expected niri-output-flash with invalid color to fail" >&2
      exit 1
    fi
    runHook postCheck
  '';

  postInstall = ''
    wrapProgram "$out/bin/niri-tablet-output" \
      --prefix PATH : "$out/bin:${lib.makeBinPath [ coreutils ]}"
  '';

  meta = {
    homepage = "https://github.com/t3u-tsu/nur-packages/tree/main/pkgs/niri-tablet-output";
    description = "Cycle niri pen tablet output mapping with a Wayland border flash";
    license = lib.licenses.mit;
    platforms = lib.platforms.linux;
    mainProgram = "niri-tablet-output";
    maintainers = [
      {
        name = "t3u";
        github = "t3u-tsu";
        githubId = 193224854;
      }
    ];
  };
})
