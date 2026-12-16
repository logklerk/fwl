#!/bin/sh
# NixOS: ./build.sh
cd "$(dirname "$0")" && nix-shell --run "make clean && make"
