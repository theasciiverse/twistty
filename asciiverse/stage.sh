#!/bin/sh
# Lays out the av archive in stage/: the program at the top (twistty.exe on
# Windows), with the licence, readme and PATCHES.md, and in licenses/ the
# licences of what is linked into it (CAM, notcurses, libunistring and, by
# platform, libdeflate, ncurses, zlib, libiconv), as asciiverse/build.sh
# left them in av-build/licenses/.
set -eu
[ -f av-build/licenses/notcurses.txt ] || { echo "missing av-build/licenses (run asciiverse/build.sh)" >&2; exit 1; }
rm -rf stage && mkdir -p stage/licenses
if [ -f twistty.exe ]; then cp twistty.exe stage/twistty.exe; else cp twistty stage/twistty; fi
cp LICENSE README.md PATCHES.md stage/
cp CAM-curses-ascii-matcher/LICENSE stage/licenses/CAM.txt
cp av-build/licenses/*.txt stage/licenses/
