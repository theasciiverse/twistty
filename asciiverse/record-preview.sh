#!/bin/sh
# Records asciiverse/twistty.cast, the catalog preview (100x30), with hub's
# castrec (a sibling checkout of hub, ../../hub). Run from the repo after
# asciiverse/build.sh.
#
# Half blocks, then Benjamin Jones' classic ASCII about a third in, then
# half blocks again: the cube turned to an angle, R U R' U', a scramble
# with the seed "asciiverse" (30 turns), squared up with Space, a few more
# turns, then Exit from the menu.
set -eu
hub=${HUB:-../../hub}
home=$(mktemp -d)
script="w0.6;kleft;w0.1;kleft;w0.1;kup;w0.1;kup;w0.5"
script="$script;kR;w0.6;kU;w0.6;kr;w0.6;ku;w0.7"
script="$script;km;w0.4;kdown;w0.3;kenter;w0.4;sasciiverse;w0.4;kenter"
script="$script;w6.5;kv;w5.5;kright;w0.1;kright;w0.1;kright;w4"
script="$script;kspace;w1.2;kv;w0.6;kleft;w0.1;kdown;w0.6"
script="$script;kF;w0.7;kL;w0.7;kd;w0.7;kB;w2.5"
script="$script;km;w0.6;kdown;w0.2;kdown;w0.2;kdown;w0.2;kdown;w0.5;kenter;w0.5"
CAST_COLS=100 CAST_ROWS=30 HOME="$home" XDG_DATA_HOME="$home/data" \
  python3 "$hub/tools/castrec.py" asciiverse/twistty.cast . "$script" -- ./twistty --view half
rm -rf "$home"
