{ pkgs ? import <nixpkgs> { } }:
pkgs.mkShell {
  nativeBuildInputs = with pkgs; [ pkg-config wayland-scanner gnumake gcc ];
  buildInputs = with pkgs; [ wayland wayland-protocols wlroots libxkbcommon pixman libinput ];
}
