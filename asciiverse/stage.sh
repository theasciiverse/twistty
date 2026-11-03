#!/bin/sh
# Lays out the av archive in stage/: the program at the top, with the
# licence, readme and PATCHES.md, and in licenses/ the licences of what is
# linked into it (CAM, notcurses, libunistring, libdeflate, ncurses).
set -eu
for f in notcurses.txt libunistring-LGPL-3.0.txt libunistring-GPL-3.0.txt libdeflate.txt ncurses.txt; do
  [ -f "av-build/licenses/$f" ] || { echo "missing licence av-build/licenses/$f (run asciiverse/build.sh)" >&2; exit 1; }
done
rm -rf stage && mkdir -p stage/licenses
cp twistty stage/twistty
cp LICENSE README.md PATCHES.md stage/
cp CAM-curses-ascii-matcher/LICENSE stage/licenses/CAM.txt
cp av-build/licenses/*.txt stage/licenses/
