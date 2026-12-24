# Private game dependencies extend the SDK's pinned environment.
{ pkgs }:
{
  # All private inputs to the shell are in this file.
  env.MITCH_CACHE_DEVSHELL = "1";
  packages = [ pkgs.nodejs_26 ];
  buildInputs = [ pkgs.alsa-lib pkgs.fontconfig pkgs.gtk3 ];
  runtimeLibraries = [
    pkgs.alsa-lib
    pkgs.fontconfig
    pkgs.gtk3
    pkgs.pango
    pkgs.cairo
    pkgs.atk
    pkgs.glib
    pkgs.harfbuzz
    pkgs.gdk-pixbuf
  ];
}
