# Private game dependencies extend the SDK's pinned environment.
{ pkgs }:
let
  buildInputs = with pkgs; [ alsa-lib fontconfig gtk3 ];
in
{
  # All project inputs to the cache are in this file.
  env.MITCH_CACHE_DEVSHELL = "1";
  packages = [ pkgs.nodejs_26 ];
  inherit buildInputs;
  runtimeLibraries = with pkgs; buildInputs ++ [ pango cairo atk glib harfbuzz gdk-pixbuf ];
}
