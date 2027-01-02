{
  pkgs ? null,
  lib ? if pkgs != null then pkgs.lib else throw "nur-packages/lib requires either `lib` or `pkgs`",
}:

let
  # Nix strings cannot contain NUL (0x00); escape all other ASCII control bytes
  # that lack a dedicated shorthand (\t, \n, \r) using YSH \u{...} syntax.
  controlCodes =
    lib.range 1 8
    ++ [
      11
      12
    ]
    ++ lib.range 14 31
    ++ [ 127 ];
  toHex2 = n: lib.toLower (lib.fixedWidthString 2 "0" (lib.toHexString n));
  controlChars = map (n: builtins.fromJSON ''"\u00${toHex2 n}"'') controlCodes;
  controlEscapes = map (n: "\\u{${toHex2 n}}") controlCodes;
in
{
  /*
    Escape a string into a YSH `u'...'` literal so arbitrary text can be
    embedded safely in generated YSH scripts.

    # Example

    ```nix
    toYshString "it's\n"
    # => "u'it\\'s\\n'"
    ```
  */
  toYshString =
    s:
    "u'${
      lib.replaceStrings
        (
          [
            "\\"
            "'"
            "\n"
            "\r"
            "\t"
          ]
          ++ controlChars
        )
        (
          [
            "\\\\"
            "\\'"
            "\\n"
            "\\r"
            "\\t"
          ]
          ++ controlEscapes
        )
        (toString s)
    }'";
}
