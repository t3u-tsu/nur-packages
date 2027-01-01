{
  pkgs ? null,
  lib ? if pkgs != null then pkgs.lib else throw "nur-packages/lib requires either `lib` or `pkgs`",
}:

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
        [
          "\\"
          "'"
          "\n"
          "\r"
          "\t"
        ]
        [
          "\\\\"
          "\\'"
          "\\n"
          "\\r"
          "\\t"
        ]
        (toString s)
    }'";
}
