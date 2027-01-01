final: prev:
let
  inherit (import ../lib { inherit (prev) lib; }) toYshString;
  interpreter = prev.lib.getExe final.oils-for-unix.ysh;
  check = "${interpreter} -n > /dev/null";
  writeYsh =
    name: argsOrScript:
    # Derivations are attrsets but are scripts, not makeScriptWriter args.
    if prev.lib.isAttrs argsOrScript && !prev.lib.isDerivation argsOrScript then
      prev.writers.makeScriptWriter ({ inherit interpreter check; } // argsOrScript) name
    else
      prev.writers.makeScriptWriter { inherit interpreter check; } name argsOrScript;
  writeYshBin = name: writeYsh "/bin/${name}";
in
{
  writers = prev.writers // {
    inherit writeYsh writeYshBin;
  };

  inherit writeYsh writeYshBin toYshString;

  writeYshApplication =
    {
      name,
      text,
      runtimeInputs ? [ ],
      checkPhase ? null,
      meta ? { },
      passthru ? { },
      derivationArgs ? { },
    }:
    prev.writeTextFile {
      inherit
        name
        passthru
        derivationArgs
        ;
      meta = {
        mainProgram = name;
      }
      // meta;
      executable = true;
      destination = "/bin/${name}";
      allowSubstitutes = true;
      preferLocalBuild = false;
      text = ''
        #!${interpreter}
      ''
      + prev.lib.optionalString (runtimeInputs != [ ]) ''
        setglobal ENV.PATH = "${prev.lib.makeBinPath runtimeInputs}" ++ (":" ++ get(ENV, 'PATH', "") if (get(ENV, 'PATH', "") !== "") else "")
      ''
      + text;
      checkPhase = if checkPhase == null then "${interpreter} -n \"$target\" > /dev/null" else checkPhase;
    };
}
